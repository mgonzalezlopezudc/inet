# SPDX-License-Identifier: LGPL-3.0-or-later
"""Verify position estimates, expirations and vehicle paths from packet timing."""
import json
import math
from pathlib import Path
import sys

from check_cooperation import NANO, Trajectory, check_samples, read


LOCALIZATION = {"Localization", "LocalizationCoplanar", "LocalizationCalibrationError", "LocalizationExpiry"}
TRACKING = {"Tracking", "TrackingHoldLast", "TrackingLoss", "TrackingStale", "TrackingStop"}


def vector(data, module, name):
    return data[module, name + ":vector"]


def estimates(data, module):
    axes = [vector(data, module, "estimate" + axis) for axis in "XYZ"]
    assert all([t for t, _ in axis] == [t for t, _ in axes[0]] for axis in axes)
    return [(x[0], (x[1], y[1], z[1])) for x, y, z in zip(*axes)]


def localization(name, data):
    module = "vehicle.app[0]"
    expected = (8, 12, -18)
    anchors = [(0, 0, -10), (30, 0, -10), (0, 30, -10),
               (30, 30, -10) if name == "LocalizationCoplanar" else (0, 0, -40)]
    arrivals = {}
    for i, position in enumerate(anchors):
        delay = 176000000 + round(math.dist(position, expected) / 1500 * NANO)
        sends = data[f"anchor[{i}].app[0]", "packetSent:vector(packetBytes)"]
        assert sends == [(500000000 + i * 400000000 + t * 2 * NANO, 32)
                         for t in range(5) if 500000000 + i * 400000000 + t * 2 * NANO < 9 * NANO]
        for t, _ in sends:
            if t + delay < 9 * NANO and not (name == "LocalizationExpiry" and 4 * NANO <= t < 6 * NANO):
                arrivals[t + delay] = (i, t, delay)
    ages = vector(data, module, "reportAge")
    assert len(arrivals) == len(ages)
    assert all(
        abs(t - actual_t) <= 1 and abs(delay / NANO - actual_age) < 1e-12
        for (t, (_, _, delay)), (actual_t, actual_age) in zip(sorted(arrivals.items()), ages)
    )
    valid = vector(data, module, "estimateValid")
    fixes = estimates(data, module)
    residuals = vector(data, module, "rangeResidual")
    if name == "LocalizationCoplanar":
        assert not valid and not fixes and not residuals
    elif name == "LocalizationCalibrationError":
        assert not valid and not fixes and residuals
        assert all(value > 0.1 for _, value in residuals)
    else:
        # Independently integrate the lifetime of each surveyed anchor report.
        events = sorted(set(arrivals) | {t + 3 * NANO for _, t, _ in arrivals.values() if t + 3 * NANO < 9 * NANO})
        samples = {}
        transitions = []
        is_valid = False
        for t in events:
            samples = {i: timestamp for i, timestamp in samples.items() if t - timestamp < 3 * NANO}
            if t in arrivals:
                i, timestamp, _ = arrivals[t]
                samples[i] = timestamp
            now_valid = len(samples) == 4
            if now_valid != is_valid:
                transitions.append((t, int(now_valid)))
                is_valid = now_valid
        assert len(transitions) == len(valid)
        assert all(abs(t - u) <= 1 and v == w for (t, v), (u, w) in zip(transitions, valid))
        assert fixes and residuals
        assert all(math.dist(position, expected) < 2e-6 for _, position in fixes)
        assert all(residual < 1e-6 for _, residual in residuals)
    print(name, "fixes", len(fixes), "validity", valid,
          "max error (m)", max((math.dist(p, expected) for _, p in fixes), default=None))


def tracking(name, data):
    module = "second.app[0]"
    target = (6, 0) if name == "TrackingStop" else (30, 0)
    target_path = Trajectory((0, 0), 1, [(500000000, target)], 20 * NANO)
    sends = data["first.app[0]", "packetSent:vector(packetBytes)"]
    assert sends == [(500000000 + 2 * i * NANO, 32) for i in range(10)]
    reports = vector(data, module, "reportAge")
    fixes = estimates(data, module)
    assert len(reports) == len(fixes)
    expected_sends = [t for t, _ in sends if name != "TrackingStale" and
                      not (name == "TrackingLoss" and 7 * NANO <= t < 13 * NANO)]
    assert len(reports) == len(expected_sends)
    commands, transitions, errors = [], [], []
    previous = None
    for sent, (received, age), (fix_time, fix) in zip(expected_sends, reports, fixes):
        assert received == fix_time and abs(age - (received - sent) / NANO) < 1e-12
        assert 0.176 <= age < 0.2
        position, _ = target_path.state(sent)
        if previous is None or received - previous >= 3 * NANO:
            if previous is not None:
                commands.append((previous + 3 * NANO, None))
                transitions.append((previous + 3 * NANO, 0))
            transitions.append((received, 1))
            velocity = (0, 0)
        elif name == "TrackingHoldLast":
            velocity = (0, 0)
        else:
            earlier, _ = target_path.state(previous)
            velocity = tuple((a - b) * NANO / (sent - previous) for a, b in zip(position, earlier))
        estimate = tuple(p + v * age for p, v in zip(position, velocity))
        assert math.dist(fix, (*estimate, -10)) < 1e-7
        commands.append((received, tuple(p + v for p, v in zip(estimate, velocity))))
        errors.append(math.dist(estimate, target_path.state(received)[0]))
        previous = sent
    assert vector(data, module, "estimateValid") == transitions
    tracker_path = Trajectory((-4, 3), 2, commands, 20 * NANO)
    check_samples(data, [target_path, tracker_path], 20 * NANO)
    separation = vector(data, "probe", "separation")
    mean = sum(v for _, v in separation) / len(separation)
    print(name, "accepted", len(fixes), "mean separation (m)", f"{mean:.6f}",
          "report RMSE (m)", f"{math.sqrt(sum(e * e for e in errors) / len(errors)):.6f}" if errors else "unavailable")
    return mean


def check(root):
    results = json.loads((root / "results.json").read_text())
    assert sorted(r["config"] for r in results) == sorted(LOCALIZATION | TRACKING)
    data, separations = {}, {}
    for result in results:
        assert result["status"] == 0 and "error" not in result, result
        name = result["config"]
        data[name] = read(root / result["directory"])
        if name in LOCALIZATION:
            localization(name, data[name])
        else:
            separations[name] = tracking(name, data[name])
    assert separations["Tracking"] < separations["TrackingHoldLast"]
    return data


if __name__ == "__main__":
    check(Path(sys.argv[1]))
