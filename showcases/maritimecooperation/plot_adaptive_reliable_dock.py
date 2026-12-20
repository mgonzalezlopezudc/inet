# SPDX-License-Identifier: LGPL-3.0-or-later
"""Reproduce the adaptive charging and reliable docking result figure."""

import argparse
import json
import math
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.lines import Line2D
from matplotlib.patches import Patch
import numpy as np
from omnetpp.scave import results

from check_adaptive_reliable_dock import check


NANO = 10**9
BLUE, ORANGE, GREEN, GRAY = "#216489", "#c56a30", "#43856c", "#777777"
SIGNALS = {
    "dockState": "", "dockMessageSent": "", "dockMessageReceived": "",
    "dockRetry": "", "queueLength": "", "chargingPower": "W",
    "selectedChargeDuration": "s", "powerConsumption": "W",
    "powerGeneration": "W", "residualEnergyCapacity": "J",
}
MISSION_COMPLETE, MISSION_REFUSED = 12, 13
RELEASE, CANCEL, RELEASE_ACK, CANCEL_ACK = 5, 6, 9, 10
SINGLE = {
    "AdaptiveFixed": "Fixed (30 J)",
    "AdaptiveCharge": "Adaptive (30 J)",
    "AdaptivePartial": "2 s cap (30 J)",
    "AdaptiveInsufficientClearance": "1 s cap, long clearance (30 J)",
    "AdaptiveNoNeed": "Zero charge at berth (145 J)",
    "AdaptiveSufficient": "Direct survey (70 J)",
}
PRIORITY = {
    "AdaptivePriorityFixed": "Fixed",
    "AdaptivePriority": "Adaptive",
    "AdaptivePriorityMargin": "+5 J margin",
    "AdaptivePriorityQueueCap": "2 s queue cap",
}
EXCHANGES = {
    "ReliablePriorityCancelOff": "Retries off",
    "ReliablePrioritySynchronizedRetries": "Synchronized",
    "ReliablePriorityCancel": "Staggered exchange",
}


def extract(roots, checked):
    """Load exact manifest runs using native OMNeT++ vector queries."""
    paths = []
    for root in roots:
        for entry in json.loads((root / "results.json").read_text()):
            files = list((root / entry["directory"]).glob("*.vec"))
            assert len(files) == 1 and entry["status"] == 0, entry
            paths.extend(files)
    results.set_inputs([str(path) for path in paths])
    runs = results.get_runs("*", include_runattrs=True, include_itervars=True)
    assert len(runs) == len(paths) == len(checked)
    assert set(runs.configname) == set(checked)
    names = dict(zip(runs.runID, runs.configname))
    for run in runs.itertuples():
        assert run.seedset == "0" and run.repetition == "0" and not run.iterationvars, run
        assert run.network in ("CooperativeVehicles", "CooperativeSharedDock"), run
    configs = {name: {} for name in names.values()}
    for row in results.get_config_entries("*").itertuples():
        configs[names[row.runID]].setdefault(row.name, row.value)
    for config in configs.values():
        assert config.get("warmup-period", "0s") == "0s"
    filter_expression = " OR ".join(f'name =~ "{name}:vector"' for name in SIGNALS)
    frame = results.get_vectors(filter_expression, include_attrs=True)
    data = {name: {} for name in configs}
    for row in frame.itertuples():
        module = row.module.split(".", 1)[1]
        if not module.endswith((".app[0]", ".energyStorage")):
            continue
        case = names[row.runID]
        key = (module, row.name)
        assert row.recordingmode == "vector" and row.unit == SIGNALS[row.name.removesuffix(":vector")]
        assert key not in data[case] and len(row.vectime) == len(row.vecvalue)
        assert np.all(np.diff(row.vectime) >= 0) and np.all(np.isfinite(row.vecvalue))
        samples = [(round(time * NANO), float(value)) for time, value in zip(row.vectime, row.vecvalue)]
        assert samples == checked[case][key], (case, key)
        data[case][key] = samples
    for case in data:
        print(case, len(data[case]), "validated native vectors;", configs[case]["sim-time-limit"], "horizon")
    return configs, data


def signal(data, module, name):
    return data.get((module, name + ":vector"), [])


