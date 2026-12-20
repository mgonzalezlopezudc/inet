# SPDX-License-Identifier: LGPL-3.0-or-later
"""Plot checked fleet decisions and sampled positions using OMNeT++ results."""

import argparse
import json
import math
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.colors import ListedColormap, BoundaryNorm
from matplotlib.patches import Patch
import numpy as np
from omnetpp.scave import results

from check_fleet import check


TASK_CASES = {
    "FleetTaskNominal": "Nominal",
    "FleetTaskTie": "Tie",
    "FleetTaskInfeasible": "Infeasible",
    "FleetTaskCollision": "Collision",
    "FleetTaskRecovery": "Recovery",
    "FleetTaskAsymmetricLoss": "Partial loss",
    "FleetTaskSurplus": "4 vehicles",
    "FleetTaskCrashMoving": "Crash/rejoin",
    "FleetTaskBattery": "5 J reserve",
    "FleetTaskBatteryNoReserve": "0 J reserve",
}
FORMATION_CASES = {
    "FleetFormationNominal": "Nominal",
    "FleetFormationLeaderCrash": "Leader crash",
    "FleetFormationRejoin": "Rejoin",
    "FleetFormationMinority": "Minority",
    "FleetFormationBlackout": "Blackout",
    "FleetFormationSplitVote": "Split vote",
}
TASK_SIGNALS = ("taskSelected", "roundX", "roundY", "roundZ")
FORMATION_SIGNALS = ("leaderSelected", "positionX", "positionY", "positionZ")
COLORS = ("#216489", "#c56a30", "#43856c")


def seconds(value):
    if value.endswith("ms"):
        return float(value[:-2]) / 1000
    assert value.endswith("s"), value
    return float(value[:-1])


def extract(root):
    """Load one native vector run per case with effective configuration metadata."""
    extracted = {}
    for entry in json.loads((root / "results.json").read_text()):
        paths = list((root / entry["directory"]).glob("*.vec"))
        assert len(paths) == 1, entry
        path = paths[0]
        results.set_inputs([str(path)])
        runs = results.get_runs("*", include_runattrs=True, include_itervars=True)
        assert len(runs) == 1, path
        run = runs.iloc[0]
        name = run.configname
        assert name == entry["config"] and entry["status"] == 0
        assert name not in extracted, (name, path)
        assert run.seedset == "0" and run.repetition == "0" and not run.iterationvars, run
        assert run.network == ("CooperativeFleetTasks" if name in TASK_CASES else "CooperativeFleetFormation")
        config_frame = results.get_config_entries("*")
        # Configuration rows retain evaluation order (first match wins).
        config = dict(zip(reversed(config_frame.name), reversed(config_frame.value)))
        assert config.get("warmup-period", "0s") == "0s", path
        names = TASK_SIGNALS if name in TASK_CASES else (*FORMATION_SIGNALS, "firstX", "firstY", "secondX", "secondY")
        filter_expression = " OR ".join(f'name =~ "{signal}:vector"' for signal in names)
        frame = results.get_vectors(filter_expression, include_attrs=True)
        vectors = {}
        for row in frame.itertuples():
            module = row.module.split(".", 1)[1]
            assert row.name in [signal + ":vector" for signal in names]
            assert row.runID == run.runID
            assert row.recordingmode == "vector"
            assert module.endswith(".app[0]") or module.startswith("probe[")
            key = module, row.name.removesuffix(":vector")
            assert key not in vectors
            times = np.asarray(row.vectime)
            values = np.asarray(row.vecvalue)
            assert len(times) == len(values) and np.all(np.diff(times) > 0)
            assert np.all(np.isfinite(values))
            if names.index(key[1]) > 0:
                assert row.unit == "m"
            vectors[key] = dict(zip(times, values))
        extracted[name] = config, vectors
        print(f"{name}: {path}, seed {run.seedset}, {len(vectors)} vectors")
    return extracted


def samples(vectors, prefix, rank, signal):
    return vectors.get((f"{prefix}[{rank}].app[0]", signal), {})


def point(vectors, prefix, rank, signal, time):
    coordinates = [samples(vectors, prefix, rank, signal + axis).get(time) for axis in "XYZ"]
    if all(value is None for value in coordinates):
        return None
    assert all(value is not None for value in coordinates)
    return np.array(coordinates)


def schedule(config):
    period = seconds(config["**.app[0].roundPeriod"])
    epoch = seconds(config["**.app[0].epoch"])
    deadline = seconds(config["**.app[0].decisionOffset"])
    starts = np.arange(epoch, seconds(config["sim-time-limit"]) - deadline, period)
    return starts, starts + deadline


