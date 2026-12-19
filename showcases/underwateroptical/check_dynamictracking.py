# SPDX-License-Identifier: LGPL-3.0-or-later
"""Verify sampled pointing against an independent planar survey calculation."""
from decimal import Decimal
import json
import math
from pathlib import Path
import sys

from check_hybrid import verify as verify_packets


# Bearer sequence, echoes, sample period (ns), acquisition delay (ns),
# source and logger slew rate (deg/s), heading bias (degrees).
CASES = {
    "TrackDynamic": ("OOO", 3, 100000000, 0, 45, 45, 0),
    "TrackSlow": ("OAO", 2, 100000000, 0, 10, 10, 0),
    "TrackStopped": ("OAO", 2, 100000000, 0, 0, 0, 0),
    "TrackDelayed": ("OAO", 2, 100000000, 4000000000, 45, 45, 0),
    "TrackBiased": ("AAA", 0, 100000000, 0, 45, 45, 25),
    "TrackSlowAperture": ("OAO", 2, 100000000, 0, 45, 10, 0),
    "TrackSampleSlow": ("OOO", 3, 3000000000, 0, 45, 45, 0),
    "TrackSampleMiss": ("OAA", 1, 2500000000, 0, 45, 45, 0),
}


def oracle(period, acquisition, rate, bias):
    error, consumption = [], [(0, 0)]
    heading, energy = 0, 0
    step_limit = math.radians(rate) * period / 1e9
    for tick in range(acquisition + period, 8000000001, period):
        north = max(0, 10 - 5 * abs(tick / 1e9 - 4))
        target = -math.atan2(north, 10)
        delta = target + math.radians(bias) - heading
        step = max(-step_limit, min(step_limit, delta))
        heading += step
        energy += 0.1 * abs(step)
        error.append((tick, abs(heading - target)))
        consumption.append((tick, energy))
    return error, consumption


def read(directory):
    data, ids = {}, {}
    for line in next(directory.glob("*.vec")).read_text().splitlines():
        fields = line.split()
        if not fields:
            continue
        if fields[0] == "vector" and fields[3] in ("pointingError:vector", "steeringEnergy:vector"):
            host = fields[2].split(".")[1]
            key = host, fields[3]
            data[key] = []
            ids[fields[1]] = key
        elif fields[0] in ids:
            data[ids[fields[0]]].append((int(Decimal(fields[2]) * 10**9), float(fields[3])))
    return data


def verify(root):
    results = json.loads((root / "results.json").read_text())
    if sorted(r["config"] for r in results) != sorted(CASES):
        raise ValueError("Incomplete optical tracking campaign")
    for r in results:
        if r["status"] or "error" in r:
            raise ValueError(r)
        name, directory = r["config"], root / r["directory"]
        _, _, period, acquisition, survey_rate, logger_rate, bias = CASES[name]
        verify_packets(directory, name, {k: v[:2] for k, v in CASES.items()})
        data = read(directory)
        for host, rate in (("surveyor", survey_rate), ("logger", logger_rate)):
            expected = oracle(period, acquisition, rate, bias)
            for metric, reference in zip(("pointingError:vector", "steeringEnergy:vector"), expected):
                samples = data[host, metric]
                if [t for t, _ in samples] != [t for t, _ in reference] or any(
                        not math.isclose(value, expected_value, abs_tol=1e-6) for (_, value), (_, expected_value)
                        in zip(samples, reference)):
                    raise ValueError(f"{name} {host} mismatch in {metric}")
    return {r["config"]: read(root / r["directory"]) for r in results}


if __name__ == "__main__":
    verify(Path(sys.argv[1]))