def events(data, node, name, value):
    return [time/NANO for time, v in signal(data, node + ".app[0]", name) if v == value]


def end_time(config):
    value = config["sim-time-limit"]
    assert value.endswith("s")
    return float(value[:-1])


def energy_trace(config, data, host):
    """Integrate sample-and-hold measured storage power through the full run."""
    storage = host + ".energyStorage"
    cap_key = "*.vehicle[*].energyStorage.nominalCapacity" if host.startswith("vehicle") else f"*.{host}.energyStorage.nominalCapacity"
    nominal = config[cap_key]
    assert nominal.endswith("J")
    capacity = float(nominal[:-1])
    recorded = signal(data, storage, "residualEnergyCapacity")
    assert recorded[0][0] == 0
    energy = recorded[0][1]
    consumption = {0: 0.0, **dict(signal(data, storage, "powerConsumption"))}
    generation = {0: 0.0, **dict(signal(data, storage, "powerGeneration"))}
    times = sorted(set(consumption) | set(generation) | {t for t, _ in recorded} | {round(end_time(config)*NANO)})
    trace = {0: energy}
    last = 0
    used = produced = 0
    for time in times:
        span = (time-last)/NANO
        used += span*consumption[last]
        produced += span*generation[last]
        energy = min(capacity, max(0, energy + span*(generation[last]-consumption[last])))
        trace[time] = energy
        consumption.setdefault(time, consumption[last])
        generation.setdefault(time, generation[last])
        last = time
    assert all(math.isclose(value, trace[t], abs_tol=2e-6) for t, value in recorded)
    return np.array(list(trace))/NANO, np.array(list(trace.values())), used, produced


def intervals(samples, horizon, predicate):
    """Return intervals (start, width) for a step state satisfying a predicate."""
    changes = [(0.0, 0), *((t/NANO, value) for t, value in samples), (horizon, 0)]
    return [(start, stop-start) for (start, value), (stop, _) in zip(changes, changes[1:])
            if stop > start and predicate(value)]


def transform(configs, data):
    metrics = {}
    for name, run in data.items():
        config = configs[name]
        shared = any(module.startswith("vehicle[") for module, _ in run)
        hosts = [f"vehicle[{i}]" for i in range(3)] if shared else ["second"]
        end = end_time(config)
        metrics[name] = {}
        for host in hosts:
            times, energy, used, produced = energy_trace(config, run, host)
            charging = intervals(signal(run, host + ".app[0]", "chargingPower"), end, lambda value: value > 0)
            states = signal(run, host + ".app[0]", "dockState")
            missions = intervals(states, end, lambda value: value in (10, 11))
            complete = events(run, host, "dockState", MISSION_COMPLETE)
            refused = events(run, host, "dockState", MISSION_REFUSED)
            m = dict(times=times, energy=energy, charged=produced, used=used,
                     charging=charging, missions=missions, complete=complete, refused=refused)
            metrics[name][host] = m
            print(name, host, "charged J", round(produced, 6), "final J", round(energy[-1], 6),
                  "mission complete s", complete, "charge s", sum(width for _, width in charging))
    return metrics


def plot_battery(axis, metrics):
    for name, color, label in (
        ("AdaptiveFixed", BLUE, "Fixed"),
        ("AdaptiveCharge", GREEN, "Adaptive"),
        ("AdaptivePartial", ORANGE, "2 s cap"),
    ):
        m = metrics[name]["second"]
        axis.plot(m["times"], m["energy"], color=color, lw=2, label=label)
        for time in m["complete"] + m["refused"]:
            value = np.interp(time, m["times"], m["energy"])
            axis.scatter(time, value, marker="o" if m["complete"] else "x", color=color, s=42, zorder=4)
    axis.set(title="A   Survey battery with 30 J initial energy", xlabel="Time (s)",
             ylabel="Stored energy (J)", xlim=(0, 40))
    axis.legend(frameon=False, loc="upper right")
    axis.axhline(8, color=GRAY, ls=":", lw=1.2)
    axis.text(0.7, 9, "8 J mission reserve", color=GRAY, fontsize=9)


