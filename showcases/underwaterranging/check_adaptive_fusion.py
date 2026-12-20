# SPDX-License-Identifier: LGPL-3.0-or-later
"""Verify adaptive ranging decisions and measure the packet/accuracy trade-off."""

import argparse
import json
from pathlib import Path

import numpy as np

from check_fusion import read_vectors, series, verify, compare_campaign_vectors


FAST_GAP = 0.01
RELAXED_GAP = 2.0
LOW = 0.55
HIGH = 0.85
MAX_AGE = 0.75
HORIZON = 40
CONFIGURATIONS = ("FixedFast", "FixedRelaxed", "Adaptive", "FastOutage",
                  "RelaxedOutage", "AdaptiveOutage", "AdaptiveOutageEarlierThreshold", "FastOutliers",
                  "RelaxedOutliers", "AdaptiveOutliers", "AdaptiveFeedbackLoss",
                  "AdaptiveEndpointRestart")


def expected_modes(uncertainty, segments, high):
    """Derive hysteresis and expiry transitions solely from feedback times."""
    transitions = []
    for start, end in segments:
        fast = True
        expiry = None
        transitions.append((start, 1))
        for timestamp, value in uncertainty:
            if not start <= timestamp < end:
                continue
            if expiry is not None and expiry < timestamp and not fast:
                fast = True
                transitions.append((expiry, 1))
            expiry = timestamp + MAX_AGE
            if fast and value <= LOW:
                fast = False
                transitions.append((timestamp, 0))
            elif not fast and value >= high:
                fast = True
                transitions.append((timestamp, 1))
        if expiry is not None and expiry < end and not fast:
            transitions.append((expiry, 1))
    return np.asarray(transitions)


def verify_schedule(config, vectors):
    requests = vectors["endpoint", "requestAnchor"]
    modes = vectors["endpoint", "fastAcquisition"]
    uncertainty = vectors["fusion", "positionUncertainty"]
    t, sigmas = series(vectors, "fusion", "sigmaX", "sigmaY", "sigmaZ")
    np.testing.assert_array_equal(t, uncertainty[:, 0])
    np.testing.assert_allclose(np.linalg.norm(sigmas, axis=1), uncertainty[:, 1], atol=1e-10)
    adaptive = config.startswith("Adaptive")
    segments = [(0, 12), (24, HORIZON + 1e-9)] if config == "AdaptiveEndpointRestart" else [(0, HORIZON + 1e-9)]
    if adaptive:
        high = .8 if config == "AdaptiveOutageEarlierThreshold" else HIGH
        expected = expected_modes(uncertainty, segments, high)
        np.testing.assert_allclose(modes, expected, rtol=0, atol=1e-9)
    else:
        assert not len(modes)
    completed = vectors["sensor", "rangeValid"][:, 0]
    expedited = 0
    active_requests = 0
    for start, end in segments:
        segment_requests = requests[(requests[:, 0] >= start) & (requests[:, 0] < end)]
        active_requests += len(segment_requests)
        np.testing.assert_array_equal(segment_requests[:, 1], 2 + np.arange(len(segment_requests)) % 4)
        np.testing.assert_allclose(segment_requests[0, 0], .1 if start == 0 else start + FAST_GAP,
                                   atol=1e-9, rtol=0)
        for index, (request, _) in enumerate(segment_requests):
            following = segment_requests[index + 1, 0] if index + 1 < len(segment_requests) else end
            publications = completed[(completed >= request) & (completed < following)]
            assert len(publications) <= 1
            if index + 1 < len(segment_requests):
                assert len(publications) == 1
            if not len(publications):
                continue
            completion = publications[0]
            if adaptive:
                fast = modes[modes[:, 0] <= completion][-1, 1] == 1
            else:
                fast = config in ("FixedFast", "FastOutage", "FastOutliers")
            scheduled = completion + (FAST_GAP if fast else RELAXED_GAP)
            if adaptive and not fast:
                for when, mode in modes:
                    if completion < when < scheduled and mode == 1:
                        scheduled = min(scheduled, max(when, completion + FAST_GAP))
                        expedited += 1
            if index + 1 < len(segment_requests):
                np.testing.assert_allclose(following, scheduled, atol=2e-9, rtol=0)
            else:
                assert scheduled >= end - 2e-9
    assert active_requests == len(requests)
    if config == "AdaptiveFeedbackLoss":
        # The filter stops, while the independent ranging endpoint continues.
        assert not np.any((uncertainty[:, 0] >= 12) & (uncertainty[:, 0] < 24))
        last_feedback = uncertainty[uncertainty[:, 0] < 12][-1, 0]
        assert np.any((modes[:, 0] == last_feedback + MAX_AGE) & (modes[:, 1] == 1))
        assert np.any((requests[:, 0] > last_feedback + MAX_AGE) & (requests[:, 0] < 24))
    if config == "AdaptiveEndpointRestart":
        assert not np.any((requests[:, 0] >= 12) & (requests[:, 0] < 24))
    return requests, modes, expedited


