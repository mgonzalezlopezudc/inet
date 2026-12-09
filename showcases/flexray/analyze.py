#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later

"""Read the seed-0 showcase vectors, print the measured values, and plot them."""

import argparse
from decimal import Decimal
from pathlib import Path
import re

import matplotlib
import numpy as np
from omnetpp.scave import results

matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.lines import Line2D


SHOWCASE = Path(__file__).resolve().parent
CONFIGURATIONS = {
    "wakeup": ("PassiveWakeup", "StarWakeup", "SequentialWakeup"),
    "startup": ("ClusterStartup", "LateIntegration", "SingleColdstarter"),
    "synchronization": ("OscillatorDrift", "NominalClocks"),
    "synchronization-steps": ("NominalReference", "FrequencyStep", "TemporaryFrequencyStep"),
    "scheduling": ("EarlierSlotEmpty", "EarlierSlotOccupied"),
}
STUDY_DIRECTORIES = {
    "synchronization-steps": "synchronization",
}
SIGNALS = (
    "controllerState", "cycleStarted", "frameTransmissionStarted", "receivedOnA",
    "receivedOnB", "remoteWakeupChannel", "runIssued", "wakeupCompletedChannel",
    "offsetCorrection", "offsetCorrectionStatus", "rateCorrection", "rateCorrectionStatus",
    "driftRateChanged",
)
GREEN, BLUE, ORANGE = "#007f75", "#2263a4", "#b44b20"
CHANNEL_COLORS = {"A": BLUE, "B": GREEN}
NORMAL_ACTIVE = 1
WAKEUP_SEND = 6
COLDSTART_COLLISION_RESOLUTION = 9


def load_runs(study, directory):
    configurations = CONFIGURATIONS[study]
    paths = [directory / f"{name}-#0.vec" for name in configurations]
    missing = [str(path) for path in paths if not path.is_file()]
    if missing:
        raise ValueError(f"Missing vector files: {', '.join(missing)}")
    results.set_inputs([str(path) for path in paths])
    expression = " OR ".join(f'name =~ "{signal}:vector"' for signal in SIGNALS)
    vectors = results.get_vectors(expression, include_runattrs=True)
    if set(vectors.configname) != set(configurations) or set(vectors.runnumber) != {"0"} or set(vectors.seedset) != {"0"}:
        raise ValueError(f"Expected one run 0 with seed 0 for each {study} configuration")
    runs = {}
    for configuration, group in vectors.groupby("configname"):
        if group.runID.nunique() != 1 or group.duplicated(["module", "name"]).any():
            raise ValueError(f"Ambiguous vector recordings in {configuration}")
        runs[configuration] = {
            (row.module.removeprefix("FlexRayShowcase."), row.name.removesuffix(":vector")):
                (row.vectime, row.vecvalue)
            for row in group.itertuples()
        }
    return runs


def timestamps(run, module, signal, value=None):
    times, values = run[module, signal]
    return times if value is None else times[values == value]


def single_timestamp(times):
    if len(times) != 1:
        raise ValueError(f"Expected exactly one event, got {len(times)}")
    return times[0]


