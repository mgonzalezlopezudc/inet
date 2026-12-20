# SPDX-License-Identifier: LGPL-3.0-or-later
"""Reproduce the waypoint decisions and relative mobility from recorded observations."""

import argparse
import json
from pathlib import Path

import numpy as np

from check_fusion import read_vectors, series, compare_campaign_vectors


START = np.array([5, 5, -12])
WAYPOINTS = np.array([[10, 5, -12], [10, 10, -14], [5, 10, -12], START])
TOLERANCE = 1.1
HOLD_THRESHOLD = .85
RESUME_THRESHOLD = .55
MAX_STEP = 1
MAX_AGE = .75
HORIZON = 60
CONFIGURATIONS = ("Guarded", "GuardedConservative", "Naive", "GuardedOutage", "NaiveOutage",
                  "GuardedAdaptive", "GuardedAdaptiveConservative", "GuardedAdaptiveOutage",
                  "GuardedNoRanges", "NaiveNoRanges", "GuardedFeedbackLoss", "GuardedControllerRestart")


def expected_decisions(config, times, estimates, uncertainty):
    """Derive control decisions from measurements without consulting mobility."""
    guarded = not config.startswith("Naive")
    multiplier = 2 if config.endswith("Conservative") else 1.5
    states, commands, decisions, completed = [], [], [], []
    current_state = 4
    next_waypoint = 0
    blocked = guarded
    active = False
    expiry = None

    def transition(time, state):
        nonlocal current_state
        if current_state != state:
            states.append((time, state))
            current_state = state

    def wait(time):
        nonlocal blocked, expiry
        blocked = guarded
        expiry = None
        transition(time, 0)
        commands.append((time, 0, 0, 0))

    events = [(0, "start", None)]
    if config == "GuardedControllerRestart":
        events += [(15, "stop", None), (23, "start", None)]
    events += [(time, "estimate", i) for i, time in enumerate(times)]
    # Lifecycle events precede navigation samples at the same instant.
    events.sort(key=lambda event: (event[0], event[1] == "estimate"))
    for time, kind, index in events:
        if expiry is not None and expiry < time:
            wait(expiry)
        if kind == "start":
            active = True
            if next_waypoint == len(WAYPOINTS):
                transition(time, 3)
            else:
                wait(time)
        elif kind == "stop":
            active = False
            expiry = None
            transition(time, 4)
            commands.append((time, 0, 0, 0))
        elif active and next_waypoint < len(WAYPOINTS):
            position, sigma = estimates[index], uncertainty[index]
            expiry = time + MAX_AGE
            if guarded and sigma >= HOLD_THRESHOLD:
                blocked = True
            elif guarded and sigma <= RESUME_THRESHOLD:
                blocked = False
            margin = multiplier * sigma if guarded else 0
            delta = WAYPOINTS[next_waypoint] - position
            distance = np.linalg.norm(delta)
            decisions.append((time, next_waypoint, distance, margin))
            if blocked:
                transition(time, 1)
                commands.append((time, 0, 0, 0))
                continue
            if distance + margin <= TOLERANCE:
                completed.append((time, next_waypoint))
                next_waypoint += 1
                if next_waypoint == len(WAYPOINTS):
                    expiry = None
                    transition(time, 3)
                    commands.append((time, 0, 0, 0))
                    continue
                delta = WAYPOINTS[next_waypoint] - position
                distance = np.linalg.norm(delta)
            transition(time, 2)
            if distance > MAX_STEP:
                delta = delta / distance * MAX_STEP
            commands.append((time, *delta))
    if expiry is not None and expiry <= HORIZON:
        wait(expiry)
    return tuple(np.asarray(rows, dtype=float).reshape(-1, n)
                 for rows, n in ((states, 2), (commands, 4), (decisions, 4), (completed, 2)))


def integrate_commands(commands, sample_times):
    """Integrate bounded-speed relative commands, including interruptions at any tick."""
    origin = START.astype(float)
    displacement = np.zeros(3)
    start = duration = 0.
    cursor = 0

    def position(time):
        if duration == 0:
            return origin.copy()
        return origin + displacement * min(1., (time - start) / duration)

    samples = []
    for time in sample_times:
        while cursor < len(commands) and commands[cursor, 0] <= time:
            when, *delta = commands[cursor]
            origin = position(when)
            displacement = np.asarray(delta)
            # The mobility rounds up the 1 m/s travel duration to a simulation tick.
            duration = np.ceil(np.linalg.norm(displacement) * 1e9) / 1e9
            start = when
            cursor += 1
        samples.append(position(time))
    return np.asarray(samples)