def task_metrics(config, vectors):
    starts, deadlines = schedule(config)
    tasks = [json.loads(config[f"**.app[0].task{rank}"]) for rank in range(3)]
    counts, costs = [], []
    for start, deadline in zip(starts, deadlines):
        selected = []
        cost = 0
        roster_size = len(json.loads(config["**.app[0].roster"]).split())
        for rank in range(roster_size):
            choice = samples(vectors, "vehicle", rank, "taskSelected").get(deadline, -1)
            if choice >= 0:
                assert choice == int(choice) and choice < len(tasks)
                selected.append(choice)
                position = point(vectors, "vehicle", rank, "round", start)
                assert position is not None, (rank, start)
                cost += math.dist(position, tasks[int(choice)])
        assert len(selected) == len(set(selected))
        counts.append(len(selected))
        costs.append(cost if selected else math.nan)
    return counts, costs


def formation_metrics(config, vectors):
    starts, deadlines = schedule(config)
    offsets = np.array(json.loads(config["**.app[0].offsets"])).reshape(3, 3)
    decisions = np.full((3, len(starts)), -2)
    progress = np.full((3, len(starts)), np.nan)
    errors = np.full(len(starts), np.nan)
    for i, (start, deadline) in enumerate(zip(starts, deadlines)):
        positions = [point(vectors, "node", rank, "position", start) for rank in range(3)]
        for rank, position in enumerate(positions):
            leader = samples(vectors, "node", rank, "leaderSelected").get(deadline, -2)
            assert leader in (-2, -1, 0, 1, 2)
            decisions[rank, i] = leader
            if position is not None:
                progress[rank, i] = position[0]
        leaders = set(decisions[:, i]) - {-2, -1}
        assert len(leaders) <= 1
        if leaders:
            leader = leaders.pop()
            follower_errors = [
                np.linalg.norm(positions[rank] - positions[leader] - offsets[rank] + offsets[leader])
                for rank in range(3)
                if rank != leader and decisions[rank, i] == leader
            ]
            if follower_errors:
                errors[i] = np.sqrt(np.mean(np.square(follower_errors)))
    traces = [vectors[("probe[0]", "firstX")], vectors[("probe[0]", "secondX")],
              vectors[("probe[1]", "secondX")]]
    lateral = [vectors[("probe[0]", "firstY")], vectors[("probe[0]", "secondY")],
               vectors[("probe[1]", "secondY")]]
    sample_times = np.array(list(traces[0]))
    assert all(list(trace) == list(sample_times) for trace in traces + lateral)
    positions = np.array([[list(x.values()), list(y.values())] for x, y in zip(traces, lateral)]).transpose(0, 2, 1)
    # All physical pairs, including inactive vehicles. A rigid translation leaves
    # the expected pair offsets unchanged even as the elected leader changes.
    adjusted = positions - offsets[:, None, :2]
    squared_errors = [np.sum((adjusted[i] - adjusted[j])**2, axis=1)
                      for i, j in ((0, 1), (0, 2), (1, 2))]
    geometry_error = np.sqrt(np.mean(squared_errors, axis=0))
    return starts, deadlines, decisions, progress, errors, traces, sample_times, geometry_error