def plot_wakeup(runs):
    cases = (
        ("PassiveWakeup", 0, "Passive bus · A"),
        ("StarWakeup", 0, "Sleeping star · A"),
        ("SequentialWakeup", 1, "Mixed cluster · B first"),
        ("SequentialWakeup", 0, "Mixed cluster · A second"),
    )
    figure, axis = plt.subplots(figsize=(8, 3.6), layout="constrained")
    for row, (configuration, channel, _) in enumerate(cases):
        run = runs[configuration]
        if any(len(timestamps(run, f"node[{node}].host", "runIssued")) for node in range(3)):
            raise ValueError(f"Unexpected RUN in {configuration}")
        completion = single_timestamp(timestamps(run, "node[0].host", "wakeupCompletedChannel", channel))
        starts = timestamps(run, "node[0].flexray.controller", "controllerState", WAKEUP_SEND)
        start = starts[starts < completion][-1]
        peers = [single_timestamp(timestamps(run, f"node[{node}].host", "remoteWakeupChannel", channel)) for node in (1, 2)]
        if not start < min(peers) <= max(peers) < completion:
            raise ValueError(f"Unexpected wakeup event order in {configuration}")
        end = (completion - start) * 1e6
        axis.hlines(row, 0, end, color="0.79", lw=2, zorder=1)
        for node, peer in enumerate(peers, start=1):
            axis.scatter((peer - start) * 1e6, row + (node - 1.5) * 0.26,
                         color=CHANNEL_COLORS["AB"[channel]], marker=("o", "s")[node - 1])
        axis.scatter(end, row, color=ORANGE, marker="D", zorder=3)
        print(f"{configuration} {'AB'[channel]}: start {start*1e3:.6f} ms, "
              f"peers {peers[0]*1e3:.6f}/{peers[1]*1e3:.6f} ms, completion {completion*1e3:.6f} ms")
    axis.set(yticks=range(len(cases)), yticklabels=[case[2] for case in cases],
             xlabel="Time since the wakeup pattern started (µs)", xlim=(0, 360), ylim=(3.5, -0.5))
    markers = [Line2D([], [], linestyle="none", marker="o", color="0.35", label="ECU 1 wakes"),
               Line2D([], [], linestyle="none", marker="s", color="0.35", label="ECU 2 wakes"),
               Line2D([], [], linestyle="none", marker="D", color=ORANGE, label="Sender returns to READY")]
    axis.legend(handles=markers, loc="lower center", bbox_to_anchor=(0.5, 1.02), ncols=3, frameon=False)
    axis.grid(axis="x", color="0.9")
    return figure


def plot_startup(runs):
    cases = ("Both coldstarters available", "Ordinary ECU starts at 100 ms", "Second coldstarter stays silent")
    figure, axes = plt.subplots(3, 1, figsize=(8, 6), layout="constrained", sharex=True)
    for axis, configuration, caption in zip(axes, CONFIGURATIONS["startup"], cases):
        run = runs[configuration]
        active = []
        for node in range(3):
            requests = timestamps(run, f"node[{node}].host", "runIssued")
            entries = timestamps(run, f"node[{node}].flexray.controller", "controllerState", NORMAL_ACTIVE)
            axis.scatter(requests * 1e3, np.full(len(requests), node), color=BLUE, marker=">", label="Host issues RUN" if node == 0 else None)
            axis.scatter(entries * 1e3, np.full(len(entries), node), color=GREEN, marker="o", label="Normal active" if node == 0 else None)
            active.append(float(entries[0]) if len(entries) else None)
        deliveries = timestamps(run, "node[2].host", "receivedOnA", 3)
        axis.scatter(deliveries[:1] * 1e3, [2.26] * min(len(deliveries), 1), color=ORANGE, marker="D", label="ECU 2's first slot 3 delivery")
        if configuration == "SingleColdstarter":
            attempts = timestamps(run, "node[0].flexray.controller", "controllerState", COLDSTART_COLLISION_RESOLUTION)
            if len(attempts) < 2 or any(time is not None for time in active) or len(deliveries):
                raise ValueError("Expected the single coldstarter to retry without reaching normal communication")
            attempt_marker = axis.scatter(attempts * 1e3, np.zeros(len(attempts)), color=ORANGE, marker="|", s=100,
                                          label="Coldstart attempt")
            axis.legend(handles=[attempt_marker], frameon=False, loc="center right")
            print(f"{configuration}: coldstart attempts at {attempts * 1e3} ms")
        elif any(time is None for time in active) or not len(deliveries) or deliveries[0] <= active[2]:
            raise ValueError(f"Missing normal operation or delivery in {configuration}")
        axis.set(title=caption, yticks=range(3), yticklabels=("ECU 0", "ECU 1", "ECU 2"), ylim=(2.65, -0.55), xlim=(0, 140))
        axis.grid(axis="x", color="0.9")
        values = [f"{time*1e3:.6f}" if time is not None else "—" for time in active]
        first_delivery = f"{deliveries[0]*1e3:.6f}" if len(deliveries) else "—"
        print(f"{configuration}: normal active {' / '.join(values)} ms, ECU 2 slot 3 {first_delivery} ms")
    axes[-1].set_xlabel("Simulation time (ms)")
    axes[0].legend(loc="lower center", bbox_to_anchor=(0.5, 1.28), ncols=3, frameon=False)
    return figure


