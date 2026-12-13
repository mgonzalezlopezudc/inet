#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later

"""Run the qualified synthetic BELLHOP build and publish fixed or moving replay data."""

import argparse
import csv
import hashlib
import json
import math
import os
import platform
import resource
import shutil
import signal
import subprocess
import tempfile
import time
from decimal import Decimal
from pathlib import Path

from bellhopgeneration import prepare
from convert_bellhop import PROFILE, PRODUCER_REVISION, convert, parse_arrivals, round_time
from validate_channel_dataset import CSV_HEADER, DatasetError, _read_json, _ticks, reduce_taps
from validate_mobile_channel_dataset import MobileChannelDataset


# This digest identifies the reviewed local build, whose executable output set
# is limited below. A different build needs its own resource-bound qualification.
SOLVER_SHA256 = "0bdbe3b62ed0ef920a4c9ce5f3efb0e1f956072a798db74cc5c074ec349520e7"


def size(root):
    return sum(path.stat().st_size for path in root.rglob("*") if path.is_file())


def reserve_playback(current_size, output_limit, arrival_bytes, track_bytes, row_count):
    # Reserve the complete third copy and conservative metadata/CSV capacity
    # before the converter starts writing into its temporary directory.
    reserve = arrival_bytes + track_bytes + row_count * 2048 + 1048576
    if current_size + reserve > output_limit:
        raise DatasetError("insufficient budget for playback conversion")
    if reserve > 64 * 1024**2:
        raise DatasetError("playback conversion exceeds its input-byte limit")


def verify_bundle(root):
    """Validate provenance bindings against the bytes that will be published."""
    root = Path(root)
    playback = root / "playback"
    try:
        provenance = _read_json(playback / "bellhop-provenance.json")
        def verify(path, expected):
            path = root / path
            if not path.resolve().is_relative_to(root.resolve()) or hashlib.sha256(path.read_bytes()).hexdigest() != expected:
                raise DatasetError("bundle provenance hash mismatch")
        if provenance["requestFile"] != "inputs/request.json":
            raise DatasetError("unexpected generation request path")
        verify(provenance["requestFile"], provenance["requestSha256"])
        request, _, _, jobs = prepare(root / "inputs/request.json")
        if len(jobs) != len(provenance["files"]):
            raise DatasetError("provenance and request job counts differ")
        track_hashes = {key: hashlib.sha256(raw).hexdigest() for key, (raw, _) in request.get("_tracks", {}).items()}
        if provenance.get("tracks", {}) != track_hashes:
            raise DatasetError("provenance and input tracks disagree")
        if provenance["producerRevision"] != PRODUCER_REVISION or provenance["profile"] != PROFILE or provenance["solverSha256"] != SOLVER_SHA256:
            raise DatasetError("bundle producer provenance mismatch")
        names = set()
        if not provenance["files"]:
            raise DatasetError("bundle provenance has no arrivals")
        for job, item in zip(jobs, provenance["files"]):
            number = f'{job["ordinal"]:06d}'
            if (item["raw"] != f"jobs/{number}/link.arr" or
                    item["staging"] != f"staging/arrival-{number}.arr" or
                    item["playback"] != f"playback/arrival-{number}.arr" or
                    item["environmentSha256"] != hashlib.sha256(job["env"]).hexdigest()):
                raise DatasetError("provenance does not match the ordered job grid")
            for kind in ("raw", "staging", "playback"):
                if item[kind] in names:
                    raise DatasetError("bundle provenance reuses an arrival path")
                names.add(item[kind])
                verify(item[kind], item["sha256"])
            verify(str(Path(item["raw"]).with_suffix(".env")), item["environmentSha256"])
        for name in ("manifest.json", "links.csv"):
            verify("playback/" + name, provenance[name + "Sha256"])
        for endpoint, digest in provenance.get("tracks", {}).items():
            verify("playback/" + endpoint + ".trace", digest)
        manifest = _read_json(playback / "manifest.json")
        if {Path(item["playback"]).name for item in provenance["files"]} != {item["name"] for item in manifest["sources"]}:
            raise DatasetError("bundle provenance does not cover every playback source")
        if manifest["schemaVersion"] == 1:
            from validate_channel_dataset import ChannelDataset
            ChannelDataset(playback)
        elif manifest["schemaVersion"] == 2:
            MobileChannelDataset(playback)
        else:
            raise DatasetError("unsupported playback schema")
    except (OSError, KeyError, TypeError, json.JSONDecodeError) as error:
        raise DatasetError(f"invalid bundle provenance: {error}") from error


