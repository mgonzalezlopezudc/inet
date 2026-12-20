# SPDX-License-Identifier: LGPL-3.0-or-later
"""Reproduce the estimator from measured vectors and compare matched experiments."""

import argparse
from decimal import Decimal
import json
from pathlib import Path

import numpy as np


ANCHORS = np.array([[0, 0, -5], [25, 0, -5], [0, 25, -5], [10, 10, -35]])
ROUTE = np.loadtxt(Path(__file__).with_name("fusion-route.txt")).reshape(-1, 4)
CONFIGURATIONS = ("Fused", "DeadReckoning", "MotionDepth", "RangeDepth", "RangesOnly",
                  "Outage", "OutlierGated", "OutlierUngated", "StaleRanges", "ClockDrift",
                  "ClockCompensated", "NoRangeBiasEstimation")


def read_vectors(path):
    ids, vectors = {}, {}
    for line in path.read_text().splitlines():
        fields = line.split()
        if not fields:
            continue
        if fields[0] == "vector" and ".vehicle." in fields[2]:
            key = fields[2].rsplit(".", 1)[-1], fields[3].split(":")[0]
            ids[fields[1]] = key
            vectors[key] = []
        elif fields[0] in ids:
            vectors[ids[fields[0]]].append(tuple(map(float, fields[-2:])))
    return {key: np.asarray(rows).reshape(-1, 2) for key, rows in vectors.items()}


def recorded_vehicle_vectors(path):
    """Keep exact timestamps and event numbers for regression comparisons."""
    ids, vectors = {}, {}
    for line in path.read_text().splitlines():
        fields = line.split()
        if not fields:
            continue
        if fields[0] == "vector" and ".vehicle." in fields[2]:
            key = fields[2], fields[3]
            assert fields[4] == "ETV", (path, key, fields[4])
            assert key not in vectors
            ids[fields[1]] = key
            vectors[key] = []
        elif fields[0] in ids:
            event, timestamp, value = fields[1:]
            vectors[ids[fields[0]]].append((int(event), Decimal(timestamp), value))
    return vectors


def compare_recorded_vectors(left, right):
    a, b = recorded_vehicle_vectors(left), recorded_vehicle_vectors(right)
    assert a.keys() == b.keys(), (left, right)
    for key in a:
        assert [row[1:] for row in a[key]] == [row[1:] for row in b[key]], (left, key)
    # When a request and radio transmission start share one tick, preserve
    # their relative event order without requiring absolute event numbers.
    def request_order(vectors):
        requests = next((v for (module, signal), v in vectors.items()
                         if module.endswith(".endpoint") and signal.startswith("requestAnchor:")), [])
        starts = next((v for (module, signal), v in vectors.items()
                       if module.endswith(".radio") and signal.startswith("transmissionState:")), [])
        result = []
        for event, time, _ in requests:
            for other, tick, value in starts:
                if tick == time and value == "2":
                    result.append((time, (event > other) - (event < other)))
        return result
    assert request_order(a) == request_order(b), (left, "request/transmission order")


def compare_campaign_vectors(left, right):
    def paths(root):
        return {(r["config"], r["run"]): next((root / r["directory"]).glob("*.vec"))
                for r in json.loads((root / "results.json").read_text())}
    a, b = paths(left), paths(right)
    assert a.keys() == b.keys()
    for key in a:
        compare_recorded_vectors(a[key], b[key])


def series(vectors, module, *names):
    rows = [vectors[module, name] for name in names]
    for row in rows[1:]:
        np.testing.assert_array_equal(row[:, 0], rows[0][:, 0])
    return rows[0][:, 0], np.column_stack([row[:, 1] for row in rows])