def plot_mission_timeline(axis, configs, metrics):
    for i, name in enumerate(SINGLE):
        m = metrics[name]["second"]
        horizon = end_time(configs[name])
        axis.hlines(i, 0, horizon, color="#e5e5e5", linewidth=1.5, zorder=1)
        for start, width in m["charging"]:
            axis.broken_barh([(start, width)], (i-0.18, 0.36), facecolors=ORANGE, zorder=2)
            axis.text(start+width/2, i-0.25, f"{width:.2f} s", fontsize=8, ha="center", va="bottom")
        for start, width in m["missions"]:
            axis.broken_barh([(start, width)], (i-0.18, 0.36), facecolors=GREEN, zorder=2)
        for time in m["complete"]:
            axis.scatter(time, i, color=GREEN, marker="o", s=38, zorder=4)
        for time in m["refused"]:
            axis.scatter(time, i, color=ORANGE, marker="x", s=48, zorder=4)
    axis.set(title="B   Charging and survey intervals", xlabel="Time (s)",
             yticks=range(len(SINGLE)), yticklabels=SINGLE.values(), xlim=(0, 65))
    axis.invert_yaxis()
    axis.set_ylim(len(SINGLE)-0.5, -0.65)
    axis.legend(handles=[Patch(color=ORANGE, label="Charge"), Patch(color=GREEN, label="Survey"),
                         Line2D([], [], color=GREEN, marker="o", ls="", label="Complete"),
                         Line2D([], [], color=ORANGE, marker="x", ls="", label="Refused")],
                frameon=False, fontsize=8, ncol=2, loc="lower right")


def plot_fleet(axis, metrics):
    x = np.arange(len(PRIORITY))
    complete = [sum(bool(m["complete"]) for m in metrics[name].values()) for name in PRIORITY]
    alive = [sum(m["energy"][-1] > 1e-6 for m in metrics[name].values()) for name in PRIORITY]
    for i, (values, color, label) in enumerate(((complete, BLUE, "Survey completed"), (alive, GREEN, "Energy > 0 J"))):
        bars = axis.bar(x+(i-0.5)*0.34, values, width=0.34, label=label, color=color)
        axis.bar_label(bars, padding=2, fontsize=9)
    axis.set(title="C   Fleet outcomes at 80 s", ylabel="Vehicles", ylim=(0, 3.8),
             yticks=[0, 1, 2, 3], xticks=x, xticklabels=PRIORITY.values())
    axis.legend(frameon=False, fontsize=9, loc="upper left", ncol=2)


def plot_recovery(axis, data):
    labels = ["Grant lost", "Confirmation lost", "Release lost"]
    for i, kind in enumerate(("Grant", "Confirmation", "Release")):
        for j, (suffix, color, label) in enumerate((("Off", GRAY, "Retries off"), ("On", BLUE, "Reliable"))):
            run = data[f"Reliable{kind}{suffix}"]
            freed, = events(run, "first", "dockState", 0)
            complete = bool(events(run, "second", "dockState", 7))
            y = i+(j-0.5)*0.30
            axis.barh(y, freed, height=0.27, color=color, label=label if i == 0 else None)
            axis.text(freed+0.3, y, f"{freed:.2f} s" + ("" if complete else " · incomplete"),
                      va="center", fontsize=8)
    axis.axvline(20.5, ls=":", color=GRAY, lw=1.2)
    axis.set(title="D   Berth reservation freed after packet loss", xlabel="Simulation time (s)",
             yticks=range(3), yticklabels=labels, xlim=(0, 27))
    axis.invert_yaxis()
    axis.legend(frameon=False, fontsize=9, loc="lower right")


