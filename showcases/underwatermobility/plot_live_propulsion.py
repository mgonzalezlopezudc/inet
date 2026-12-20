#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later

"""Check and plot the two recorded live survey configurations."""

import argparse
import csv
from pathlib import Path

import matplotlib
import numpy as np

matplotlib.use("Agg")
import matplotlib.pyplot as plt


VECTORS = {
    ("survey", "missionPhase:vector"): "phase",
    ("propulsion", "powerConsumption:vector"): "power",
    ("energyStorage", "residualEnergyCapacity:vector"): "storage",
}
SCENARIOS = {
    "Timeout": ("Dwell timeout", [0, 10, 13, 18], 63, "#2856a1", "-"),
    "EarlyCompletion": ("Early completion", [0, 10, 12, 17], 62, "#ad501d", "--"),
}
END_TIME = 26


def load_vectors(path):
    with open(path, newline="", encoding="utf-8") as result_file:
        rows = list(csv.DictReader(result_file))
    configurations = {
        row["run"]: row["attrvalue"]
        for row in rows
        if row["type"] == "runattr" and row["attrname"] == "configname"
    }
    vectors = {name: {} for name in SCENARIOS}
    for row in rows:
        if row["type"] != "vector":
            continue
        config = configurations.get(row["run"])
        key = VECTORS.get((row["module"].rsplit(".", 1)[-1], row["name"]))
        if config not in vectors or key is None:
            continue
        if key in vectors[config]:
            raise ValueError(f"{config}: more than one {key} vector")
        times = np.array([float(value) for value in row["vectime"].split()])
        values = np.array([float(value) for value in row["vecvalue"].split()])
        if len(times) == 0 or len(times) != len(values) or not np.all(np.diff(times) > 0):
            raise ValueError(f"{config}: invalid {key} vector")
        vectors[config][key] = (times, values)
    return vectors


def plot_results(vectors, output):
    plt.style.use(Path(__file__).resolve().parents[1] / "maritime/figures.mplstyle")
    figure, (phase_axis, power_axis, energy_axis) = plt.subplots(
        3, 1, figsize=(9, 6.5), sharex=True, layout="constrained"
    )
    figure.suptitle("Live underwater survey propulsion", fontsize=17, weight="bold")
    for config, (label, transition_times, total, color, style) in SCENARIOS.items():
        phase_times, phases = vectors[config]["phase"]
        power_times, powers = vectors[config]["power"]
        storage_times, capacity = vectors[config]["storage"]
        if phase_times.tolist() != transition_times or phases.tolist() != [0, 1, 2, 3]:
            raise ValueError(f"{config}: unexpected phase transitions")
        if power_times.tolist() != transition_times or powers.tolist() != [4, 1, 4, 0]:
            raise ValueError(f"{config}: unexpected propulsion demand")
        times = np.append(power_times, END_TIME)
        consumption = np.r_[0, np.cumsum(np.diff(times) * powers)]
        if (consumption[-1] != total or capacity[0] != 500 or capacity[-1] != 500 - total
                or not np.allclose(np.interp(storage_times, times, consumption), 500 - capacity,
                                   rtol=0, atol=1e-8)):
            raise ValueError(f"{config}: storage and integrated power disagree")

        line = {"color": color, "linestyle": style, "linewidth": 2.4}
        phase_axis.step(times, np.append(phases, phases[-1]), where="post", label=label, **line)
        power_axis.step(times, np.append(powers, powers[-1]), where="post", **line)
        energy_axis.plot(times, consumption, label=f"{label} · {total} J", **line)
        print(f"{config}: parked at {transition_times[-1]} s, used {total} J")

    phase_axis.set_yticks(range(4), ["Approach", "Sampling", "Departure", "Parked"])
    phase_axis.set_ylim(-0.25, 3.4)
    phase_axis.set_ylabel("Mission phase")
    phase_axis.legend(loc="upper left", frameon=False, ncols=2)
    power_axis.set_ylabel("Power (W)")
    power_axis.set_yticks([0, 1, 4])
    power_axis.set_ylim(-0.25, 4.65)
    energy_axis.set_ylabel("Energy used (J)")
    energy_axis.set_xlabel("Simulation time (s)")
    energy_axis.set_xlim(0, END_TIME)
    energy_axis.set_xticks([0, 5, 10, 15, 20, 25])
    energy_axis.set_ylim(0, 69)
    energy_axis.legend(loc="lower right", frameon=False)
    for axis in figure.axes:
        axis.grid(axis="both", color="#e2e8ee", linewidth=0.8)
        axis.set_axisbelow(True)
    figure.savefig(output, dpi=180)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("input", help="CSV-R export of the two showcase runs")
    parser.add_argument("output", help="Path to the output figure")
    args = parser.parse_args()
    plot_results(load_vectors(args.input), args.output)
