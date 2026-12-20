# SPDX-License-Identifier: LGPL-3.0-or-later
"""Reproduce the geometry-based anchor scores, selection decisions and retry timing."""

import argparse
import json
from pathlib import Path

import numpy as np

from check_fusion import ANCHORS, read_vectors, series, verify as verify_fusion
from check_waypoint_navigation import verify as verify_navigation


UNEVEN_ANCHORS = np.array([[0, 0, -5], [0, 2, -5], [0, 4, -5], [25, 25, -25]])
CONFIGURATIONS = ("RoundRobin", "Information", "RoundRobinSparse", "InformationSparse",
                  "RoundRobinUnevenGeometry", "InformationUnevenGeometry",
                  "RoundRobinSingleOutage", "RoundRobinDeferredSingleOutage",
                  "InformationSingleOutage", "InformationDeferredSingleOutage",
                  "RoundRobinAllOutage", "RoundRobinDeferredAllOutage", "InformationDeferredAllOutage",
                  "RoundRobinAdaptiveDeferredAllOutage", "InformationAdaptiveDeferredAllOutage",
                  "RoundRobinAdaptive", "InformationAdaptive", "InformationFeedbackLoss",
                  "InformationEndpointRestart", "RoundRobinWaypoint", "InformationWaypoint")
FAST_GAP, SLOW_GAP = .01, 2.
REVISIT, SCORE_AGE, BACKOFF = 12., .75, 5.
TOL = 2e-9


def scores(vectors, anchors):
    """Derive scalar-update information gains from the recorded 4x4 range subspace."""
    t, positions = series(vectors, "fusion", "estimateX", "estimateY", "estimateZ")
    _, covariance = series(vectors, "fusion", "sigmaX", "sigmaY", "sigmaZ",
                           "covXY", "covXZ", "covYZ", "rangeBiasVariance",
                           "covXRangeBias", "covYRangeBias", "covZRangeBias")
    gains = []
    for position, row in zip(positions, covariance):
        p = np.diag(np.r_[row[:3]**2, row[6]])
        for value, (i, j) in zip(row[3:6], ((0, 1), (0, 2), (1, 2))):
            p[i, j] = p[j, i] = value
        p[:3, 3] = p[3, :3] = row[7:]
        assert np.min(np.linalg.eigvalsh(p)) >= -1e-10
        candidate = []
        for anchor in anchors:
            relative = position - anchor
            distance = np.linalg.norm(relative)
            if distance <= 1e-9:
                candidate.append(0.)
                continue
            h = np.r_[relative / distance, 1.]
            cross = p @ h
            candidate.append(np.dot(cross[:3], cross[:3]) / (h @ cross + .3**2))
        gains.append(candidate)
    return t, np.asarray(gains)


