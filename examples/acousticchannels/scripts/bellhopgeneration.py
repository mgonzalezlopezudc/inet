# SPDX-License-Identifier: LGPL-3.0-or-later

"""Validate and prepare the pinned synthetic BELLHOP input profile."""

import hashlib
import json
import math
import re
import tempfile
from bisect import bisect_right
from decimal import Decimal
from pathlib import Path, PurePosixPath

from convert_bellhop import PROFILE, PRODUCER_REVISION
from validate_channel_dataset import DatasetError, MAX_TICKS, _constant, _decimal, _hash, _identifier, _keys, _number, _object, _ticks


REQUIRED = {
    "schemaVersion", "simulationTimeScaleExponent", "datasetId", "frameId", "axes", "surfaceZ_m",
    "verticalDatum", "endpoints", "validTime_s", "snapshotTimes_s", "frequencies_Hz",
    "referenceFrequency_Hz", "soundSpeed_mps", "bottomDepth_m", "maxDelay_s", "producerRevision", "profile",
}
OPTIONAL = {"positionTolerance_m", "limits", "maxPacketDurationSeconds", "maxSnapshotAgeSeconds"}
LIMITS = {"maxJobs": (10000, 100000), "maxOutputBytes": (67108864, 1073741824),
          "timeout_s": (60, 600), "totalTimeout_s": (3600, 86400)}


def _read_request(path):
    try:
        with Path(path).open("rb") as source:
            raw = source.read(1024 * 1024 + 1)
        if len(raw) > 1024 * 1024:
            raise DatasetError("request exceeds 1 MiB")
        value = json.loads(raw.decode("utf-8"), object_pairs_hook=_object, parse_float=Decimal,
                           parse_constant=_constant)
    except (OSError, UnicodeError, json.JSONDecodeError) as error:
        raise DatasetError(f"cannot read generation request: {error}") from error
    return value, hashlib.sha256(raw).hexdigest()


def _decimal_text(value):
    # One conversion to binary64 fixes the value used by the runtime.  repr is
    # shortest round-trip, while fixed notation keeps BELLHOP input portable.
    number = Decimal(repr(float(value)))
    if not number:
        return "0"
    value = format(number, "f")
    return value.rstrip("0").rstrip(".") if "." in value else value


def _seconds(ticks):
    value = format(Decimal(ticks) / 1000000000, "f")
    return value.rstrip("0").rstrip(".") if "." in value else value


def _read_track(root, name, digest, end, used_paths, remaining):
    if not isinstance(name, str) or "\\" in name:
        raise DatasetError("invalid track path")
    relative = PurePosixPath(name)
    if relative.is_absolute() or ".." in relative.parts or relative.as_posix() != name or relative.suffix != ".trace":
        raise DatasetError("track must be a normalized relative .trace path")
    path = (root / name).resolve()
    if not path.is_relative_to(root.resolve()) or path in used_paths:
        raise DatasetError("track escapes the request directory or is reused")
    used_paths.add(path)
    _hash(digest, "track hash")
    try:
        with path.open("rb") as source:
            raw = source.read(remaining + 1)
        if len(raw) > remaining or hashlib.sha256(raw).hexdigest() != digest:
            raise DatasetError("track exceeds its limit or has the wrong hash")
        text = raw.decode("ascii")
    except (OSError, UnicodeError) as error:
        raise DatasetError(f"cannot read track: {error}") from error
    if not re.fullmatch(r"[\x20-\x7e\t]+\n?", text, re.ASCII):
        raise DatasetError("track must have one line")
    fields = text.split()
    if not fields or len(fields) % 4:
        raise DatasetError("track requires complete time/x/y/z quadruples")
    track = []
    loaded_max_speed = runtime_max_speed = 0.0
    previous_seconds = 0.0
    for offset in range(0, len(fields), 4):
        tick = _ticks(fields[offset], -9, "track time")
        values = tuple(_decimal(item, "track coordinate") for item in fields[offset + 1:offset + 4])
        if any(abs(value) > 100000 for value in values):
            raise DatasetError("track coordinate outside the supported bound")
        seconds = float(fields[offset])
        if math.floor(seconds * 1e9 + 0.5) != tick:
            raise DatasetError("track tick changes when read by BonnMotion")
        if (not track and tick != 0) or (track and (tick <= track[-1][0] or seconds <= previous_seconds)):
            raise DatasetError("track must start at zero and increase")
        if track:
            previous_tick, previous_position = track[-1]
            distance = math.sqrt(sum((float(a) - float(b)) ** 2 for a, b in zip(values, previous_position)))
            loaded_max_speed = max(loaded_max_speed, distance / (seconds - previous_seconds))
            runtime_max_speed = max(runtime_max_speed, distance / ((tick - previous_tick) * 1e-9))
        track.append((tick, values))
        previous_seconds = seconds
    if track[-1][0] < end:
        raise DatasetError("track ends before the dataset")
    if not math.isfinite(loaded_max_speed) or loaded_max_speed < runtime_max_speed:
        raise DatasetError("BonnMotion maximum speed does not bound playback")
    return raw, track