def verify_elog_quiescence(elog_path, step_times):
    """Verify no FlexRayWireSignal transmission in elog overlaps any scripted drift-step timestamp."""
    steps = [Decimal(str(t)) for t in step_times]
    spans = []
    for line in Path(elog_path).read_text(encoding="utf-8").splitlines():
        if line.startswith("ES ") and "FlexRayWireSignal" in line:
            st_m = re.search(r"\bst\s+([0-9.eE+-]+)", line)
            len_m = re.search(r"\bl\s+(\d+)", line)
            if st_m and len_m:
                start = Decimal(st_m.group(1))
                dur = Decimal(int(len_m.group(1))) / Decimal("10000000")
                spans.append((start, start + dur))
    for step in steps:
        for s, e in spans:
            if s <= step <= e:
                raise ValueError(f"Wire activity [{s}, {e}] spans scripted drift step t={step}")
    return len(spans)


def plot_synchronization_steps(runs):
    figure, axes = plt.subplots(3, 1, figsize=(8, 6.2), layout="constrained", sharex=True)
    cycle_counts = np.arange(12, 40)
    styles = (
        ("NominalReference", "NominalReference (0 ppm)", BLUE, "s"),
        ("FrequencyStep", "FrequencyStep (+100 ppm at 107.034 ms)", ORANGE, "^"),
        ("TemporaryFrequencyStep", "TemporaryFrequencyStep (+100 -> 0 ppm)", GREEN, "o"),
    )
    spreads = {}
    rates = {}
    for cfg, label, color, marker in styles:
        run = runs[cfg]
        cycle_starts = np.array([
            [single_timestamp(timestamps(run, f"node[{node}].flexray.controller", "cycleStarted", count))
             for count in cycle_counts]
            for node in range(3)
        ])
        spread = np.ptp(cycle_starts, axis=0) * 1e6
        spreads[cfg] = spread
        if np.max(spread) >= 3:
            raise ValueError(f"Cycle-start spread exceeds 3 us in {cfg}: {np.max(spread)}")
        axes[0].plot(cycle_counts, spread, marker=marker, markersize=4, color=color, label=label)

        r_times, r_vals = run["node[0].flexray.controller", "rateCorrection"]
        o_times, o_vals = run["node[0].flexray.controller", "offsetCorrection"]
        # Map correction times to their cycle index on node[0].
        n0_starts = cycle_starts[0]
        r_cycles = [int(cycle_counts[np.searchsorted(n0_starts, t, side="right") - 1])
                    for t in r_times if n0_starts[0] <= t <= n0_starts[-1] + 0.005]
        r_sel = [v for t, v in zip(r_times, r_vals) if n0_starts[0] <= t <= n0_starts[-1] + 0.005]
        o_cycles = [int(cycle_counts[np.searchsorted(n0_starts, t, side="right") - 1])
                    for t in o_times if n0_starts[0] <= t <= n0_starts[-1] + 0.005]
        o_sel = [v for t, v in zip(o_times, o_vals) if n0_starts[0] <= t <= n0_starts[-1] + 0.005]
        rates[cfg] = (r_times, r_vals)
        axes[1].step(r_cycles, r_sel, where="post", color=color, marker=marker, markersize=4)
        axes[2].plot(o_cycles, o_sel, color=color, marker=marker, markersize=4)
        print(f"{cfg}: spread {min(spread):.6f}..{max(spread):.6f} us, final rateCorrection={r_vals[-1]:.0f}")

    # Assert pre-step identity (cycles 12..16), FrequencyStep persistent rate != 0, and TemporaryFrequencyStep restoration to 0.
    if not np.allclose(spreads["NominalReference"][:5], spreads["FrequencyStep"][:5], rtol=0, atol=1e-12):
        raise ValueError("FrequencyStep diverges from NominalReference before 107.034 ms step")
    if not np.allclose(spreads["NominalReference"][:5], spreads["TemporaryFrequencyStep"][:5], rtol=0, atol=1e-12):
        raise ValueError("TemporaryFrequencyStep diverges from NominalReference before 107.034 ms step")
    if rates["FrequencyStep"][1][-1] == 0:
        raise ValueError("Expected non-zero steady rateCorrection after persistent +100 ppm step")
    if rates["TemporaryFrequencyStep"][1][-1] != 0:
        raise ValueError("Expected rateCorrection to return to 0 after 0 ppm restore")

    for ax in axes:
        ax.axvline(16.9, color="0.5", linestyle="--", linewidth=1)
        ax.axvline(20.9, color="0.5", linestyle=":", linewidth=1)
        ax.grid(color="0.9")
    axes[0].set(ylabel="Cycle spread (µs)", title="Synchronization response to runtime NIT oscillator steps")
    axes[1].set(ylabel="ECU 0 rate (mt)")
    axes[2].set(ylabel="ECU 0 offset (mt)", xlabel="Communication cycle count")
    axes[0].legend(frameon=False, loc="lower center", bbox_to_anchor=(0.5, 1.15), ncols=2)
    return figure