def plot_ack(axis, data):
    run = data["ReliableTerminalAckLoss"]
    release_sent = events(run, "second", "dockMessageSent", RELEASE)
    release_received = events(run, "first", "dockMessageReceived", RELEASE)
    ack_sent = events(run, "first", "dockMessageSent", RELEASE_ACK)
    ack_received = events(run, "second", "dockMessageReceived", RELEASE_ACK)
    groups = (release_sent, release_received, ack_sent, ack_received)
    for i, times in enumerate(groups):
        axis.scatter(times, [i]*len(times), color=BLUE if i < 2 else GREEN, s=36, zorder=4)
        for time in times:
            axis.text(time, i-0.23, f"{time:.3f}", va="bottom", ha="center", fontsize=8)
    axis.plot([release_sent[0], release_received[0]], [0, 1], color=BLUE, lw=1.2)
    axis.plot([release_sent[1], release_received[1]], [0, 1], color=BLUE, lw=1.2)
    axis.plot([ack_sent[1], ack_received[0]], [2, 3], color=GREEN, lw=1.2)
    axis.scatter(ack_sent[0], 2, marker="x", color=ORANGE, s=70, zorder=5)
    axis.text(ack_sent[0]-0.06, 2.45, "ACK lost", ha="center", va="top", fontsize=8)
    axis.axvline(release_received[0], color=GRAY, ls=":", lw=1)
    axis.text(release_received[0]+0.02, 3.46, "Berth freed", fontsize=8)
    axis.set(title="E   Terminal ACK loss and response replay", xlabel="Simulation time (s)",
             yticks=range(4), yticklabels=("Release TX (AUV)", "Release RX (dock)", "ACK TX (dock)", "ACK RX (AUV)"),
             xlim=(release_sent[0]-0.18, ack_received[0]+0.18), ylim=(3.85, -0.55))


def plot_shared_exchange(axis, configs, data):
    for i, name in enumerate(EXCHANGES):
        run = data[name]
        horizon = end_time(configs[name])
        active = intervals(signal(run, "dock.app[0]", "dockState"), horizon, lambda value: value > 0)
        queue = intervals(signal(run, "dock.app[0]", "queueLength"), horizon, lambda value: value > 0)
        axis.broken_barh(active, (i-0.10, 0.22), color=BLUE)
        axis.broken_barh(queue, (i+0.16, 0.11), color=ORANGE)
        freed = events(run, "dock", "dockState", 0)[-1]
        axis.text(freed+0.6, i, f"{freed:.2f} s", va="center", fontsize=9)
        for time in events(run, "vehicle[1]", "dockMessageReceived", CANCEL_ACK):
            axis.scatter(time, i-0.24, marker="^", color=GREEN, s=48, zorder=4)
        for time in events(run, "vehicle[2]", "dockMessageReceived", RELEASE_ACK):
            axis.scatter(time, i-0.43, marker="v", color=GREEN, s=48, zorder=4)
        retry_count = sum(len(signal(run, f"vehicle[{rank}].app[0]", "dockRetry")) for rank in (1, 2))
        print(name, "last berth release s", freed, "v1+v2 retries", retry_count)
    axis.set(title="F   Priority berth: terminal exchange timing", xlabel="Simulation time (s)",
             yticks=range(3), yticklabels=EXCHANGES.values(), xlim=(0, 70), ylim=(2.65, -0.55))
    axis.legend(handles=[Patch(color=BLUE, label="Berth reserved"), Patch(color=ORANGE, label="Queue nonempty"),
                         Line2D([], [], marker="^", color=GREEN, ls="", label="AUV 1 cancel ACK"),
                         Line2D([], [], marker="v", color=GREEN, ls="", label="AUV 2 release ACK")],
                frameon=False, fontsize=8, ncol=2, loc="upper right")


def render(configs, data, metrics, output):
    fig, axes = plt.subplots(3, 2, figsize=(14.5, 11.5), layout="constrained")
    plot_battery(axes[0, 0], metrics)
    plot_mission_timeline(axes[0, 1], configs, metrics)
    plot_fleet(axes[1, 0], metrics)
    plot_recovery(axes[1, 1], data)
    plot_ack(axes[2, 0], data)
    plot_shared_exchange(axes[2, 1], configs, data)
    for axis in axes.flat:
        axis.spines[["top", "right"]].set_visible(False)
        axis.grid(axis="x", alpha=0.15)
        axis.set_axisbelow(True)
    fig.savefig(output, dpi=170)
    plt.close(fig)


def main(roots, output):
    checked, _ = check(*roots, complete=True)
    configs, data = extract(roots, checked)
    metrics = transform(configs, data)
    render(configs, data, metrics, output)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("roots", nargs="+", type=Path)
    parser.add_argument("--output", type=Path,
                        default=Path(__file__).with_name("doc") / "adaptive-reliable-dock.png")
    args = parser.parse_args()
    main(args.roots, args.output)
