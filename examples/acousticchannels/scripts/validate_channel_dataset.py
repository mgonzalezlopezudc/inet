#!/usr/bin/env python3
"""Validate a normalized version-1 effective acoustic channel dataset."""

import argparse
import bisect
import csv
import hashlib
import io
import json
import math
import re
from collections import defaultdict
from decimal import Decimal, InvalidOperation, ROUND_HALF_EVEN, localcontext
from pathlib import Path


MANIFEST_KEYS = {
    "schemaVersion", "datasetId", "sources", "coordinateFrame", "validTimeS",
    "endpoints", "positionToleranceM", "linksSha256", "timeReference",
    "simulationTimeScaleExponent", "referenceDistanceM", "gainConvention",
    "pathAggregation", "antennaGainConvention", "frequencyInterpolation",
    "frequencyRangeHz", "referenceFrequencyHz", "timeSelection",
    "missingLinkPolicy", "maxDelayS",
}
CSV_HEADER = [
    "tx_id", "rx_id", "time_s", "frequency_hz", "power_gain",
    "delay_s", "delay_spread_s",
]
IDENTIFIER = re.compile(r"[A-Za-z0-9_-]+\Z", re.ASCII)
DECIMAL = re.compile(r"[+-]?(?:[0-9]+(?:\.[0-9]*)?|\.[0-9]+)(?:[eE][+-]?[0-9]+)?\Z", re.ASCII)
HASH = re.compile(r"[0-9a-f]{64}\Z", re.ASCII)
MAX_TICKS = (1 << 63) - 1


class DatasetError(ValueError):
    """The input is outside the normalized dataset contract."""


def _object(pairs):
    result = {}
    for key, value in pairs:
        if key in result:
            raise DatasetError(f"duplicate JSON member: {key}")
        result[key] = value
    return result


def _constant(value):
    raise DatasetError(f"nonfinite JSON value: {value}")


def _keys(value, required, where, optional=frozenset()):
    if not isinstance(value, dict) or not required <= value.keys() or value.keys() - required - optional:
        raise DatasetError(f"{where} has missing or unknown members")


def _identifier(value, where):
    if not isinstance(value, str) or not IDENTIFIER.fullmatch(value):
        raise DatasetError(f"{where} is not an ASCII identifier")
    return value


def _number(value, where):
    if isinstance(value, bool) or not isinstance(value, (int, Decimal)):
        raise DatasetError(f"{where} must be a JSON number")
    value = Decimal(value)
    try:
        converted = float(value)
    except OverflowError as error:
        raise DatasetError(f"{where} must be finite and representable") from error
    if not value.is_finite() or not math.isfinite(converted):
        raise DatasetError(f"{where} must be finite and representable")
    return value


def _decimal(value, where):
    if not isinstance(value, str) or not DECIMAL.fullmatch(value):
        raise DatasetError(f"{where} must be a decimal string")
    try:
        number = Decimal(value)
        converted = float(number)
    except (InvalidOperation, ValueError, OverflowError) as error:
        raise DatasetError(f"invalid {where}") from error
    if not number.is_finite() or not math.isfinite(converted) or (number and converted == 0):
        raise DatasetError(f"{where} must be finite and representable")
    return number


def _ticks(value, exponent, where):
    number = _decimal(value, where)
    with localcontext() as context:
        context.prec = max(50, len(number.as_tuple().digits) + abs(exponent) + 10)
        ticks = number.scaleb(-exponent)
        if ticks != ticks.to_integral_value() or abs(ticks) > MAX_TICKS:
            raise DatasetError(f"{where} is not exactly representable in simulation ticks")
        return int(ticks)


def normalize_times(values, exponent):
    """Round input seconds to ticks and reject distinct times that collapse."""
    if type(exponent) is not int or not -18 <= exponent <= 0:
        raise DatasetError("unsupported time exponent")
    previous_input = None
    previous_tick = None
    result = []
    for text in values:
        value = _decimal(text, "input time")
        if previous_input is not None and value <= previous_input:
            raise DatasetError("input times must be strictly increasing")
        with localcontext() as context:
            context.prec = max(50, len(value.as_tuple().digits) + abs(exponent) + 10)
            tick = value.scaleb(-exponent).to_integral_value(rounding=ROUND_HALF_EVEN)
        if abs(tick) > MAX_TICKS or (previous_tick is not None and tick <= previous_tick):
            raise DatasetError("normalized time overflow or collapsed snapshots")
        result.append((int(tick), Decimal(tick).scaleb(exponent) - value))
        previous_input, previous_tick = value, tick
    return result