def verify_selection(config, vectors, anchors):
    information = config.startswith("Information")
    backoff = BACKOFF if "Deferred" in config or config == "InformationWaypoint" else 0
    adaptive = "Adaptive" in config or config.endswith("Waypoint")
    horizon = 60 if config.endswith("Waypoint") else 40
    fixed_gap = SLOW_GAP if config.endswith("Sparse") else FAST_GAP
    segments = [(0., 12.), (24., horizon + 1e-9)] if config == "InformationEndpointRestart" else [(0., horizon + 1e-9)]
    requests = vectors["endpoint", "requestAnchor"]
    reasons = vectors["endpoint", "anchorSelectionReason"]
    selected_gains = vectors["endpoint", "selectedAnchorGain"]
    waits = vectors["endpoint", "anchorBackoffWait"]
    modes = vectors["endpoint", "fastAcquisition"]
    feedback_times, gains = scores(vectors, anchors)
    completed = vectors["sensor", "rangeValid"]
    expected_reasons, expected_gains, expected_waits = [], [], []
    active_requests = 0

    for start, end in segments:
        cursor = 0
        attempted = np.full(4, -1.)
        successful = np.full(4, -1.)
        retry = np.zeros(4)
        segment_requests = requests[(requests[:, 0] >= start) & (requests[:, 0] < end)]
        active_requests += len(segment_requests)
        if not len(segment_requests):
            raise AssertionError("Expected at least one request in each active segment")
        scheduled = .1 if start == 0 else start + FAST_GAP
        for index, (timestamp, identity) in enumerate(segment_requests):
            np.testing.assert_allclose(timestamp, scheduled, rtol=0, atol=TOL)
            order = [(cursor + offset) % 4 for offset in range(4)]
            eligible = [i for i in order if retry[i] <= timestamp + TOL]
            assert eligible, (config, timestamp, retry)
            selected = eligible[0]
            reason = 0
            feedback = np.searchsorted(feedback_times, timestamp + 1e-10, side="right") - 1
            fresh = (information and feedback >= 0 and feedback_times[feedback] >= start and
                     timestamp - feedback_times[feedback] <= SCORE_AGE + 1e-10)
            if fresh:
                due = [i for i in eligible if attempted[i] < 0 or timestamp - attempted[i] >= REVISIT - 1e-10]
                informative = [i for i in eligible if feedback_times[feedback] > successful[i]]
                if due:
                    selected = min(due, key=lambda i: attempted[i])
                    reason = 1
                elif informative:
                    selected = max(informative, key=lambda i: gains[feedback, i])
                    reason = 2
                    expected_gains.append((timestamp, gains[feedback, selected]))
            assert identity == selected + 2, (config, timestamp, int(identity), selected + 2, reason)
            if information or backoff:
                expected_reasons.append((timestamp, reason))
            attempted[selected] = timestamp
            cursor = (selected + 1) % 4
            following = segment_requests[index + 1, 0] if index + 1 < len(segment_requests) else end
            publications = completed[(completed[:, 0] >= timestamp) & (completed[:, 0] < following)]
            assert len(publications) <= 1
            if index + 1 < len(segment_requests):
                assert len(publications) == 1
            if not len(publications):
                continue
            completion, valid = publications[0]
            if valid:
                successful[selected] = completion
                retry[selected] = 0.
            elif backoff:
                retry[selected] = completion + backoff
            if adaptive:
                fast = modes[modes[:, 0] <= completion][-1, 1] == 1
                gap = FAST_GAP if fast else SLOW_GAP
            else:
                gap = fixed_gap
            scheduled = completion + gap
            if adaptive and not fast:
                for when, mode in modes:
                    if completion < when < scheduled and mode == 1:
                        scheduled = min(scheduled, max(when, completion + FAST_GAP))
            if scheduled < end - TOL and np.all(retry > scheduled + TOL):
                earliest = np.min(retry)
                expected_waits.append((scheduled, earliest - scheduled))
                scheduled = earliest
            if index + 1 == len(segment_requests):
                assert scheduled >= end - TOL, (config, timestamp, scheduled, end)
    assert active_requests == len(requests)
    for actual, expected in ((reasons, expected_reasons), (selected_gains, expected_gains), (waits, expected_waits)):
        np.testing.assert_allclose(actual, np.asarray(expected).reshape(-1, 2), rtol=1e-8, atol=TOL)
    if config == "InformationFeedbackLoss":
        fallback = reasons[(reasons[:, 0] > 13) & (reasons[:, 0] < 24), 1]
        assert len(fallback) > 0 and np.all(fallback == 0)
    if config == "InformationEndpointRestart":
        assert not np.any((requests[:, 0] >= 12) & (requests[:, 0] < 24))
        assert requests[requests[:, 0] >= 24][0, 1] == 2
    if "DeferredAllOutage" in config:
        assert len(waits) > 0
    return requests, reasons, waits, feedback_times, gains