def run_solver(solver, directory, basename, remaining, timeout):
    if remaining < 4:
        raise DatasetError("insufficient remaining output budget")
    # The pinned ASCII-arrival build produces exactly .arr and .prt. Allocate
    # one fourth of the remaining budget to each and to stdout and stderr.
    per_file = remaining // 4
    def limit_file():
        resource.setrlimit(resource.RLIMIT_FSIZE, (per_file, per_file))
    with (directory / "stdout.txt").open("wb") as stdout, (directory / "stderr.txt").open("wb") as stderr:
        process = subprocess.Popen([str(solver), basename], cwd=directory, stdout=stdout, stderr=stderr,
                                   start_new_session=True, preexec_fn=limit_file)
        try:
            code = process.wait(timeout=timeout)
        except subprocess.TimeoutExpired as error:
            os.killpg(process.pid, signal.SIGKILL)
            process.wait()
            raise DatasetError("BELLHOP process timed out") from error
    if code:
        raise DatasetError(f"BELLHOP failed with status {code}")
    expected = {basename + ".env", basename + ".arr", basename + ".prt", "stdout.txt", "stderr.txt"}
    if {p.name for p in directory.iterdir()} != expected or any(not p.is_file() for p in directory.iterdir()):
        raise DatasetError("BELLHOP produced unexpected files")
    return (directory / (basename + ".arr")).read_bytes()


def check_arrival(raw, frequency, source, receiver, horizontal, direct_only=False):
    export = parse_arrivals(raw)
    if (export.frequency_hz != frequency or len(export.source_depths_m) != 1 or
            len(export.receiver_depths_m) != 1 or len(export.receiver_ranges_m) != 1 or
            any(abs(float(actual) - expected) > 0.0001 for actual, expected in
                zip((export.source_depths_m[0], export.receiver_depths_m[0], export.receiver_ranges_m[0]),
                    (source, receiver, horizontal)))):
        raise DatasetError("BELLHOP returned an unexpected frequency or grid")
    arrivals = export.arrivals[0, 0, 0]
    counts = {(item.surface_bounces, item.bottom_bounces) for item in arrivals}
    expected_counts = {(0, 0)} if direct_only else {(0, 0), (1, 0)}
    if len(arrivals) != len(expected_counts) or counts != expected_counts:
        raise DatasetError("BELLHOP returned unexpected arrival paths")
    distances = []
    for item in arrivals:
        distance = math.hypot(horizontal, source - receiver if item.surface_bounces == 0 else source + receiver)
        if (item.amplitude <= 0 or abs(float(item.delay) - distance / 1500) > 1e-6 or
                abs(float(item.amplitude) * distance - 1) > 0.005):
            raise DatasetError("BELLHOP arrival does not match the geometric oracle")
        distances.append(distance)
    delay, gain, spread = reduce_taps(export.taps[0, 0, 0])
    weights = [distance ** -2 for distance in distances]
    times = [distance / 1500 for distance in distances]
    expected_gain = sum(weights)
    mean = sum(t * w for t, w in zip(times, weights)) / expected_gain
    expected_spread = math.sqrt(sum(w * (t - mean) ** 2 for t, w in zip(times, weights)) / expected_gain)
    if (abs(float(gain) / expected_gain - 1) > 0.005 or abs(float(delay) - min(times)) > 1e-6 or
            abs(float(spread) - expected_spread) > 1e-6):
        raise DatasetError("BELLHOP aggregate does not match the geometric oracle")
    return export