def plot_synchronization(runs):
    figure, axis = plt.subplots(figsize=(8, 3.7), layout="constrained")
    cycle_counts = np.arange(24, 40)
    for configuration, name, color, marker in (
        ("NominalClocks", "Three nominal oscillators", BLUE, "s"),
        ("OscillatorDrift", "−100 / +100 / 0 ppm", GREEN, "o"),
    ):
        run = runs[configuration]
        cycle_starts = np.array([
            [single_timestamp(timestamps(run, f"node[{node}].flexray.controller", "cycleStarted", count))
             for count in cycle_counts]
            for node in range(3)
        ])
        spread = np.ptp(cycle_starts, axis=0) * 1e6
        if np.max(spread) >= 3:
            raise ValueError(f"Cycle-start spread exceeds 3 µs in {configuration}")
        axis.plot(cycle_counts, spread, marker=marker, markersize=4, color=color, label=name)
        print(f"{configuration}: phase spread {min(spread):.6f}–{max(spread):.6f} µs over cycles 24–39")
    axis.set(xlabel="Communication cycle count", ylabel="Latest minus earliest ECU cycle start (µs)",
             xticks=[24, 27, 30, 33, 36, 39], ylim=(0, None))
    axis.legend(frameon=False, loc="lower center", bbox_to_anchor=(0.5, 1.02), ncols=2)
    axis.grid(color="0.9")
    return figure


