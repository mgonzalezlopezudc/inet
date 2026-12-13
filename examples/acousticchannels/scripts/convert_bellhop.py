#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later

"""Convert qualified BELLHOP ASCII arrivals into a version-1 channel dataset."""

import argparse
import csv
import hashlib
import json
import math
import tempfile
from collections import defaultdict
from dataclasses import dataclass
from decimal import Decimal, ROUND_HALF_EVEN, localcontext
from pathlib import Path

from validate_channel_dataset import (
    CSV_HEADER, MAX_TICKS, ChannelDataset, DatasetError, _decimal, _identifier, _keys,
    _number, _read_json, normalize_times, reduce_taps,
)


PRODUCER_REVISION = "8b4682bd719d5d17f5a1c798039d6be8235e3859"
PROFILE = "2d-ascii-lossless-point-source-geometric-hat"
DATASET_FIELDS = {
    "datasetId", "frameId", "surfaceZ", "endpoints", "positionToleranceM",
    "validTimeS", "simulationTimeScaleExponent", "frequencyRangeHz",
    "referenceFrequencyHz", "maxDelayS",
}
INPUT_FIELDS = {
    "file", "license", "txId", "rxId", "timeS", "frequencyHz",
    "sourceDepthIndex", "receiverDepthIndex", "receiverRangeIndex",
}


@dataclass(frozen=True)
class RawArrival:
    amplitude: Decimal
    phase: Decimal
    delay: Decimal
    imaginary_delay: Decimal
    source_angle: Decimal
    receiver_angle: Decimal
    surface_bounces: int
    bottom_bounces: int


@dataclass(frozen=True)
class ArrivalExport:
    frequency_hz: Decimal
    source_depths_m: tuple
    receiver_depths_m: tuple
    receiver_ranges_m: tuple
    taps: dict
    arrivals: dict
    maximum_arrivals: tuple


def parse_arrivals(raw):
    """Read the counted, 2D text layout in the qualified producer revision."""
    try:
        items = iter(raw.decode("ascii").split())
    except UnicodeError as error:
        raise DatasetError("BELLHOP arrivals must be ASCII") from error

    def token(field):
        value = next(items, None)
        if value is None:
            raise DatasetError(f"truncated BELLHOP export while reading {field}")
        return value

    def real(field):
        return _decimal(token(field).replace("D", "E").replace("d", "e"), field)

    def count(field):
        value = token(field)
        if not value.isdecimal() or len(value) > 10:
            raise DatasetError(f"{field} must be a nonnegative integer")
        return int(value)

    def grid(field):
        values = tuple(real(field) for _ in range(count(f"{field} count")))
        if not values or values[0] < 0 or any(a >= b for a, b in zip(values, values[1:])):
            raise DatasetError(f"{field} must be nonempty, nonnegative and strictly increasing")
        return values

    if token("format tag") != "'2D'":
        raise DatasetError("expected the BELLHOP ASCII '2D' format tag")
    frequency = real("carrier frequency")
    if frequency <= 0:
        raise DatasetError("carrier frequency must be positive")
    source_depths = grid("source depth")
    receiver_depths = grid("receiver depth")
    receiver_ranges = grid("receiver range")
    if receiver_ranges[0] == 0:
        raise DatasetError("receiver ranges must be positive for point-source normalization")

    taps = {}
    raw_arrivals = {}
    maxima = []
    for source in range(len(source_depths)):
        maximum = count("maximum arrival count")
        maxima.append(maximum)
        largest = 0
        for receiver in range(len(receiver_depths)):
            for distance in range(len(receiver_ranges)):
                arrivals = count("arrival count")
                if arrivals > maximum:
                    raise DatasetError("arrival count exceeds the declared maximum")
                largest = max(largest, arrivals)
                entries = []
                raw_entries = []
                for _ in range(arrivals):
                    amplitude = real("arrival amplitude")
                    phase = real("arrival phase")
                    delay = real("real arrival delay")
                    imaginary_delay = real("imaginary arrival delay")
                    source_angle = real("source declination angle")
                    receiver_angle = real("receiver declination angle")
                    surface_bounces = count("top bounce count")
                    bottom_bounces = count("bottom bounce count")
                    if amplitude < 0 or delay < 0 or imaginary_delay != 0:
                        raise DatasetError("arrival requires nonnegative magnitude and real delay, and zero imaginary delay")
                    raw_entries.append(RawArrival(amplitude, phase, delay, imaginary_delay, source_angle,
                                                  receiver_angle, surface_bounces, bottom_bounces))
                    if amplitude:
                        entries.append((delay, amplitude * amplitude))
                taps[source, receiver, distance] = entries
                raw_arrivals[source, receiver, distance] = tuple(raw_entries)
        if largest != maximum:
            raise DatasetError("maximum arrival count does not match the source grid")
    if next(items, None) is not None:
        raise DatasetError("unexpected data after the BELLHOP arrival grid")
    return ArrivalExport(frequency, source_depths, receiver_depths, receiver_ranges, taps, raw_arrivals, tuple(maxima))