def evaluate(root, replay_filter=True):
    results, traces = {}, {}
    for run in json.loads((root / "results.json").read_text()):
        assert run["status"] == 0, run
        config, seed = run["config"], run["run"]
        anchors = UNEVEN_ANCHORS if config.endswith("UnevenGeometry") else ANCHORS
        vectors = read_vectors(next((root / run["directory"]).glob("*.vec")))
        requests, reasons, waits, feedback_times, gains = verify_selection(config, vectors, anchors)
        waypoint_summary = None
        if config.endswith("Waypoint"):
            waypoint_summary, _ = verify_navigation("GuardedAdaptive", vectors)
        elif replay_filter and config != "InformationFeedbackLoss":
            verify_fusion(config, vectors, anchors)
        t, estimates = series(vectors, "fusion", "estimateX", "estimateY", "estimateZ")
        reference_times, truth = series(vectors, "sensor", "truthX", "truthY", "truthZ")
        indices = np.searchsorted(reference_times, t)
        np.testing.assert_array_equal(reference_times[indices], t)
        errors = np.linalg.norm(estimates - truth[indices], axis=1)
        valid = vectors["sensor", "rangeValid"][:, 1]
        uncertainty = vectors["fusion", "positionUncertainty"][:, 1]
        _, velocity_bias = series(vectors, "fusion", "biasX", "biasY", "biasZ")
        bias_error = np.linalg.norm(velocity_bias - np.array([.16, -.10, .07]), axis=1)
        summary = dict(requests=len(requests), failed=int(np.sum(valid == 0)),
                       rmse=float(np.sqrt(np.mean(errors**2))), finalUncertainty=float(uncertainty[-1]),
                       informationChoices=int(np.sum(reasons[:, 1] == 2)),
                       revisits=int(np.sum(reasons[:, 1] == 1)),
                       cooldownWaits=len(waits))
        for i in range(4):
            summary[f"anchor{i + 2}"] = int(np.sum(requests[:, 1] == i + 2))
        if waypoint_summary:
            summary["missionTime"] = waypoint_summary["missionTime"]
            summary["outsideTolerance"] = waypoint_summary["outsideTolerance"]
            summary["requestsBeforeCompletion"] = waypoint_summary["requestsBeforeCompletion"]
        results[config, seed] = summary
        traces[config, seed] = (t, errors, uncertainty, requests, reasons, feedback_times, gains, bias_error)
    assert set(results) == {(config, seed) for config in CONFIGURATIONS for seed in range(3)}
    for seed in range(3):
        assert results["Information", seed]["informationChoices"] > 0
        assert results["InformationUnevenGeometry", seed]["revisits"] >= 4
        assert results["RoundRobinDeferredSingleOutage", seed]["failed"] < results["RoundRobinSingleOutage", seed]["failed"]
        assert results["InformationDeferredAllOutage", seed]["cooldownWaits"] > 0
    return results, traces


def compare_vectors(left, right):
    """Compare every previously recorded input, state and decision series across modes."""
    def paths(root):
        return {(run["config"], run["run"]): next((root / run["directory"]).glob("*.vec"))
                for run in json.loads((root / "results.json").read_text())}
    first, second = paths(left), paths(right)
    assert first.keys() == second.keys()
    for key in first:
        a, b = read_vectors(first[key]), read_vectors(second[key])
        assert a.keys() == b.keys(), key
        for name in a:
            np.testing.assert_array_equal(a[name], b[name], err_msg=str((key, name)))