def render(task_data, formation_data, output):
    fig = plt.figure(figsize=(15, 11), layout="constrained")
    grid = fig.add_gridspec(3, 2, height_ratios=(1, 1, 1))
    count_axis = fig.add_subplot(grid[0, 0])
    cost_axis = fig.add_subplot(grid[0, 1])
    election_axis = fig.add_subplot(grid[1:, 0])
    progress_axis = fig.add_subplot(grid[1, 1])
    error_axis = fig.add_subplot(grid[2, 1])
    x = np.arange(len(task_data))
    for index, color in enumerate(COLORS[:2]):
        label = f"Round {index + 1}"
        centers = x + (index - 0.5) * 0.36
        counts = [count[index] for count, _ in task_data.values()]
        costs = [cost[index] for _, cost in task_data.values()]
        bars = count_axis.bar(centers, counts, width=0.36, label=label, color=color)
        count_axis.bar_label(bars, padding=2, fontsize=9)
        bars = cost_axis.bar(centers, costs, width=0.36, color=color)
        cost_axis.bar_label(bars, labels=[f"{cost:.1f}" if np.isfinite(cost) else "" for cost in costs],
                            padding=2, fontsize=8)
        for center, cost in zip(centers, costs):
            if not np.isfinite(cost):
                cost_axis.scatter(center, 0, marker="x", color=color, zorder=3, clip_on=False)
    for axis in (count_axis, cost_axis):
        axis.set_xticks(x, TASK_CASES.values(), rotation=25, ha="right")
        axis.set_ylim(bottom=0)
    count_axis.set(title="A   Assigned tasks", ylabel="Distinct tasks", yticks=[0, 1, 2, 3], ylim=(0, 3.65))
    count_axis.legend(frameon=False, loc="upper left", ncol=2, fontsize=9)
    cost_axis.set(title="B   Travel cost of selected tasks", ylabel="Sum of remaining travel (m)")
    cost_axis.set_ylim(top=1.20 * max(cost for _, costs in task_data.values() for cost in costs if np.isfinite(cost)))
    cost_axis.text(0.99, 0.98, "×  No task assigned", transform=cost_axis.transAxes, ha="right", va="top", fontsize=9)

    matrices = [value[2] for value in formation_data.values()]
    matrix = np.vstack(matrices)
    deadlines = next(iter(formation_data.values()))[1]
    palette = ("#eeeeee", "#b2b2b2", *COLORS)
    election_axis.imshow(matrix, aspect="auto", interpolation="nearest", cmap=ListedColormap(palette),
                         norm=BoundaryNorm(np.arange(-2.5, 3.0, 1), len(palette)))
    for i, row in enumerate(matrix):
        for j, choice in enumerate(row):
            label = str(choice) if choice >= 0 else ("×" if choice == -1 else "–")
            election_axis.text(j, i, label, ha="center", va="center",
                               color="white" if choice >= 0 else "#444444", fontsize=9)
    labels = [f"{label} · AUV {rank}" for label in FORMATION_CASES.values() for rank in range(3)]
    election_axis.set(title="C   Local election outcomes", xlabel="Decision time (s)",
                      xticks=np.arange(len(deadlines)), xticklabels=[f"{t:g}" for t in deadlines],
                      yticks=np.arange(len(labels)), yticklabels=labels)
    for index in range(3, len(labels), 3):
        election_axis.axhline(index - 0.5, color="white", lw=3)
    for index in range(1, len(deadlines)):
        election_axis.axvline(index - 0.5, color="white", lw=0.5, alpha=0.5)
    election_axis.legend(handles=[Patch(color=c, label=l) for c, l in zip(palette,
                         ("No decision", "No majority", "Leader 0", "Leader 1", "Leader 2"))],
                         loc="upper center", bbox_to_anchor=(0.5, -0.10), ncol=3, frameon=False, fontsize=9)

    traces = formation_data["FleetFormationRejoin"][5]
    for rank in (0, 2, 1):
        trace = traces[rank]
        progress_axis.plot(list(trace), list(trace.values()), label=f"AUV {rank}",
                           color=COLORS[rank], lw=2, ls="--" if rank == 1 else "-")
    progress_axis.axvline(15, color="#555555", linestyle="--", lw=1)
    progress_axis.axvline(35, color="#555555", linestyle="--", lw=1)
    for t, label in ((15, "Crash"), (35, "Restart")):
        progress_axis.text(t + 1, 0.98, label, transform=progress_axis.get_xaxis_transform(),
                           va="top", fontsize=9)
    progress_axis.set(title="D   Rejoin: measured movement", xlabel="Time (s)", ylabel="X position (m)")
    handles, labels = progress_axis.get_legend_handles_labels()
    progress_axis.legend([handles[i] for i in (0, 2, 1)], [labels[i] for i in (0, 2, 1)],
                         loc="lower right", frameon=False, ncol=3, fontsize=9)
    for name, color, style in (
        ("FleetFormationNominal", COLORS[0], "-"),
        ("FleetFormationRejoin", COLORS[2], "-"),
        ("FleetFormationLeaderCrash", COLORS[1], "--"),
    ):
        times, error = formation_data[name][-2:]
        error_axis.plot(times, error, label=FORMATION_CASES[name], ls=style, lw=2, color=color)
    for t in (15, 35):
        error_axis.axvline(t, color="#555555", linestyle="--", lw=1)
    error_axis.set(title="E   Formation geometry including inactive vehicles", xlabel="Time (s)",
                   ylabel="RMS pairwise slot error (m)")
    error_axis.legend(frameon=False, fontsize=9, loc="upper left")
    for axis in (count_axis, cost_axis, progress_axis, error_axis):
        axis.spines[["top", "right"]].set_visible(False)
        axis.grid(axis="y", alpha=0.15)
        axis.set_axisbelow(True)
    fig.savefig(output, dpi=170)
    plt.close(fig)


def main(roots, output):
    extracted = {}
    for root in roots:
        checked = check(root)
        native = extract(root)
        assert set(checked) == set(native)
        assert not set(native) & set(extracted), "Duplicate configuration"
        for name, (_, vectors) in native.items():
            for (module, signal), samples in vectors.items():
                # The checker uses integer nanoseconds and independently reads the original vectors.
                reference = checked[name][(module, signal + ":vector")]
                assert [(round(time * 1e9), value) for time, value in samples.items()] == reference
        extracted.update(native)
    assert set(extracted) == set(TASK_CASES) | set(FORMATION_CASES), extracted.keys()
    tasks = {name: task_metrics(*extracted[name]) for name in TASK_CASES}
    formations = {name: formation_metrics(*extracted[name]) for name in FORMATION_CASES}
    for name, (counts, costs) in tasks.items():
        print(name, "assigned", counts, "selected travel cost (m)", costs)
    for name, (_, _, decisions, progress, errors, _, _, geometry) in formations.items():
        print(name, "leaders", decisions.tolist(), "X (m)", progress.tolist(), "slot RMS (m)", errors.tolist())
        print("  All-vehicle pairwise slot RMS (m): peak", float(np.max(geometry)), "final", float(geometry[-1]))
    render(tasks, formations, output)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", nargs="+", type=Path)
    parser.add_argument("--output", type=Path, default=Path(__file__).with_name("doc") / "fleet-autonomy.png")
    args = parser.parse_args()
    main(args.root, args.output)