def _hash(value, where):
    if not isinstance(value, str) or not HASH.fullmatch(value):
        raise DatasetError(f"{where} must be a lowercase SHA-256")


def _read_json(path):
    try:
        with path.open(encoding="utf-8") as source:
            return json.load(source, object_pairs_hook=_object, parse_float=Decimal, parse_constant=_constant)
    except (OSError, UnicodeError, json.JSONDecodeError) as error:
        raise DatasetError(f"cannot parse {path}: {error}") from error


def _sha256(path):
    try:
        return hashlib.sha256(path.read_bytes()).hexdigest()
    except OSError as error:
        raise DatasetError(f"cannot read {path}: {error}") from error


class ChannelDataset:
    """Validated immutable-in-use snapshots indexed by directed endpoints."""

    def __init__(self, directory, runtime_exponent=None, verify_hashes=True):
        self.directory = Path(directory)
        manifest = self._manifest()
        if "description" in manifest and not isinstance(manifest["description"], str):
            raise DatasetError("description must be a string")
        self.dataset_id = _identifier(manifest["datasetId"], "datasetId")
        exponent = manifest["simulationTimeScaleExponent"]
        if type(exponent) is not int or not -18 <= exponent <= 0:
            raise DatasetError("unsupported simulationTimeScaleExponent")
        self.exponent = exponent if runtime_exponent is None else runtime_exponent
        if type(self.exponent) is not int or not -18 <= self.exponent <= 0:
            raise DatasetError("unsupported runtime time exponent")

        conventions = {
            "timeReference": "simulation-seconds",
            "gainConvention": "power-ratio-relative-to-1m-source-level",
            "pathAggregation": "effective-incoherent-power",
            "antennaGainConvention": "environment-only-unity-transducers",
            "frequencyInterpolation": "linear-power",
            "timeSelection": "hold-last",
            "missingLinkPolicy": "error",
        }
        for key, expected in conventions.items():
            if manifest[key] != expected:
                raise DatasetError(f"unsupported {key}")
        if _number(manifest["referenceDistanceM"], "referenceDistanceM") != 1:
            raise DatasetError("referenceDistanceM must be 1")
        tolerance = _number(manifest["positionToleranceM"], "positionToleranceM")
        if tolerance < 0:
            raise DatasetError("positionToleranceM must be nonnegative")
        frame = manifest["coordinateFrame"]
        _keys(frame, {"type", "frameId", "axes", "units", "surfaceZ"}, "coordinateFrame")
        if frame["type"] != "scene-local-m" or frame["units"] != "m" or frame["axes"] != ["east", "south", "up"]:
            raise DatasetError("unsupported coordinate frame")
        _identifier(frame["frameId"], "frameId")
        _number(frame["surfaceZ"], "surfaceZ")

        endpoints = manifest["endpoints"]
        if not isinstance(endpoints, list) or len(endpoints) < 2:
            raise DatasetError("at least two endpoints are required")
        self.endpoints = {}
        for endpoint in endpoints:
            endpoint_id, position = self._endpoint(endpoint)
            if endpoint_id in self.endpoints or not isinstance(position, list) or len(position) != 3:
                raise DatasetError("duplicate endpoint or invalid position")
            self.endpoints[endpoint_id] = tuple(_number(value, "positionM") for value in position)

        sources = manifest["sources"]
        if not isinstance(sources, list) or not sources:
            raise DatasetError("sources must be a nonempty array")
        source_names = set()
        for source in sources:
            _keys(source, {"name", "sha256", "license"}, "source")
            name = source["name"]
            if not isinstance(name, str) or name in ("", ".", "..") or Path(name).name != name or name in source_names:
                raise DatasetError("source name must be a unique local filename")
            if not isinstance(source["license"], str) or not source["license"].strip():
                raise DatasetError("source license must be nonempty")
            source_names.add(name)
            _hash(source["sha256"], "source hash")
            if verify_hashes and _sha256(self.directory / name) != source["sha256"]:
                raise DatasetError(f"source hash mismatch: {name}")
        _hash(manifest["linksSha256"], "linksSha256")

        validity = manifest["validTimeS"]
        if not isinstance(validity, list) or len(validity) != 2:
            raise DatasetError("validTimeS must contain two decimal strings")
        # A dataset must first be exact at its declared exponent, then at runtime.
        for value in [*validity, manifest["maxDelayS"]]:
            _ticks(value, exponent, "manifest time")
        self.start, self.end = (_ticks(value, self.exponent, "validTimeS") for value in validity)
        self.max_delay = _ticks(manifest["maxDelayS"], self.exponent, "maxDelayS")
        if self.start < 0 or self.start >= self.end or self.max_delay < 0:
            raise DatasetError("invalid validity or max delay")
        band = manifest["frequencyRangeHz"]
        if not isinstance(band, list) or len(band) != 2:
            raise DatasetError("frequencyRangeHz must contain two numbers")
        self.low, self.high = (_number(value, "frequencyRangeHz") for value in band)
        self.reference = _number(manifest["referenceFrequencyHz"], "referenceFrequencyHz")
        if self.low <= 0 or not self.low < self.high or not self.low <= self.reference <= self.high:
            raise DatasetError("invalid frequency range or reference")

        path = self.directory / "links.csv"
        try:
            raw = path.read_bytes()
            if verify_hashes and hashlib.sha256(raw).hexdigest() != manifest["linksSha256"]:
                raise DatasetError("links.csv hash mismatch")
            if b"\r" in raw or not raw.endswith(b"\n"):
                raise DatasetError("links.csv must use LF and end with a newline")
            reader = csv.reader(io.StringIO(raw.decode("utf-8"), newline=""), strict=True)
            if next(reader, None) != CSV_HEADER:
                raise DatasetError("invalid links.csv header")
            grouped = defaultdict(list)
            previous = None
            for line, row in enumerate(reader, 2):
                self._check_row_count(line - 1)
                if len(row) != len(CSV_HEADER) or any(value != value.strip() for value in row):
                    raise DatasetError(f"invalid CSV row {line}")
                tx, rx, timestamp, frequency, gain, delay, spread = row
                if tx not in self.endpoints or rx not in self.endpoints or tx == rx:
                    raise DatasetError(f"invalid endpoints on row {line}")
                _ticks(timestamp, exponent, "snapshot time")
                _ticks(delay, exponent, "delay")
                if spread:
                    _ticks(spread, exponent, "delay spread")
                time = _ticks(timestamp, self.exponent, "snapshot time")
                delay_ticks = _ticks(delay, self.exponent, "delay")
                spread_ticks = _ticks(spread, self.exponent, "delay spread") if spread else None
                freq = _decimal(frequency, "frequency")
                power = _decimal(gain, "power gain")
                key = (tx, rx, time, freq)
                if previous is not None and key <= previous:
                    raise DatasetError(f"duplicate or unordered CSV key on row {line}")
                previous = key
                if not self.start <= time < self.end or not self.low <= freq <= self.high:
                    raise DatasetError(f"snapshot time or frequency outside range on row {line}")
                if not 0 <= power <= 1 or not 0 <= delay_ticks <= self.max_delay or (spread_ticks is not None and spread_ticks < 0):
                    raise DatasetError(f"invalid gain or delay on row {line}")
                grouped[(tx, rx, time)].append((freq, power, delay_ticks, spread_ticks))
        except (OSError, UnicodeError, csv.Error) as error:
            raise DatasetError(f"cannot parse {path}: {error}") from error

        self.links = defaultdict(list)
        for (tx, rx, time), samples in grouped.items():
            if samples[0][0] != self.low or samples[-1][0] != self.high:
                raise DatasetError(f"{tx}->{rx} at {time}: incomplete frequency range")
            if len({(sample[2], sample[3]) for sample in samples}) != 1:
                raise DatasetError(f"{tx}->{rx} at {time}: inconsistent delay or spread")
            has_power = any(sample[1] > 0 for sample in samples)
            spread = samples[0][3]
            if has_power != (spread is not None):
                raise DatasetError(f"{tx}->{rx} at {time}: invalid zero-gain spread")
            frequencies = [sample[0] for sample in samples]
            ref_gain = self._interpolate(samples, frequencies, self.reference)
            if has_power and ref_gain == 0:
                raise DatasetError(f"{tx}->{rx} at {time}: reference frequency has no gain")
            self.links[(tx, rx)].append((time, samples, frequencies))
        for tx in self.endpoints:
            for rx in self.endpoints:
                if tx != rx and (not self.links[(tx, rx)] or self.links[(tx, rx)][0][0] != self.start):
                    raise DatasetError(f"missing initial directed link {tx}->{rx}")

    def _manifest(self):
        manifest = _read_json(self.directory / "manifest.json")
        _keys(manifest, MANIFEST_KEYS, "manifest", {"description"})
        if type(manifest["schemaVersion"]) is not int or manifest["schemaVersion"] != 1:
            raise DatasetError("unsupported schema version")
        return manifest

    @staticmethod
    def _endpoint(endpoint):
        _keys(endpoint, {"id", "positionM"}, "endpoint")
        return _identifier(endpoint["id"], "endpoint id"), endpoint["positionM"]

    def _check_row_count(self, count):
        pass

    @staticmethod
    def _interpolate(samples, frequencies, frequency):
        index = bisect.bisect_left(frequencies, frequency)
        if index < len(samples) and frequencies[index] == frequency:
            return samples[index][1]
        left, right = samples[index - 1], samples[index]
        return left[1] + (right[1] - left[1]) * (frequency - left[0]) / (right[0] - left[0])

    def lookup(self, tx, rx, time_seconds, frequency_hz):
        time = _ticks(time_seconds, self.exponent, "departure")
        try:
            frequency = Decimal(str(frequency_hz))
        except InvalidOperation as error:
            raise DatasetError(f"{self.dataset_id}: invalid frequency {frequency_hz}") from error
        snapshots = self.links.get((tx, rx))
        if not snapshots or not self.start <= time < self.end or not frequency.is_finite() or not self.low <= frequency <= self.high:
            raise DatasetError(f"{self.dataset_id}: invalid link {tx}->{rx}, departure {time_seconds}, frequency {frequency_hz}")
        index = bisect.bisect_right([entry[0] for entry in snapshots], time) - 1
        _, samples, frequencies = snapshots[index]
        return self._interpolate(samples, frequencies, frequency), samples[0][2], samples[0][3]