def _track_position(track, tick):
    index = bisect_right(track, tick, key=lambda point: point[0]) - 1
    if index == len(track) - 1 or track[index][0] == tick:
        return track[index][1]
    left, right = track[index], track[index + 1]
    return tuple(a + (b - a) * Decimal(tick - left[0]) / Decimal(right[0] - left[0])
                 for a, b in zip(left[1], right[1]))


def prepare(request_path):
    request, digest = _read_request(request_path)
    _keys(request, REQUIRED, "generation request", OPTIONAL)
    if type(request["schemaVersion"]) is not int or request["schemaVersion"] != 1:
        raise DatasetError("unsupported generation request version")
    if type(request["simulationTimeScaleExponent"]) is not int or request["simulationTimeScaleExponent"] != -9:
        raise DatasetError("the generator requires nanosecond simulation ticks")
    if request["producerRevision"] != PRODUCER_REVISION or request["profile"] != PROFILE:
        raise DatasetError("unsupported BELLHOP producer or profile")
    _identifier(request["datasetId"], "dataset ID")
    _identifier(request["frameId"], "frame ID")
    if request["axes"] != ["east", "south", "up"] or request["verticalDatum"] != "synthetic-local":
        raise DatasetError("unsupported coordinate frame")
    surface = _number(request["surfaceZ_m"], "surface height")
    if _number(request["soundSpeed_mps"], "sound speed") != 1500 or _number(request["bottomDepth_m"], "bottom depth") != 1000:
        raise DatasetError("unsupported homogeneous environment")
    if _number(request.get("positionTolerance_m", Decimal("0.001")), "position tolerance") < 0:
        raise DatasetError("position tolerance must be nonnegative")
    if request["frequencies_Hz"] != [9440, 11520, 13600] or any(type(x) is not int for x in request["frequencies_Hz"]):
        raise DatasetError("unsupported frequency grid")
    if type(request["referenceFrequency_Hz"]) is not int or request["referenceFrequency_Hz"] != 11520:
        raise DatasetError("unsupported reference frequency")
    limits = request.get("limits", {})
    _keys(limits, set(), "limits", set(LIMITS))
    limits = {name: limits.get(name, default) for name, (default, _) in LIMITS.items()}
    if any(type(limits[name]) is not int or not 1 <= limits[name] <= maximum
           for name, (_, maximum) in LIMITS.items()):
        raise DatasetError("invalid generator limits")
    interval = request["validTime_s"]
    if not isinstance(interval, list) or len(interval) != 2:
        raise DatasetError("validTime_s requires two timestamps")
    start, end = (_ticks(item, -9, "valid time") for item in interval)
    if not 0 <= start < end <= 86400 * 1000000000:
        raise DatasetError("invalid validity interval")
    values = request["snapshotTimes_s"]
    if not isinstance(values, list) or not 1 <= len(values) <= 1024:
        raise DatasetError("invalid snapshot list")
    times = [_ticks(value, -9, "snapshot time") for value in values]
    if times[0] != start or times[-1] >= end or any(a >= b for a, b in zip(times, times[1:])):
        raise DatasetError("snapshot times must begin at start and increase within validity")
    delay = _ticks(request["maxDelay_s"], -9, "maximum delay")
    if delay <= 0:
        raise DatasetError("maximum delay must be positive")
    values = request["endpoints"]
    if not isinstance(values, list) or not 2 <= len(values) <= 32:
        raise DatasetError("expected 2 to 32 endpoints")
    moving_fields = {"maxPacketDurationSeconds", "maxSnapshotAgeSeconds"}
    present = moving_fields & request.keys()
    if present and present != moving_fields:
        raise DatasetError("moving replay requires both timing bounds")
    moving = bool(present)
    if moving:
        packet_duration = _ticks(request["maxPacketDurationSeconds"], -9, "maximum packet duration")
        max_age = _ticks(request["maxSnapshotAgeSeconds"], -9, "maximum snapshot age")
        if packet_duration <= 0 or max_age <= 0 or end - 1 + packet_duration + delay > MAX_TICKS:
            raise DatasetError("invalid moving replay bounds")
    endpoints = {}
    tracks = {}
    used_paths = set()
    total_track_bytes = 0
    for endpoint in values:
        if not isinstance(endpoint, dict):
            raise DatasetError("invalid endpoint")
        name = _identifier(endpoint.get("id"), "endpoint ID")
        if "trackFile" in endpoint:
            _keys(endpoint, {"id", "trackFile", "sha256"}, "track endpoint")
            if not moving:
                raise DatasetError("tracks require moving replay bounds")
            raw, track = _read_track(Path(request_path).parent, endpoint["trackFile"], endpoint["sha256"], end,
                                     used_paths, 64 * 1024**2 - total_track_bytes)
            total_track_bytes += len(raw)
            if total_track_bytes > 64 * 1024**2:
                raise DatasetError("tracks exceed the input byte limit")
            tracks[name] = (raw, track)
            position = track[0][1]
        else:
            _keys(endpoint, {"id", "position_m"}, "fixed endpoint")
            position = endpoint["position_m"]
        if name in endpoints or not isinstance(position, (list, tuple)) or len(position) != 3:
            raise DatasetError("duplicate endpoint or invalid position")
        position = tuple(_number(value, "coordinate") for value in position)
        if any(abs(value) > 100000 for value in position):
            raise DatasetError("coordinate outside the supported bound")
        depth = surface - position[2]
        if not moving and not 10 <= depth <= 12:
            raise DatasetError("sampled depth is outside the qualified 10–12 m domain")
        endpoints[name] = position
        if moving and name not in tracks:
            row = " ".join(_decimal_text(item) for item in position)
            raw = f"0 {row} {_seconds(end)} {row}\n".encode("ascii")
            tracks[name] = (raw, [(0, position), (end, position)])
    if moving:
        mandatory = set(times)
        for _, track in tracks.values():
            for tick, _ in track:
                if start <= tick < end:
                    mandatory.add(tick)
                    if len(mandatory) > 1024:
                        raise DatasetError("snapshot expansion exceeds 1024 entries")
        mandatory = sorted(mandatory)
        boundaries = mandatory + [end]
        expanded_count = len(mandatory) + sum((right - left - 1) // (max_age + 1)
                                                for left, right in zip(boundaries, boundaries[1:]))
        if expanded_count > 1024:
            raise DatasetError("snapshot expansion exceeds 1024 entries")
        times = []
        for left, right in zip(boundaries, boundaries[1:]):
            times.append(left)
            while times[-1] + max_age + 1 < right:
                times.append(times[-1] + max_age + 1)
        request["_tracks"] = tracks
    count = len(endpoints) * (len(endpoints) - 1) * len(times) * 3
    if count > limits["maxJobs"] or count > 1000000:
        raise DatasetError("generator job or row limit exceeded")
    jobs = []
    template = (Path(__file__).resolve().parents[1] / "data/bellhop/surface.env").read_text(encoding="ascii").splitlines()
    for tx in sorted(endpoints):
        for rx in sorted(endpoints):
            if tx == rx:
                continue
            for tick in times:
                a = _track_position(tracks[tx][1], tick) if moving else endpoints[tx]
                b = _track_position(tracks[rx][1], tick) if moving else endpoints[rx]
                if not 10 <= surface - a[2] <= 12 or not 10 <= surface - b[2] <= 12:
                    raise DatasetError("sampled depth is outside the qualified 10–12 m domain")
                distance = math.hypot(float(a[0] - b[0]), float(a[1] - b[1]))
                if not 100 <= distance <= 180:
                    raise DatasetError("sampled horizontal range is outside the qualified 100–180 m domain")
                direct = math.hypot(distance, float(a[2] - b[2])) / 1500
                if round(direct * 1e9) > delay:
                    raise DatasetError("maximum delay is shorter than the direct path")
                for frequency in request["frequencies_Hz"]:
                    lines = template.copy()
                    lines[1] = str(frequency)
                    lines[10] = _decimal_text(surface - a[2]) + " /"
                    lines[12] = _decimal_text(surface - b[2]) + " /"
                    lines[14] = format(Decimal(_decimal_text(distance)) / 1000, "f").rstrip("0").rstrip(".") + " /"
                    content = ("\n".join(lines) + "\n").encode("ascii")
                    jobs.append({"ordinal": len(jobs), "txId": tx, "rxId": rx, "time_s": _seconds(tick),
                                 "frequency_Hz": frequency, "sourceDepth_m": _decimal_text(surface - a[2]),
                                 "receiverDepth_m": _decimal_text(surface - b[2]), "range_m": _decimal_text(distance),
                                 "env": content})
    return request, digest, limits, jobs


