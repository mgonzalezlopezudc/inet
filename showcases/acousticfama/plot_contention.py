# SPDX-License-Identifier: LGPL-3.0-or-later
"""Compare matched MAC workloads at each offered interval."""
import csv
from pathlib import Path
import statistics
import sys

import matplotlib.pyplot as plt
import numpy as np


def plot(path):
    with path.open() as stream:
        rows = list(csv.DictReader(stream))
    names = ["Aloha", "Csma", "Tdma", "Fama", "Tone"]
    colors = ["#1d617a", "#b96b33"]
    fig, axes = plt.subplots(1, 3, figsize=(12, 4), layout="constrained")
    for ax, metric, ylabel, title in zip(
        axes, ["pdr", "mean_delay_s", "radio_energy_j"],
        ["Delivery ratio (%)", "Mean delay (s)", "Radio energy (J)"],
        ["A   Delivery", "B   Delay of delivered observations", "C   Energy over 240 s"]
    ):
        for i, interval in enumerate(["2s", "8s"]):
            means = []
            for name in names:
                values = [float(r[metric]) for r in rows if r["profile"] == name + "ShortRange"
                          and r["interval"] == interval and r[metric] != "nan"]
                means.append(statistics.mean(values) * (100 if metric == "pdr" else 1))
            ax.bar(np.arange(len(names)) + (i - 0.5) * 0.36, means, width=0.36,
                   color=colors[i], label=f"Every {interval[:-1]} s")
        ax.set_xticks(range(len(names)), [n.upper() for n in names], rotation=30)
        ax.set_ylabel(ylabel)
        ax.set_title(title, loc="left", fontsize=10, weight="bold")
        ax.spines[["top", "right"]].set_visible(False)
    axes[0].set_ylim(0, 110)
    axes[1].set_yscale("log")
    axes[1].set_ylim(0.5, 120)
    handles, labels = axes[0].get_legend_handles_labels()
    fig.legend(handles, labels, frameon=False, loc="outside lower center", ncol=2)
    fig.savefig(Path(__file__).parent / "doc" / "contention.png", dpi=150)


if __name__ == "__main__":
    plot(Path(sys.argv[1]))