def evaluate(root):
    results, traces = {}, {}
    for run in json.loads((root / "results.json").read_text()):
        assert run["status"] == 0, run
        config, seed = run["config"], run["run"]
        assert (config, seed) not in results
        vectors = read_vectors(next((root / run["directory"]).glob("*.vec")))
        requests, modes, expedited = verify_schedule(config, vectors)
        if config != "AdaptiveFeedbackLoss":
            # Independently replay the underlying position filter for the
            # different timing and availability of acoustic observations.
            verify(config, vectors)
        t, estimates = series(vectors, "fusion", "estimateX", "estimateY", "estimateZ")
        truth_times, positions = series(vectors, "sensor", "truthX", "truthY", "truthZ")
        indices = np.searchsorted(truth_times, t)
        np.testing.assert_array_equal(truth_times[indices], t)
        errors = np.linalg.norm(estimates - positions[indices], axis=1)
        uncertainty = vectors["fusion", "positionUncertainty"][:, 1]
        results[config, seed] = dict(requests=len(requests),
                                     valid_ranges=int(np.sum(vectors["sensor", "rangeValid"][:, 1])),
                                     rmse=float(np.sqrt(np.mean(errors**2))),
                                     final_uncertainty=float(uncertainty[-1]),
                                     expedited=expedited)
        traces[config, seed] = (t, errors, uncertainty, requests, modes)
    assert set(results) == {(config, seed) for config in CONFIGURATIONS for seed in range(3)}
    for seed in range(3):
        for adaptive, fast, relaxed in (("Adaptive", "FixedFast", "FixedRelaxed"),
                                        ("AdaptiveOutage", "FastOutage", "RelaxedOutage"),
                                        ("AdaptiveOutliers", "FastOutliers", "RelaxedOutliers")):
            assert results[relaxed, seed]["requests"] < results[adaptive, seed]["requests"] < results[fast, seed]["requests"]
        assert results["AdaptiveOutageEarlierThreshold", seed]["expedited"] > 0
        assert results["AdaptiveFeedbackLoss", seed]["expedited"] > 0
    return results, traces


def plot(results, traces, path):
    import matplotlib.pyplot as plt

    plt.rcParams["svg.hashsalt"] = "adaptive-underwater-ranging"
    fig, axes = plt.subplots(2, 2, figsize=(11, 7), layout="constrained")
    colors = ("#0072b2", "#e69f00", "#009e73")
    for index, configs in enumerate((("FixedFast", "FixedRelaxed", "Adaptive"),
                                     ("FastOutage", "RelaxedOutage", "AdaptiveOutage"))):
        ax = axes[0, index]
        if index:
            ax.axvspan(12, 24, color="#ddd", label="Anchors stopped")
        for config, color in zip(configs, colors):
            t, e, _, _, _ = traces[config, 0]
            ax.plot(t, e, color=color, label=config)
        ax.set(title=("A. Continuous availability", "B. Acoustic interruption")[index],
               xlabel="Simulation time (s)", ylabel="3D error (m)")
        ax.legend(fontsize=8)
    ax = axes[1, 0]
    t, _, sigma, requests, modes = traces["AdaptiveOutage", 0]
    ax.axvspan(12, 24, color="#ddd", label="Anchors stopped")
    ax.plot(t, sigma, color=colors[0], label="Position uncertainty")
    ax.axhline(LOW, color=colors[2], linestyle="--", label="Relax threshold")
    ax.axhline(HIGH, color=colors[1], linestyle="--", label="Fast threshold")
    ax.scatter(requests[:, 0], np.full(len(requests), .05), marker="|", color="#6a3d9a",
               label="Acoustic requests", s=65)
    ax.set(title="C. Adaptive scheduling during outage", xlabel="Simulation time (s)", ylabel="Uncertainty (m)")
    ax.legend(fontsize=8, ncol=2)
    ax = axes[1, 1]
    for configs, marker in ((("FixedFast", "FixedRelaxed", "Adaptive"), "o"),
                            (("FastOutage", "RelaxedOutage", "AdaptiveOutage"), "s"),
                            (("FastOutliers", "RelaxedOutliers", "AdaptiveOutliers"), "^")):
        for config, color in zip(configs, colors):
            rows = [results[config, seed] for seed in range(3)]
            x = np.mean([r["requests"] for r in rows])
            y = np.mean([r["rmse"] for r in rows])
            ax.scatter(x, y, color=color, marker=marker, s=60)
    from matplotlib.lines import Line2D
    labels = [Line2D([], [], color=color, marker="o", linestyle="", label=label)
              for color, label in zip(colors, ("Fixed fast", "Fixed relaxed", "Adaptive"))]
    labels += [Line2D([], [], color="black", marker=marker, linestyle="", label=label)
               for marker, label in zip(("o", "s", "^"), ("Continuous", "Outage", "Outliers"))]
    ax.legend(handles=labels, fontsize=8, ncol=2)
    ax.set(title="D. Accuracy versus acoustic traffic", xlabel="Mean requests per run", ylabel="Mean 3D RMSE (m)")
    for ax in axes.flat:
        ax.grid(alpha=.22)
    fig.savefig(path, metadata={"Date": None})
    if path.suffix.lower() == ".svg":
        path.write_text("\n".join(line.rstrip() for line in path.read_text().splitlines()) + "\n")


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
        assert results == other
        for key in results:
            for left, right in zip(traces[key], other_traces[key]):
                np.testing.assert_allclose(left, right, rtol=1e-10, atol=1e-10)
    for config in CONFIGURATIONS:
        rows = [results[config, seed] for seed in range(3)]
        print(config, json.dumps({name: round(float(np.mean([row[name] for row in rows])), 4)
                                  for name in rows[0]}))
    if args.figure:
        plot(results, traces, args.figure)


if __name__ == "__main__":
    main()