def write_inputs(request_path, output):
    request, digest, limits, jobs = prepare(request_path)
    output = Path(output)
    if output.exists() or output.is_symlink():
        raise DatasetError("output directory already exists")
    if not output.parent.is_dir():
        raise DatasetError("output parent directory does not exist")
    # Bound the metadata as well as environment inputs before creating output.
    index = [{**{k: v for k, v in job.items() if k != "env"},
              "environmentSha256": hashlib.sha256(job["env"]).hexdigest()} for job in jobs]
    direct = (Path(__file__).resolve().parents[1] / "data/bellhop/direct.env").read_bytes()
    manifest = json.dumps({"requestSha256": digest, "datasetId": request["datasetId"], "jobs": index,
                           "directControlSha256": hashlib.sha256(direct).hexdigest()},
                          sort_keys=True, indent=2).encode("utf-8") + b"\n"
    if len(manifest) + len(direct) + sum(len(job["env"]) for job in jobs) > limits["maxOutputBytes"]:
        raise DatasetError("generated inputs exceed the output limit")
    with tempfile.TemporaryDirectory(dir=output.parent, prefix=".bellhop-inputs-") as temporary:
        root = Path(temporary) / "inputs"
        root.mkdir()
        (root / "direct.env").write_bytes(direct)
        for job in jobs:
            directory = root / "jobs" / f'{job["ordinal"]:06d}'
            directory.mkdir(parents=True)
            (directory / "link.env").write_bytes(job["env"])
        (root / "jobs.json").write_bytes(manifest)
        if output.exists() or output.is_symlink():
            raise DatasetError("output directory already exists")
        root.rename(output)
