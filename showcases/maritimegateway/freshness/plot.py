# SPDX-License-Identifier: LGPL-3.0-or-later
"""Plot the age of the newest salinity measurement at the shore receiver."""

import csv
from pathlib import Path
import sys

import matplotlib.pyplot as plt


def samples(path):
    sent = {}
    received = {}
    with path.open(newline="") as stream:
        for row in csv.DictReader(stream):
            if row["kind"] == "sent":
                sent[row["recordHex"]] = float(row["timeSeconds"])
            elif row["kind"] == "received":
                received.setdefault(row["recordHex"], float(row["timeSeconds"]))
    if sorted(sent.values()) != [1, 6, 11] or sent.keys() != received.keys():
        raise ValueError(f"{path}: expected three matching salinity observations")
    return sorted((t, sent[key]) for key, t in received.items())


def main(directory, output):
    plt.style.use(Path(__file__).resolve().parents[2] / "maritime/figures.mplstyle")
    plt.rcParams.update({"svg.hashsalt": "salinity", "font.size": 13,
                         "text.color": "#103550", "axes.labelcolor": "#103550",
                         "xtick.color": "#103550", "ytick.color": "#103550"})
    figure, axes = plt.subplots(2, 1, figsize=(9, 5.8), sharex=True, sharey=True,
                                layout="constrained")
    for ax, name, label, color in zip(axes, ["Udp", "VdeTer"], ["Wired UDP", "VDE-TER"],
                                       ["#00776f", "#2856a1"]):
        events = samples(directory / f"RecordedObservatory{name}.csv")
        ax.axvspan(0, events[0][0], color="#e7eef3")
        ax.text(events[0][0] / 2, 11, "No data", ha="center", color="#43596b")
        newest = None
        for arrival, generation in events:
            if newest is not None:
                ax.plot([previous, arrival, arrival],
                        [previous - newest, arrival - newest, arrival - max(newest, generation)],
                        color=color, lw=2.6)
            newest = generation if newest is None else max(newest, generation)
            previous = arrival
            ax.scatter(arrival, arrival - newest, s=68, color=color, edgecolors="white", zorder=3)
        ax.plot([previous, 36], [previous - newest, 36 - newest], color=color, lw=2.6)
        ax.set_title(label, loc="left", color=color, weight="bold")
        ax.set(xlim=(0, 36), ylim=(0, 27), ylabel="Age (s)", yticks=[0, 10, 20, 25])
        ax.set_axisbelow(True)
        ax.grid(axis="y", color="#dbe5ed")
        ax.spines[:].set_visible(False)
        ax.tick_params(length=0, pad=6)
    axes[-1].set_xticks(range(0, 37, 4))
    axes[-1].set_xlabel("Simulation time (s)")
    figure.savefig(output, metadata={"Date": None})


if __name__ == "__main__":
    main(Path(sys.argv[1]), Path(sys.argv[2]))