def select_taps(export, entry, endpoints, surface_z, tolerance):
    tx = _identifier(entry["txId"], "transmitting endpoint")
    rx = _identifier(entry["rxId"], "receiving endpoint")
    if tx == rx or tx not in endpoints or rx not in endpoints:
        raise DatasetError(f"unknown or identical directed endpoints {tx}->{rx}")

    source, receiver, distance = (entry[key] for key in ("sourceDepthIndex", "receiverDepthIndex", "receiverRangeIndex"))
    indices = (source, receiver, distance)
    if any(type(index) is not int or index < 0 for index in indices) or indices not in export.taps:
        raise DatasetError(f"{tx}->{rx}: selected grid indices are outside the export")

    tx_pos, rx_pos = endpoints[tx], endpoints[rx]
    range_m = math.hypot(float(tx_pos[0] - rx_pos[0]), float(tx_pos[1] - rx_pos[1]))
    expected = surface_z - tx_pos[2], surface_z - rx_pos[2], Decimal(str(range_m))
    actual = export.source_depths_m[source], export.receiver_depths_m[receiver], export.receiver_ranges_m[distance]
    if any(wanted < 0 or abs(wanted - found) > tolerance for wanted, found in zip(expected, actual)):
        raise DatasetError(f"{tx}->{rx}: selected grid depths or range do not match endpoint coordinates")
    if range_m <= 0:
        raise DatasetError(f"{tx}->{rx}: point-source horizontal range must be positive")
    return export.taps[indices]


def frequency_value(value, field):
    frequency = _number(value, field)
    if Decimal(str(float(frequency))) != frequency:
        raise DatasetError(f"{field} must round-trip through the runtime frequency representation")
    return frequency


def round_time(value, exponent):
    with localcontext() as context:
        context.prec = max(50, len(value.as_tuple().digits) + abs(exponent) + 10)
        ticks = value.scaleb(-exponent).to_integral_value(rounding=ROUND_HALF_EVEN)
        if ticks > MAX_TICKS:
            raise DatasetError("BELLHOP delay or spread exceeds the simulation time range")
        return ticks.scaleb(exponent)