def verify(config, vectors):
    times, estimate = series(vectors, "fusion", "estimateX", "estimateY", "estimateZ")
    _, sigmas = series(vectors, "fusion", "sigmaX", "sigmaY", "sigmaZ")
    _, uncertainty = series(vectors, "fusion", "positionUncertainty")
    uncertainty = uncertainty[:, 0]
    np.testing.assert_allclose(uncertainty, np.linalg.norm(sigmas, axis=1), atol=1e-10)
    covariance = np.zeros((len(times), 3, 3))
    _, cross = series(vectors, "fusion", "covXY", "covXZ", "covYZ")
    for i in range(3):
        covariance[:, i, i] = sigmas[:, i]**2
    for index, (i, j) in enumerate(((0, 1), (0, 2), (1, 2))):
        covariance[:, i, j] = covariance[:, j, i] = cross[:, index]
    assert np.min(np.linalg.eigvalsh(covariance)) >= -1e-10
    states = vectors["controller", "navigationState"]
    command_times, displacements = series(vectors, "controller", "commandX", "commandY", "commandZ")
    commands = np.column_stack((command_times, displacements))
    decision_times, values = series(vectors, "controller", "decisionWaypoint", "estimatedDistance", "arrivalMargin")
    decisions = np.column_stack((decision_times, values))
    completed = vectors["controller", "completedWaypoint"]
    for actual, expected in zip((states, commands, decisions, completed),
                                expected_decisions(config, times, estimate, uncertainty)):
        np.testing.assert_allclose(actual, expected, rtol=1e-9, atol=1e-9)
    t, truth = series(vectors, "sensor", "truthX", "truthY", "truthZ")
    np.testing.assert_array_equal(t, np.arange(241) / 4)
    np.testing.assert_allclose(truth, integrate_commands(commands, t), rtol=0, atol=2e-7)
    assert np.all(np.linalg.norm(displacements, axis=1) <= MAX_STEP + 1e-9)
    acceptance_times = completed[:, 0]
    indices = np.searchsorted(t, acceptance_times)
    np.testing.assert_array_equal(t[indices], acceptance_times)
    actual_distance = np.linalg.norm(truth[indices] - WAYPOINTS[completed[:, 1].astype(int)], axis=1)
    bad = int(np.sum(actual_distance > TOLERANCE + 1e-9))
    if config == "GuardedNoRanges":
        assert not len(completed)
        np.testing.assert_allclose(truth, np.broadcast_to(START, truth.shape), atol=1e-9)
    if config == "GuardedFeedbackLoss":
        assert not np.any((times >= 12) & (times < 20))
        assert np.any((states[:, 0] == 12.5) & (states[:, 1] == 0))
        # The exact zero command at expiry exercises cancellation even if
        # the previous command has already reached its target.
        hold = commands[commands[:, 0] == 12.5]
        np.testing.assert_array_equal(hold[:, 1:], np.zeros((1, 3)))
        np.testing.assert_allclose(truth[(t >= 12.5) & (t < 20)],
                                   np.broadcast_to(truth[t == 12.5], truth[(t >= 12.5) & (t < 20)].shape))
    if config == "GuardedControllerRestart":
        assert np.any(acceptance_times < 15)
        assert not np.any((acceptance_times >= 15) & (acceptance_times < 23))
        assert len(completed) == len(WAYPOINTS)
        np.testing.assert_allclose(truth[(t >= 15) & (t < 23)],
                                   np.broadcast_to(truth[t == 15], truth[(t >= 15) & (t < 23)].shape))
    mission_time = float(acceptance_times[-1]) if len(completed) == len(WAYPOINTS) else None
    requests = vectors["endpoint", "requestAnchor"]
    summary = dict(accepted=len(completed), outsideTolerance=bad,
                   missionTime=mission_time,
                   meanArrivalError=float(np.mean(actual_distance)) if len(completed) else None,
                   requests=len(requests),
                   requestsBeforeCompletion=int(np.sum(requests[:, 0] <= (mission_time if mission_time is not None else HORIZON))))
    return summary, (t, truth, times, uncertainty, states, completed, actual_distance, commands)


def evaluate(root):
    results, traces = {}, {}
    for run in json.loads((root / "results.json").read_text()):
        assert run["status"] == 0, run
        key = run["config"], run["run"]
        assert key not in results
        results[key], traces[key] = verify(key[0], read_vectors(next((root / run["directory"]).glob("*.vec"))))
    assert set(results) == {(config, seed) for config in CONFIGURATIONS for seed in range(3)}
    for seed in range(3):
        assert results["Guarded", seed]["accepted"] == 4
        assert results["Guarded", seed]["outsideTolerance"] < results["Naive", seed]["outsideTolerance"]
        assert results["GuardedOutage", seed]["outsideTolerance"] < results["NaiveOutage", seed]["outsideTolerance"]
        assert results["NaiveNoRanges", seed]["outsideTolerance"] > 0
        assert results["GuardedNoRanges", seed]["requests"] == results["NaiveNoRanges", seed]["requests"] == 0
    interrupted_commands = []
    for seed in range(3):
        commands = traces["GuardedFeedbackLoss", seed][-1]
        previous = commands[commands[:, 0] < 12][-1]
        interrupted_commands.append(previous[0] + np.linalg.norm(previous[1:]) > 12.5)
    assert any(interrupted_commands)
    return results, traces