def plot(results, traces, path):
    import matplotlib.pyplot as plt

    plt.rcParams["svg.hashsalt"] = "underwater-anchor-selection"
    fig, axes = plt.subplots(2, 2, figsize=(11, 7.5), layout="constrained")
    ax = axes[0, 0]
    ax.scatter(*UNEVEN_ANCHORS[:, :2].T, marker="^", color="#6a3d9a", s=75, label="Clustered survey")
    ax.scatter(*ANCHORS[:, :2].T, marker="o", facecolors="none", edgecolors="#0072b2", s=85, label="Spread survey")
    from check_fusion import ROUTE
    ax.plot(ROUTE[:, 1], ROUTE[:, 2], color="#009e73", label="Vehicle track")
    for i, point in enumerate(UNEVEN_ANCHORS):
        ax.annotate("abcd"[i], point[:2], xytext=(6, 3), textcoords="offset points")
    ax.set(title="A. Two surveyed anchor geometries (top view)", xlabel="X (m)", ylabel="Y (m)", aspect="equal",
           xlim=(-2, 27), ylim=(-2, 27))
    ax.legend(fontsize=8)
    ax = axes[0, 1]
    for config, color, label in (("RoundRobinUnevenGeometry", "#0072b2", "Round robin"),
                                  ("InformationUnevenGeometry", "#009e73", "Information-based")):
        t, error, _, *_ = traces[config, 0]
        ax.plot(t, error, color=color, label=label)
    ax.set(title="B. Localization in clustered geometry", xlabel="Simulation time (s)", ylabel="3D error (m)")
    ax.legend(fontsize=8)
    ax = axes[1, 0]
    configs = ("RoundRobinUnevenGeometry", "InformationUnevenGeometry")
    for index, config in enumerate(configs):
        counts = [np.mean([results[config, seed][f"anchor{i}"] for seed in range(3)]) for i in range(2, 6)]
        ax.bar(np.arange(4) + (index - .5) * .35, counts, width=.35, label=("Round robin", "Information-based")[index],
               color=("#0072b2", "#009e73")[index])
    ax.set(title="C. Mean requests by anchor", xlabel="Anchor identity", ylabel="Requests", xticks=np.arange(4), xticklabels=list("abcd"))
    ax.legend(fontsize=8)
    ax = axes[1, 1]
    ax.axvspan(12, 28, color="#ddd", label="Anchor a stopped")
    configs = ("RoundRobinSingleOutage", "RoundRobinDeferredSingleOutage", "InformationDeferredSingleOutage")
    for i, config in enumerate(configs):
        _, _, _, requests, *_ = traces[config, 0]
        times = requests[requests[:, 1] == 2, 0]
        ax.scatter(times, np.full(len(times), i), marker="|", s=90,
                   color=("#0072b2", "#e69f00", "#009e73")[i])
    ax.set(title="D. Requests to the interrupted anchor", xlabel="Simulation time (s)",
           yticks=np.arange(3), yticklabels=["Round robin", "Round robin + deferral", "Information + deferral"], ylim=(-.6, 2.6))
    ax.legend(fontsize=8)
    for ax in axes.flat:
        ax.grid(alpha=.22)
    fig.savefig(path, metadata={"Date": None})
    if path.suffix.lower() == ".svg":
        path.write_text("\n".join(line.rstrip() for line in path.read_text().splitlines()) + "\n")


def plot_outage(traces, path):
    import matplotlib.pyplot as plt

    plt.rcParams["svg.hashsalt"] = "anchor-adaptive-outage"
    fig, axes = plt.subplots(1, 2, figsize=(10, 4), layout="constrained")
    for config, label, color in (("RoundRobinAdaptiveDeferredAllOutage", "Round robin", "#0072b2"),
                                  ("InformationAdaptiveDeferredAllOutage", "Information-based", "#009e73")):
        rows = [traces[config, seed] for seed in range(3)]
        for ax, index in zip(axes, (1, 7)):
            ax.plot(rows[0][0], np.mean([row[index] for row in rows], axis=0), color=color, label=label)
    axes[0].set(title="A. Position error", ylabel="Mean 3D error (m)")
    axes[1].set(title="B. Velocity bias estimation error", ylabel="Mean bias error (m/s)")
    for ax in axes:
        ax.axvspan(12, 24, color="#ddd", label="All anchors stopped")
        ax.set(xlabel="Simulation time (s)")
        ax.grid(alpha=.22)
        ax.legend(fontsize=8)
    fig.savefig(path, metadata={"Date": None})
    if path.suffix.lower() == ".svg":
        path.write_text("\n".join(line.rstrip() for line in path.read_text().splitlines()) + "\n")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("campaign", type=Path)
    parser.add_argument("--compare", type=Path)
    parser.add_argument("--figure", type=Path)
    parser.add_argument("--outage-figure", type=Path)
    args = parser.parse_args()
    results, traces = evaluate(args.campaign)
    if args.compare:
        other, other_traces = evaluate(args.compare, replay_filter=False)
        assert results == other
        for key in results:
            for left, right in zip(traces[key], other_traces[key]):
                np.testing.assert_allclose(left, right, rtol=1e-10, atol=1e-10)
        compare_vectors(args.campaign, args.compare)
    for config in CONFIGURATIONS:
        rows = [results[config, seed] for seed in range(3)]
        print(config, json.dumps({name: round(float(np.mean([row[name] for row in rows])), 4)
                                 for name in rows[0]}))
    if args.figure:
        plot(results, traces, args.figure)
    if args.outage_figure:
        plot_outage(traces, args.outage_figure)


if __name__ == "__main__":
    main()