def verify(config, vectors, anchors=ANCHORS):
    t, truth = series(vectors, "sensor", "truthX", "truthY", "truthZ")
    _, motion = series(vectors, "sensor", "deltaX", "deltaY", "deltaZ")
    _, depth = series(vectors, "sensor", "depth")
    _, actual = series(vectors, "fusion", "estimateX", "estimateY", "estimateZ",
                       "biasX", "biasY", "biasZ", "rangeBiasEstimate")
    _, observed_cov = series(vectors, "fusion", "sigmaX", "sigmaY", "sigmaZ",
                             "covXY", "covXZ", "covYZ")
    arrival, measurements = series(vectors, "sensor", "rangeStamp", "rangeAnchor",
                                   "rangeMeasured", "rangeValid")
    _, raw = series(vectors, "sensor", "rangeRaw")
    valid = measurements[:, 3] == 1
    observation_times = measurements[valid, 0]
    observation_positions = np.column_stack([
        np.interp(observation_times, ROUTE[:, 0], ROUTE[:, i]) for i in (1, 2, 3)])
    geometric_ranges = np.linalg.norm(
        observation_positions - anchors[measurements[valid, 1].astype(int)], axis=1)
    raw_errors = raw[valid, 0] - geometric_ranges
    np.testing.assert_allclose(t, np.arange(161) / 4)
    np.testing.assert_allclose(truth, np.column_stack([
        np.interp(t, ROUTE[:, 0], ROUTE[:, i]) for i in (1, 2, 3)]), atol=1e-9)
    use_motion = config not in ("RangeDepth", "RangesOnly")
    use_depth = config not in ("DeadReckoning", "RangesOnly")
    use_ranges = config not in ("DeadReckoning", "MotionDepth")
    estimate_bias = config != "NoRangeBiasEstimation"
    gate = np.inf if config == "OutlierUngated" else 16
    max_age = 0.05 if config == "StaleRanges" else 4
    initial = np.array([5.7, 4.3, -11, 0, 0, 0, 0])
    initial_cov = np.diag([4] * 3 + ([0.09] * 3 if use_motion else [0] * 3)
                          + [int(estimate_bias)])
    frames = [[] for _ in t]
    expected, covariances, diagnostics = [], [], []
    discarded = 0

    def correct(x, p, h, residual, variance):
        cross = p @ h
        s = h @ cross + variance
        nis = residual**2 / s
        if nis <= gate:
            # Equivalent covariance reduction, independent of the C++ Joseph form.
            return x + cross * residual / s, p - np.outer(cross, cross) / s, nis
        return x, p, nis

    # Recompute from the initial prior on each tick, without the C++ history
    # pruning or incremental replay optimization.
    cursor = 0
    for now, timestamp in enumerate(t):
        fresh = set()
        while cursor < len(arrival) and arrival[cursor] <= timestamp:
            stamp, anchor, value, valid = measurements[cursor]
            if use_ranges:
                if valid and stamp >= 0 and timestamp - stamp <= max_age:
                    index = int(np.argmin(np.abs(t[:now + 1] - stamp)))
                    frames[index].append((cursor, stamp, int(anchor), value))
                    fresh.add(cursor)
                else:
                    discarded += 1
            cursor += 1
        x, p = initial.copy(), initial_cov.copy()
        for i in range(now + 1):
            dt = 0 if i == 0 else t[i] - t[i - 1]
            f = np.eye(7)
            if use_motion:
                f[:3, 3:6] = -dt * np.eye(3)
                x = f @ x
                x[:3] += motion[i]
            q = np.diag([(.12 * dt)**2 if use_motion else .8**2 * dt] * 3
                        + [.005**2 * dt if use_motion else 0] * 3
                        + [.005**2 * dt if estimate_bias else 0])
            p = f @ p @ f.T + q
            if use_depth:
                h = np.array([0, 0, 1, 0, 0, 0, 0])
                x, p, _ = correct(x, p, h, -depth[i, 0] - x[2], .3**2)
            for identity, stamp, anchor, value in frames[i]:
                relative = x[:3] - anchors[anchor]
                distance = np.linalg.norm(relative)
                h = np.r_[relative / distance, 0, 0, 0, int(estimate_bias)]
                residual = value - distance - x[6]
                variance = .3**2 + (1.5 * abs(stamp - t[i]))**2
                x, p, nis = correct(x, p, h, residual, variance)
                if identity in fresh:
                    diagnostics.append((timestamp, nis <= gate, residual, nis, timestamp - stamp))
        expected.append(x)
        covariances.append(p[:3, :3])
    covariances = np.asarray(covariances)
    np.testing.assert_allclose(actual, expected, rtol=2e-8, atol=2e-8)
    expected_cov = np.column_stack([np.sqrt(covariances[:, i, i]) for i in range(3)]
                                   + [covariances[:, i, j] for i, j in ((0, 1), (0, 2), (1, 2))])
    np.testing.assert_allclose(observed_cov, expected_cov, rtol=2e-8, atol=2e-8)
    assert np.min(np.linalg.eigvalsh(covariances)) >= -1e-10
    if diagnostics:
        times, observed = series(vectors, "fusion", "rangeAccepted", "rangeInnovation",
                                 "rangeNis", "rangeAge")
        np.testing.assert_allclose(np.column_stack([times, observed]), diagnostics, rtol=2e-8, atol=2e-8)
    else:
        assert not len(vectors["fusion", "rangeAccepted"])
    assert len(vectors["fusion", "rangeDiscarded"]) == discarded
    error = np.linalg.norm(actual[:, :3] - truth, axis=1)
    sigma = np.sqrt(np.trace(covariances, axis1=1, axis2=2))
    accepted = sum(row[1] for row in diagnostics)
    summary = dict(rmse=float(np.sqrt(np.mean(error**2))),
                   outage_rmse=float(np.sqrt(np.mean(error[(t >= 12) & (t < 24)]**2))),
                   final_error=float(error[-1]), accepted=int(accepted),
                   rejected=len(diagnostics) - int(accepted), discarded=discarded,
                   final_sigma=float(sigma[-1]), final_range_bias=float(actual[-1, 6]),
                   raw_range_rmse=float(np.sqrt(np.mean(raw_errors**2))))
    return summary, (t, error, sigma, actual, truth)


