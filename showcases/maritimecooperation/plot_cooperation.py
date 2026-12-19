# SPDX-License-Identifier: LGPL-3.0-or-later
"""Plot verified packet coordination and sampled vehicle trajectories."""
import math
from pathlib import Path
import sys

import matplotlib.pyplot as plt

from check_cooperation import check


def points(data, name, host):
    a = data[name]["probe", f"{host}X:vector"]
    b = data[name]["probe", f"{host}Y:vector"]
    return [t / 1e9 for t, _ in a], [x for _, x in a], [y for _, y in b]


def task_plot(data, output):
    fig, (left, right) = plt.subplots(1, 2, figsize=(10, 4), layout="constrained")
    colors = ("#20648a", "#b96b33")
    for i, host in enumerate(("first", "second")):
        _, x, y = points(data, "TaskMatched", host)
        left.plot(x, y, color=colors[i], lw=2.2, label=f"AUV {i+1}")
        left.scatter(x[0], y[0], color=colors[i], s=85)
        left.scatter(x[-1], y[-1], color=colors[i], s=130, marker="X")
        left.annotate(f"AUV {i+1}", (x[0], y[0]), xytext=(-3, 10), textcoords="offset points", color=colors[i])
        left.annotate(f"Task {i}", (x[-1], y[-1]), xytext=(-3, 10), textcoords="offset points", color=colors[i])
    left.plot([0, 10], [2, 0], color="#999", ls=":", lw=1.5)
    left.text(3, 1.6, "Both prefer task 0", color="#555", fontsize=9)
    left.set(title="A   Agreed assignment", xlabel="East (m)", ylabel="North (m)", xlim=(-1, 12), ylim=(-1, 12), aspect="equal")
    for name, label, color, style in (
        ("TaskMatched", "AUV 2, no crash", colors[1], ":"),
        ("TaskCrashMoving", "AUV 2, crash mid-leg", colors[1], "-"),
        ("TaskLoss", "AUV 2, first bid lost", "#666", "--"),
    ):
        times, x, y = points(data, name, "second")
        right.plot(times, [math.hypot(10-a, 10-b) for a, b in zip(x, y)], color=color, ls=style, lw=2, label=label)
    right.axvspan(4, 15.5, color="#e2aa87", alpha=0.2, label="AUV 2 down in crash case")
    right.axvline(17, color="#888", ls=":")
    right.annotate("Round 2 decision", (17, 12.8), xytext=(19, 13.4),
                   arrowprops={"arrowstyle": "->", "color": "#666"}, fontsize=9)
    right.set(title="B   Remaining distance to task 1", xlabel="Time (s)", ylabel="Distance (m)", xlim=(0, 28), ylim=(0, 14))
    handles, labels = right.get_legend_handles_labels()
    fig.legend(handles, labels, frameon=False, loc="outside lower center", fontsize=8, ncol=2)
    for ax in (left, right):
        ax.spines[["top", "right"]].set_visible(False)
    fig.savefig(output / "task-allocation.png", dpi=150)


def avoidance_plot(data, output):
    fig, (left, right) = plt.subplots(1, 2, figsize=(10, 4), layout="constrained")
    for i, host in enumerate(("first", "second")):
        _, x, y = points(data, "AvoidanceYield", host)
        color = ("#20648a", "#b96b33")[i]
        left.plot(x, y, color=color, lw=2.5, label=f"AUV {i+1}")
        left.scatter(x[0], y[0], color=color, s=80)
        left.scatter(x[-1], y[-1], color=color, s=80, marker="X")
    left.scatter(5, 0.799164285, color="#b96b33", marker="s", s=95, zorder=3)
    left.annotate("Hold at 1.699 s", (5, 0.799164285), xytext=(5, 12), textcoords="offset points", color="#995021")
    left.scatter(5, 5, facecolors="none", edgecolors="#a02a3b", marker="o", s=145)
    left.annotate("Crossing", (5, 5), xytext=(8, 8), textcoords="offset points")
    left.set(title="A   Crossing tracks and yield location", xlabel="East (m)", ylabel="North (m)",
             xlim=(-1, 11), ylim=(-1, 11), aspect="equal")
    left.legend(frameon=False, loc="upper left")
    for name, label, color, style in (
        ("AvoidanceDisabled", "No yield", "#ac3b3d", "--"),
        ("AvoidanceYield", "Yield", "#20648a", "-"),
        ("AvoidanceResumeAfterLoss", "Peer reports restored", "#b96b33", ":"),
    ):
        samples = data[name]["probe", "separation:vector"]
        right.plot([t / 1e9 for t, _ in samples], [v for _, v in samples], color=color, ls=style, lw=2, label=label)
    right.axhline(2, color="#777", ls="--", label="2 m clearance")
    right.axvspan(1.699164285, 7.699164285, color="#c6d6e5", alpha=0.3, label="Nominal hold")
    right.set(title="B   Measured separation", xlabel="Time (s)", ylabel="Separation (m)", xlim=(0, 18), ylim=(0, 10))
    handles, labels = right.get_legend_handles_labels()
    fig.legend(handles, labels, frameon=False, loc="outside lower center", fontsize=8, ncol=3)
    for ax in (left, right):
        ax.spines[["top", "right"]].set_visible(False)
    fig.savefig(output / "avoidance.png", dpi=150)


if __name__ == "__main__":
    data = check(Path(sys.argv[1]))
    output = Path(__file__).parent / "doc"
    output.mkdir(exist_ok=True)
    task_plot(data, output)
    avoidance_plot(data, output)