def plot(results, traces, path):
    import matplotlib.pyplot as plt
    from matplotlib.patches import Circle

    plt.rcParams["svg.hashsalt"] = "underwater-waypoint-navigation"
    fig, axes = plt.subplots(2, 2, figsize=(11, 8), layout="constrained")
    colors = {"Naive": "#e69f00", "Guarded": "#0072b2", "GuardedAdaptive": "#009e73",
              "GuardedAdaptiveConservative": "#6a3d9a"}
    ax = axes[0, 0]
    for config in ("Naive", "Guarded", "GuardedAdaptive"):
        _, truth, *_ = traces[config, 0]
        ax.plot(truth[:, 0], truth[:, 1], label=config, color=colors[config])
    for i, waypoint in enumerate(WAYPOINTS):
        ax.add_patch(Circle(waypoint[:2], TOLERANCE, facecolor="#e8e8e8", edgecolor="#999", alpha=.4))
        ax.scatter(*waypoint[:2], marker="x", color="black", zorder=5)
        ax.text(waypoint[0] + .15, waypoint[1] + .2, str(i + 1), fontsize=9)
    ax.set(title="A. Actual survey tracks (top view)", xlabel="X (m)", ylabel="Y (m)", aspect="equal")
    ax.legend(fontsize=8, loc="lower center")
    ax = axes[0, 1]
    _, _, t, sigma, states, _, _, _ = traces["GuardedOutage", 0]
    ax.axvspan(12, 24, color="#ddd", label="Anchors stopped")
    labeled_hold = False
    for (start, state), (end, _) in zip(states[:-1], states[1:]):
        if state == 1:
            ax.axvspan(start, end, color="#e69f00", alpha=.25,
                       label=None if labeled_hold else "Controller holding")
            labeled_hold = True
    ax.plot(t, sigma, color=colors["Guarded"], label="Position uncertainty")
    ax.axhline(HOLD_THRESHOLD, color="#d55e00", linestyle="--", label="Hold threshold")
    ax.axhline(RESUME_THRESHOLD, color="#009e73", linestyle="--", label="Resume threshold")
    ax.set(title="B. Uncertainty and mobility holds", xlabel="Simulation time (s)", ylabel="Uncertainty (m)")
    ax.legend(fontsize=8)
    ax = axes[1, 0]
    for config in colors:
        values = np.asarray([traces[config, seed][6] for seed in range(3)])
        ax.plot(np.arange(1, 5), values.mean(axis=0), marker="o", color=colors[config], label=config)
    ax.axhline(TOLERANCE, color="black", linestyle="--", label="Arrival tolerance")
    ax.set(title="C. Mean true distance when accepting a waypoint",
           xlabel="Waypoint", ylabel="3D distance (m)", xticks=np.arange(1, 5))
    ax.legend(fontsize=7)
    ax = axes[1, 1]
    for config, color in (("Naive", colors["Naive"]), ("Guarded", colors["Guarded"]),
                          ("GuardedAdaptive", colors["GuardedAdaptive"]),
                          ("GuardedAdaptiveConservative", colors["GuardedAdaptiveConservative"]),
                          ("NaiveOutage", colors["Naive"]), ("GuardedOutage", colors["Guarded"]),
                          ("GuardedAdaptiveOutage", colors["GuardedAdaptive"])):
        rows = [results[config, seed] for seed in range(3)]
        x = np.mean([r["missionTime"] for r in rows])
        y = np.mean([r["outsideTolerance"] for r in rows])
        ax.scatter(x, y, color=color, marker="s" if config.endswith("Outage") else "o", label=config, s=60)
    ax.set(title="D. Completion time and premature acceptance",
           xlabel="Mean declared completion time (s)", ylabel="Mean acceptances outside tolerance")
    ax.legend(fontsize=7, ncol=2)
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
        summary = {}
        for name in rows[0]:
            values = [row[name] for row in rows if row[name] is not None]
            summary[name] = round(float(np.mean(values)), 4) if values else None
        print(config, json.dumps(summary))
    if args.figure:
        plot(results, traces, args.figure)


if __name__ == "__main__":
    main()