def write_moving(playback, staging, entries, request):
    playback.mkdir()
    tracks = []
    for endpoint, (raw, _) in sorted(request["_tracks"].items()):
        name = f"{endpoint}.trace"
        (playback / name).write_bytes(raw)
        tracks.append(dict(id=endpoint, relativeTrackPath=name, sha256=hashlib.sha256(raw).hexdigest()))
    sources = []
    snapshots = {}
    for entry in entries:
        source = staging / entry["file"]
        raw = source.read_bytes()
        (playback / source.name).write_bytes(raw)
        sources.append(dict(name=source.name, sha256=hashlib.sha256(raw).hexdigest(), license=entry["license"]))
        export = parse_arrivals(raw)
        delay, gain, spread = reduce_taps(export.taps[0, 0, 0])
        key = entry["txId"], entry["rxId"], Decimal(entry["timeS"])
        snapshots.setdefault(key, {})[entry["frequencyHz"]] = (delay, gain, spread)
    with (playback / "links.csv").open("w", encoding="ascii", newline="") as stream:
        writer = csv.writer(stream, lineterminator="\n")
        writer.writerow(CSV_HEADER)
        for (tx, rx, tick), samples in sorted(snapshots.items()):
            delay, _, spread = samples[11520]
            for frequency, (_, gain, _) in sorted(samples.items()):
                writer.writerow([tx, rx, tick, frequency, gain, round_time(delay, -9), round_time(spread, -9)])
    manifest = {
        "schemaVersion": 2, "datasetId": request["datasetId"], "sources": sources,
        "coordinateFrame": {"type": "scene-local-m", "frameId": request["frameId"],
                            "axes": ["east", "south", "up"], "units": "m", "surfaceZ": float(request["surfaceZ_m"])},
        "validTimeS": request["validTime_s"], "endpoints": tracks,
        "positionToleranceM": float(request.get("positionTolerance_m", 0.001)),
        "linksSha256": hashlib.sha256((playback / "links.csv").read_bytes()).hexdigest(),
        "timeReference": "simulation-seconds", "simulationTimeScaleExponent": -9,
        "referenceDistanceM": 1, "gainConvention": "power-ratio-relative-to-1m-source-level",
        "pathAggregation": "effective-incoherent-power", "antennaGainConvention": "environment-only-unity-transducers",
        "frequencyInterpolation": "linear-power", "frequencyRangeHz": [9440, 13600], "referenceFrequencyHz": 11520,
        "timeSelection": "hold-last", "missingLinkPolicy": "error", "maxDelayS": request["maxDelay_s"],
        "maxPacketDurationSeconds": request["maxPacketDurationSeconds"],
        "maxSnapshotAgeSeconds": request["maxSnapshotAgeSeconds"],
    }
    (playback / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    MobileChannelDataset(playback)


def generate(request_path, output, solver):
    request, digest, limits, jobs = prepare(request_path)
    output, solver = Path(output), Path(solver)
    if output.exists() or output.is_symlink() or not output.parent.is_dir():
        raise DatasetError("output must be a new directory in an existing parent")
    if not solver.is_absolute() or not solver.is_file() or hashlib.sha256(solver.read_bytes()).hexdigest() != SOLVER_SHA256:
        raise DatasetError("BELLHOP executable does not match the qualified build")
    deadline = time.monotonic() + limits["totalTimeout_s"]
    with tempfile.TemporaryDirectory(dir=output.parent, prefix=".bellhop-dataset-") as temporary:
        root = Path(temporary) / "bundle"
        root.mkdir()
        with Path(request_path).open("rb") as stream:
            request_raw = stream.read(1024 * 1024 + 1)
        if hashlib.sha256(request_raw).hexdigest() != digest:
            raise DatasetError("request changed during generation")
        if len(request_raw) > limits["maxOutputBytes"]:
            raise DatasetError("request exceeds the output budget")
        input_directory = root / "inputs"
        input_directory.mkdir()
        (input_directory / "request.json").write_bytes(request_raw)
        for endpoint in request["endpoints"]:
            if "trackFile" in endpoint:
                raw, _ = request["_tracks"][endpoint["id"]]
                if size(root) + len(raw) > limits["maxOutputBytes"]:
                    raise DatasetError("track inputs exceed the output budget")
                destination = input_directory / endpoint["trackFile"]
                destination.parent.mkdir(parents=True, exist_ok=True)
                destination.write_bytes(raw)
        staging = root / "staging"
        staging.mkdir()

        def execute(directory, basename, content):
            if size(root) + len(content) > limits["maxOutputBytes"]:
                raise DatasetError("environment input exceeds the output budget")
            directory.mkdir(parents=True)
            (directory / (basename + ".env")).write_bytes(content)
            left = deadline - time.monotonic()
            remaining = limits["maxOutputBytes"] - size(root)
            if left <= 0:
                raise DatasetError("total generation deadline exceeded")
            return run_solver(solver, directory, basename, remaining, min(left, limits["timeout_s"]))

        template = Path(__file__).resolve().parents[1] / "data/bellhop"
        raw = execute(root / "qualification" / "direct", "direct", (template / "direct.env").read_bytes())
        check_arrival(raw, 11520, 100, 100, 150, direct_only=True)
        base = (template / "surface.env").read_text(encoding="ascii").splitlines()
        for frequency in request["frequencies_Hz"]:
            for source, receiver, horizontal in [(a, b, d) for a in (10, 12) for b in (10, 12) for d in (100, 180)] + [(11, 11, 140)]:
                lines = base.copy()
                lines[1], lines[10], lines[12], lines[14] = str(frequency), f"{source} /", f"{receiver} /", f"{horizontal / 1000:g} /"
                name = f"{frequency}-{source}-{receiver}-{horizontal}"
                raw = execute(root / "qualification" / name, "link", ("\n".join(lines) + "\n").encode("ascii"))
                check_arrival(raw, frequency, source, receiver, horizontal)

        entries = []
        for job in jobs:
            name = f'{job["ordinal"]:06d}'
            raw = execute(root / "jobs" / name, "link", job["env"])
            export = check_arrival(raw, job["frequency_Hz"], float(job["sourceDepth_m"]),
                                   float(job["receiverDepth_m"]), float(job["range_m"]))
            if round_time(min(item.delay for item in export.arrivals[0, 0, 0]), -9) > Decimal(_ticks(request["maxDelay_s"], -9, "maximum delay")).scaleb(-9):
                raise DatasetError("BELLHOP arrival exceeds maximum delay")
            staged = staging / f"arrival-{name}.arr"
            if staged.exists() or staged.is_symlink():
                raise DatasetError("staged arrival path already exists")
            if size(root) + len(raw) > limits["maxOutputBytes"]:
                raise DatasetError("staging byte limit exceeded")
            staged.write_bytes(raw)
            entries.append(dict(file=staged.name, license="LGPL-3.0-or-later", txId=job["txId"],
                                rxId=job["rxId"], timeS=job["time_s"], frequencyHz=job["frequency_Hz"],
                                sourceDepthIndex=0, receiverDepthIndex=0, receiverRangeIndex=0))
        mapping = dict(producerRevision=PRODUCER_REVISION, profile=PROFILE, inputs=entries,
                       dataset=dict(datasetId=request["datasetId"], frameId=request["frameId"],
                                    surfaceZ=float(request["surfaceZ_m"]),
                                    endpoints=[dict(id=e["id"], positionM=[float(v) for v in e["position_m"]])
                                               for e in request["endpoints"] if "position_m" in e],
                                    positionToleranceM=float(request.get("positionTolerance_m", 0.001)),
                                    validTimeS=request["validTime_s"], simulationTimeScaleExponent=-9,
                                    frequencyRangeHz=[9440, 13600], referenceFrequencyHz=11520,
                                    maxDelayS=request["maxDelay_s"]))
        mapping_path = staging / "mapping.json"
        mapping_bytes = (json.dumps(mapping, sort_keys=True, indent=2) + "\n").encode("utf-8")
        if size(root) + len(mapping_bytes) > limits["maxOutputBytes"]:
            raise DatasetError("mapping exceeds the output budget")
        mapping_path.write_bytes(mapping_bytes)
        # Reserve conservatively for converter copies, CSV, manifests and the
        # extended provenance before any of those files are created.
        input_bytes = sum((staging / entry["file"]).stat().st_size for entry in entries)
        track_bytes = sum(len(raw) for raw, _ in request.get("_tracks", {}).values())
        reserve_playback(size(root), limits["maxOutputBytes"], input_bytes, track_bytes, len(entries))
        playback = root / "playback"
        if "_tracks" in request:
            write_moving(playback, staging, entries, request)
            (playback / "bellhop-provenance.json").write_text("{}\n", encoding="ascii")
        else:
            convert(mapping_path, playback, grid_tolerance=Decimal("0.0001"))
        provenance_path = playback / "bellhop-provenance.json"
        provenance = json.loads(provenance_path.read_text(encoding="utf-8"))
        provenance.update(producerRevision=PRODUCER_REVISION, profile=PROFILE, requestFile="inputs/request.json",
                          requestSha256=digest, solverSha256=SOLVER_SHA256, compiler="GNU Fortran 15.2.0",
                          compilerFlags="-O2 -static-libgfortran", platform=platform.platform(),
                          invocation="bellhop.exe link", files=[
                              dict(raw=f"jobs/{j['ordinal']:06d}/link.arr", staging=f"staging/arrival-{j['ordinal']:06d}.arr",
                                   playback=f"playback/arrival-{j['ordinal']:06d}.arr",
                                   sha256=hashlib.sha256((staging / f"arrival-{j['ordinal']:06d}.arr").read_bytes()).hexdigest(),
                                   environmentSha256=hashlib.sha256(j["env"]).hexdigest()) for j in jobs])
        for name in ("manifest.json", "links.csv"):
            provenance[name + "Sha256"] = hashlib.sha256((playback / name).read_bytes()).hexdigest()
        if "_tracks" in request:
            provenance["tracks"] = {e: hashlib.sha256(raw).hexdigest() for e, (raw, _) in request["_tracks"].items()}
        provenance_path.write_text(json.dumps(provenance, sort_keys=True, indent=2) + "\n", encoding="utf-8")
        verify_bundle(root)
        if size(root) > limits["maxOutputBytes"] or size(playback) > 64 * 1024**2:
            raise DatasetError("published dataset exceeds its byte limit")
        if time.monotonic() >= deadline:
            raise DatasetError("total generation deadline exceeded")
        if output.exists() or output.is_symlink():
            raise DatasetError("output directory already exists")
        root.rename(output)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("request")
    parser.add_argument("output")
    parser.add_argument("--solver", required=True)
    options = parser.parse_args()
    try:
        generate(options.request, options.output, options.solver)
    except (OSError, ValueError) as error:
        parser.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()