def reduce_taps(taps):
    """Return first delay, aggregate gain and RMS spread for incoherent taps."""
    parsed = [(Decimal(str(delay)), Decimal(str(power))) for delay, power in taps]
    if any(not delay.is_finite() or not power.is_finite() or delay < 0 or power < 0 for delay, power in parsed):
        raise DatasetError("nonzero taps must have finite nonnegative delay and power")
    nonzero = [(delay, power) for delay, power in parsed if power != 0]
    if not nonzero:
        raise DatasetError("all-zero taps have no physical first arrival")
    total = sum(power for _, power in nonzero)
    if total > 1:
        raise DatasetError("aggregate power gain exceeds one")
    mean = sum(delay * power for delay, power in nonzero) / total
    spread = (sum(power * (delay - mean) ** 2 for delay, power in nonzero) / total).sqrt()
    return min(delay for delay, _ in nonzero), total, spread


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    parser.add_argument("--runtime-exponent", type=int)
    arguments = parser.parse_args()
    try:
        dataset = ChannelDataset(arguments.directory, runtime_exponent=arguments.runtime_exponent)
    except DatasetError as error:
        parser.exit(1, f"invalid channel dataset: {error}\n")
    print(f"{dataset.dataset_id}: {len(dataset.endpoints)} endpoints, {len(dataset.links)} directed links")


if __name__ == "__main__":
    main()
