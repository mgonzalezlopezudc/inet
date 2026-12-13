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
OPTIONAL = {"positionTolerance_m", "limits"}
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
    endpoints = {}
    for endpoint in values:
        if not isinstance(endpoint, dict):
            raise DatasetError("invalid endpoint")
        name = _identifier(endpoint.get("id"), "endpoint ID")
        _keys(endpoint, {"id", "position_m"}, "fixed endpoint")
        position = endpoint["position_m"]
        if name in endpoints or not isinstance(position, (list, tuple)) or len(position) != 3:
            raise DatasetError("duplicate endpoint or invalid position")
        position = tuple(_number(value, "coordinate") for value in position)
        if any(abs(value) > 100000 for value in position):
            raise DatasetError("coordinate outside the supported bound")
        depth = surface - position[2]
        if not 10 <= depth <= 12:
            raise DatasetError("sampled depth is outside the qualified 10–12 m domain")
        endpoints[name] = position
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
                a = endpoints[tx]
                b = endpoints[rx]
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