def evaluate(root):
    results, traces = {}, {}
    runs = json.loads((root / "results.json").read_text())
    keys = [(run["config"], run["run"]) for run in runs]
    assert len(keys) == len(set(keys)) and set(keys) == {(c, s) for c in CONFIGURATIONS for s in range(3)}
    for run in runs:
        assert run["status"] == 0
        config, number = run["config"], run["run"]
        path = next((root / run["directory"]).glob("*.vec"))
        results[config, number], traces[config, number] = verify(config, read_vectors(path))
    for seed in range(3):
        fused = results["Fused", seed]
        assert fused["rmse"] < results["DeadReckoning", seed]["rmse"]
        assert fused["rmse"] < results["MotionDepth", seed]["rmse"]
        assert results["StaleRanges", seed]["accepted"] == 0
        assert results["StaleRanges", seed]["discarded"] > 0
        np.testing.assert_allclose(traces["StaleRanges", seed][3], traces["MotionDepth", seed][3])
        assert results["OutlierGated", seed]["rejected"] > 0
        assert results["OutlierGated", seed]["outage_rmse"] < results["OutlierUngated", seed]["outage_rmse"]
        assert results["ClockCompensated", seed]["raw_range_rmse"] < results["ClockDrift", seed]["raw_range_rmse"] / 10
        assert results["Outage", seed]["accepted"] < fused["accepted"]
        assert traces["Outage", seed][2][95] > traces["Outage", seed][2][47]
        assert traces["Outage", seed][2][-1] < traces["Outage", seed][2][95]
    return results, traces


def plot(traces, path):
    import matplotlib.pyplot as plt

    plt.rcParams["svg.hashsalt"] = "underwater-fusion"
    fig, axes = plt.subplots(2, 2, figsize=(11, 7), layout="constrained")
    for config in ("Fused", "DeadReckoning", "MotionDepth", "RangeDepth", "RangesOnly"):
        t, e, _, _, _ = traces[config, 0]
        axes[0, 0].plot(t, e, label=config)
    axes[0, 0].set(title="A. Measurement ablation", ylabel="3D error (m)")
    axes[0, 0].legend(fontsize=8, ncol=2)
    t, e, sigma, _, _ = traces["Outage", 0]
    axes[0, 1].axvspan(12, 24, color="#ddd", label="Anchors stopped")
    axes[0, 1].plot(t, e, label="3D error")
    axes[0, 1].plot(t, 2 * sigma, "--", label="2 × root covariance trace")
    axes[0, 1].set(title="B. Acoustic interruption", ylabel="Metres")
    axes[0, 1].legend(fontsize=8)
    for config in ("OutlierGated", "OutlierUngated"):
        t, e, _, _, _ = traces[config, 0]
        axes[1, 0].plot(t, e, label=config)
    axes[1, 0].axvspan(12, 24, color="#ddd", label="Outlier window")
    axes[1, 0].set(title="C. Range outliers", ylabel="3D error (m)")
    axes[1, 0].legend(fontsize=8)
    t, _, _, x, _ = traces["Fused", 0]
    axes[1, 1].plot(t, x[:, 6], label="Estimated common range bias")
    axes[1, 1].axhline(.5, linestyle="--", color="black", label="Injected bias")
    axes[1, 1].set(title="D. Bias estimation", ylabel="Range bias (m)")
    axes[1, 1].legend(fontsize=8)
    for ax in axes.flat:
        ax.set(xlabel="Simulation time (s)")
        ax.grid(alpha=.22)
    if path.suffix.lower() == ".svg":
        fig.savefig(path, metadata={"Date": None})
        path.write_text("\n".join(line.rstrip() for line in path.read_text().splitlines()) + "\n")
    else:
        fig.savefig(path)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("campaign", type=Path)
    parser.add_argument("--compare", type=Path)
    parser.add_argument("--figure", type=Path)
    args = parser.parse_args()
    results, traces = evaluate(args.campaign)
    if args.compare:
        other, other_traces = evaluate(args.compare)
        compare_campaign_vectors(args.campaign, args.compare)
        assert results.keys() == other.keys()
        for key in results:
            for left, right in zip(traces[key], other_traces[key]):
                np.testing.assert_allclose(left, right, rtol=1e-10, atol=1e-10)
            assert results[key] == other[key]
    for config in sorted({key[0] for key in results}):
        rows = [row for key, row in results.items() if key[0] == config]
        print(config, json.dumps({name: round(float(np.mean([row[name] for row in rows])), 4)
                                  for name in rows[0]}))
    if args.figure:
        plot(traces, args.figure)


if __name__ == "__main__":
    main()