def plot_scheduling(runs):
    figure, axes = plt.subplots(1, 2, figsize=(9, 3.7), width_ratios=(1, 2), layout="constrained", sharey=True)
    observations = []
    for row, configuration in enumerate(CONFIGURATIONS["scheduling"]):
        run = runs[configuration]
        leader = "node[0].flexray.controller"
        start = single_timestamp(timestamps(run, leader, "cycleStarted", 8))
        end = single_timestamp(timestamps(run, leader, "cycleStarted", 9))

        def in_cycle(module, signal, slot):
            events = timestamps(run, module, signal, slot)
            return (events[(start <= events) & (events < end)] - start) * 1e6

        static = single_timestamp(in_cycle("node[0].flexray.phyA", "frameTransmissionStarted", 3))
        axes[0].scatter(static, row * 2, color=BLUE, marker="o", label="Slot 3" if row == 0 else None)
        slot86 = in_cycle("node[0].flexray.phyA", "frameTransmissionStarted", 86)
        axes[1].scatter(slot86, np.full(len(slot86), row * 2), color=ORANGE, marker="s")
        later = []
        for channel, offset in (("A", 0), ("B", 1)):
            start87 = single_timestamp(in_cycle(f"node[1].flexray.phy{channel}", "frameTransmissionStarted", 87))
            delivery = single_timestamp(in_cycle("node[2].host", f"receivedOn{channel}", 87))
            if delivery <= start87:
                raise ValueError(f"Slot 87 {channel} delivery precedes transmission")
            later.append(start87)
            axes[1].hlines(row * 2 + offset, start87, delivery, color="0.79", lw=2, zorder=1)
            axes[1].scatter(start87, row * 2 + offset, color=CHANNEL_COLORS[channel], marker="o", zorder=3)
            axes[1].scatter(delivery, row * 2 + offset, color=CHANNEL_COLORS[channel], marker="x", zorder=3)
            print(f"{configuration} {channel}: slot 87 starts {start87:.6f} µs, delivered {delivery:.6f} µs")
        observations.append((static, slot86, *later))
        print(f"{configuration}: static slot 3 starts {static:.6f} µs after the leader's cycle start")
    empty, occupied = observations
    if len(empty[1]) or len(occupied[1]) != 1 or occupied[2] <= empty[2] or not np.allclose([empty[0], empty[3]], [occupied[0], occupied[3]], rtol=0, atol=1e-6):
        raise ValueError("An occupied slot 86 must move slot 87 on A only, with static slot 3 fixed")
    labels = ("Empty · A", "Empty · B", "Occupied on A · A", "Occupied on A · B")
    axes[0].set(title="Static window", xlim=(69, 80), yticks=range(4), yticklabels=labels, ylim=(3.6, -0.6))
    axes[1].set(title="Dynamic window", xlim=(2972, 3055))
    axes[0].legend(frameon=False, loc="lower center", bbox_to_anchor=(0.5, 1.12))
    markers = [Line2D([], [], linestyle="none", marker="o", color="0.35", label="Slot 87 starts"),
               Line2D([], [], linestyle="none", marker="x", color="0.35", label="ECU 2 receives slot 87"),
               Line2D([], [], linestyle="none", marker="s", color=ORANGE, label="Slot 86")]
    axes[1].legend(handles=markers, frameon=False, ncols=2, loc="lower center", bbox_to_anchor=(0.5, 1.12))
    for axis in axes:
        axis.grid(axis="x", color="0.9")
    figure.supxlabel("Time since ECU 0's cycle 8 start (µs)")
    return figure


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("study", choices=(*CONFIGURATIONS, "all"))
    parser.add_argument("--results", type=Path, help="directory containing one vector subdirectory per study")
    parser.add_argument("--output", type=Path, default=SHOWCASE / "results", help="directory for the PNG figures")
    options = parser.parse_args()
    plot = {
        "wakeup": plot_wakeup,
        "startup": plot_startup,
        "synchronization": plot_synchronization,
        "synchronization-steps": plot_synchronization_steps,
        "scheduling": plot_scheduling,
    }
    options.output.mkdir(parents=True, exist_ok=True)
    studies = CONFIGURATIONS if options.study == "all" else (options.study,)
    for study in studies:
        study_dir = STUDY_DIRECTORIES.get(study, study)
        if options.results:
            candidate = options.results / study
            if candidate.is_dir():
                directory = candidate
            elif (options.results / study_dir).is_dir():
                directory = options.results / study_dir
            else:
                directory = options.results
        else:
            directory = SHOWCASE / study_dir / "results"
        runs = load_runs(study, directory)
        figure = plot[study](runs)
        figure.savefig(options.output / f"{study}.png", dpi=150)
        plt.close(figure)


if __name__ == "__main__":
    main()