def convert(mapping_path, output_directory, *, grid_tolerance=None):
    """Publish a complete validated dataset from the explicitly mapped exports."""
    mapping_path, output_directory = Path(mapping_path), Path(output_directory)
    if output_directory.exists() or output_directory.is_symlink():
        raise DatasetError(f"output directory already exists: {output_directory}")
    mapping = _read_json(mapping_path)
    _keys(mapping, {"producerRevision", "profile", "dataset", "inputs"}, "BELLHOP mapping")
    if mapping["producerRevision"] != PRODUCER_REVISION or mapping["profile"] != PROFILE:
        raise DatasetError("unsupported BELLHOP producer revision or profile")
    dataset = mapping["dataset"]
    _keys(dataset, DATASET_FIELDS, "BELLHOP dataset")
    exponent = dataset["simulationTimeScaleExponent"]
    if type(exponent) is not int or not -18 <= exponent <= 0:
        raise DatasetError("unsupported simulationTimeScaleExponent")
    tolerance = _number(dataset["positionToleranceM"], "position tolerance")
    if grid_tolerance is not None and (not isinstance(grid_tolerance, Decimal) or grid_tolerance < 0):
        raise DatasetError("invalid generator grid tolerance")
    surface_z = _number(dataset["surfaceZ"], "surface elevation")
    reference = frequency_value(dataset["referenceFrequencyHz"], "reference frequency")
    if tolerance < 0:
        raise DatasetError("position tolerance must be nonnegative")
    band = dataset["frequencyRangeHz"]
    if not isinstance(band, list) or len(band) != 2:
        raise DatasetError("frequencyRangeHz must contain two numbers")
    band = [frequency_value(value, "frequency range") for value in band]
    if not 0 < band[0] < band[1] or not band[0] <= reference <= band[1]:
        raise DatasetError("invalid frequency range or reference")

    endpoints = {}
    if not isinstance(dataset["endpoints"], list):
        raise DatasetError("endpoints must be a list")
    for endpoint in dataset["endpoints"]:
        _keys(endpoint, {"id", "positionM"}, "endpoint")
        endpoint_id = _identifier(endpoint["id"], "endpoint ID")
        position = endpoint["positionM"]
        if endpoint_id in endpoints or not isinstance(position, list) or len(position) != 3:
            raise DatasetError("duplicate endpoint or invalid coordinates")
        endpoints[endpoint_id] = tuple(_number(value, "endpoint position") for value in position)

    exports = {}
    sources = {}
    snapshots = defaultdict(dict)
    selections = {}
    inputs = mapping["inputs"]
    if not isinstance(inputs, list) or not inputs:
        raise DatasetError("inputs must be a nonempty array")
    for entry in inputs:
        _keys(entry, INPUT_FIELDS, "input mapping", {"zeroDelayS"})
        if not isinstance(entry["file"], str) or not entry["file"]:
            raise DatasetError("input file name must not be empty")
        path = (mapping_path.parent / entry["file"]).resolve()
        if path.suffix != ".arr":
            raise DatasetError(f"expected a .arr input file: {path}")
        license_name = entry["license"]
        if not isinstance(license_name, str) or not license_name.strip():
            raise DatasetError(f"{path.name}: source license must not be empty")
        if path not in exports:
            if path.name in sources:
                raise DatasetError(f"input file names must be unique: {path.name}")
            try:
                raw = path.read_bytes()
                exports[path] = parse_arrivals(raw)
            except (OSError, DatasetError) as error:
                raise DatasetError(f"{path}: {error}") from error
            sources[path.name] = (raw, license_name)
        if sources[path.name][1] != license_name:
            raise DatasetError(f"{path.name}: inconsistent source license")
        export = exports[path]
        frequency = frequency_value(entry["frequencyHz"], "mapped frequency")
        if frequency != export.frequency_hz or not band[0] <= frequency <= band[1]:
            raise DatasetError(f"{path.name}: export frequency does not match the mapped frequency and band")
        taps = select_taps(export, entry, endpoints, surface_z,
                           tolerance if grid_tolerance is None else grid_tolerance)
        time = _decimal(entry["timeS"], "snapshot time")
        if time < 0:
            raise DatasetError("snapshot time must be nonnegative")
        key = entry["txId"], entry["rxId"], time
        if frequency in snapshots[key]:
            raise DatasetError(f"duplicate mapping for {key} at {frequency} Hz")
        if taps:
            if "zeroDelayS" in entry:
                raise DatasetError("zeroDelayS is only allowed on a zero-gain export cell")
            delay, gain, spread = reduce_taps(taps)
        else:
            if "zeroDelayS" in entry and frequency != reference:
                raise DatasetError("zeroDelayS belongs on the reference-frequency export")
            delay = _decimal(entry["zeroDelayS"], "zero-gain delay") if "zeroDelayS" in entry else None
            if delay is not None and delay < 0:
                raise DatasetError("zero-gain delay must be nonnegative")
            gain, spread = Decimal(0), None
        snapshots[key][frequency] = delay, gain, spread
        selections[key, frequency] = {
            **entry, "file": path.name, "frequencyHz": str(frequency), "timeS": str(time)
        }

    times = sorted({key[2] for key in snapshots})
    normalized = normalize_times([str(value) for value in times], exponent)
    rounded_times = {value: Decimal(tick).scaleb(exponent) for value, (tick, _) in zip(times, normalized)}
    with tempfile.TemporaryDirectory(prefix=f".{output_directory.name}-", dir=output_directory.parent) as temp:
        stage = Path(temp)
        with (stage / "links.csv").open("w", encoding="ascii", newline="") as stream:
            writer = csv.writer(stream, lineterminator="\n")
            writer.writerow(CSV_HEADER)
            for (tx, rx, time), samples in sorted(snapshots.items()):
                if reference not in samples:
                    raise DatasetError(f"{tx}->{rx} at {time}: explicit reference-frequency export is required")
                delay, ref_gain, spread = samples[reference]
                if ref_gain == 0 and any(gain > 0 for _, gain, _ in samples.values()):
                    raise DatasetError(f"{tx}->{rx} at {time}: reference frequency has no gain")
                if delay is None:
                    raise DatasetError(f"{tx}->{rx} at {time}: all-zero snapshot requires zeroDelayS at the reference")
                arrival_delay = round_time(delay, exponent)
                delay_spread = "" if spread is None else round_time(spread, exponent)
                for frequency, (_, gain, _) in sorted(samples.items()):
                    writer.writerow([tx, rx, rounded_times[time], frequency, gain, arrival_delay, delay_spread])

        manifest_sources = []
        for name, (raw, license_name) in sorted(sources.items()):
            (stage / name).write_bytes(raw)
            manifest_sources.append({"name": name, "sha256": hashlib.sha256(raw).hexdigest(), "license": license_name})

        manifest = {
            "schemaVersion": 1,
            "datasetId": dataset["datasetId"],
            "sources": manifest_sources,
            "coordinateFrame": {
                "type": "scene-local-m", "frameId": dataset["frameId"],
                "axes": ["east", "south", "up"], "units": "m", "surfaceZ": float(surface_z),
            },
            "validTimeS": dataset["validTimeS"],
            "endpoints": [
                {"id": endpoint, "positionM": [float(value) for value in position]}
                for endpoint, position in sorted(endpoints.items())
            ],
            "positionToleranceM": float(tolerance),
            "linksSha256": hashlib.sha256((stage / "links.csv").read_bytes()).hexdigest(),
            "timeReference": "simulation-seconds",
            "simulationTimeScaleExponent": exponent,
            "referenceDistanceM": 1,
            "gainConvention": "power-ratio-relative-to-1m-source-level",
            "pathAggregation": "effective-incoherent-power",
            "antennaGainConvention": "environment-only-unity-transducers",
            "frequencyInterpolation": "linear-power",
            "frequencyRangeHz": [float(value) for value in band],
            "referenceFrequencyHz": float(reference),
            "timeSelection": "hold-last",
            "missingLinkPolicy": "error",
            "maxDelayS": dataset["maxDelayS"],
        }
        (stage / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
        provenance = {
            "producerRevision": PRODUCER_REVISION, "profile": PROFILE,
            "inputs": [
                {**entry, "normalizedTimeS": str(rounded_times[key[2]])}
            for (key, _), entry in sorted(selections.items())
            ],
        }
        (stage / "bellhop-provenance.json").write_text(json.dumps(provenance, indent=2) + "\n", encoding="utf-8")
        ChannelDataset(stage)
        if output_directory.exists() or output_directory.is_symlink():
            raise DatasetError(f"output directory already exists: {output_directory}")
        stage.rename(output_directory)
    return output_directory


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("mapping", type=Path)
    parser.add_argument("output_directory", type=Path)
    options = parser.parse_args()
    try:
        destination = convert(options.mapping, options.output_directory)
    except (DatasetError, OSError) as error:
        parser.exit(1, f"BELLHOP conversion failed: {error}\n")
    print(destination)


if __name__ == "__main__":
    main()
