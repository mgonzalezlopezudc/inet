# SPDX-License-Identifier: LGPL-3.0-or-later
"""Plot verified formation trajectories and docking battery histories."""
from pathlib import Path
import sys

import matplotlib.pyplot as plt
import numpy as np

from check_formation_docking import OFFSETS, check
from check_observations import vector


def points(data, module, label):
    a = vector(data, module, label + "X")
    b = vector(data, module, label + "Y")
    return np.array([t / 1e9 for t, _ in a]), np.array([(x, y) for (_, x), (_, y) in zip(a, b)])


def main(root):
    data = check(root)
    colors = ("#20648a", "#b96b33", "#43856c")
    fig, axes = plt.subplots(2, 3, figsize=(13, 7.3), layout="constrained")
    for k, (name, title) in enumerate((
        ("FormationTriangle", "A  Triangle"), ("FormationLine", "B  Line astern"),
        ("FormationSurvey", "C  Survey line"),
    )):
        axis = axes[0, k]
        _, leader = points(data[name], "probe[0]", "first")
        for i, (label, position) in enumerate([("Leader", leader),
                ("Follower 1", points(data[name], "probe[0]", "second")[1]),
                ("Follower 2", points(data[name], "probe[1]", "second")[1])]):
            axis.plot(*position.T, color=colors[i], label=label, lw=2)
            axis.scatter(*position[0], color=colors[i], marker="o", s=25)
            axis.scatter(*position[-1], color=colors[i], marker="s", s=40)
        for offset in OFFSETS.get(name, [(-4, -3), (-4, 3)]):
            slot = leader[-1] + offset
            axis.scatter(*slot, color="#555555", marker="+", s=80)
            axis.plot(*np.array([leader[-1], slot]).T, color="#aaaaaa", ls=":", lw=1.5)
        axis.set(title=title, xlabel="X (m)", ylabel="Y (m)", xlim=(-9, 21), ylim=(-8, 8), aspect="equal")
        if k == 0:
            axis.legend(frameon=False, loc="lower center", ncol=3, fontsize=8)
    error, route, energy = axes[1]
    for name, label, style, color in (
        ("FormationTriangle", "Prediction", "-", colors[0]),
        ("FormationHoldLast", "Last report", "--", colors[1]),
        ("FormationBlackout", "Prediction with loss", ":", "#777777"),
    ):
        times, leader = points(data[name], "probe[0]", "first")
        squared = []
        for i, offset in enumerate([(-4, -3), (-4, 3)]):
            _, follower = points(data[name], f"probe[{i}]", "second")
            squared.append(np.sum((follower - leader - offset) ** 2, axis=1))
        error.plot(times, np.sqrt(np.mean(squared, axis=0)), label=label, ls=style, color=color, lw=2)
    error.axvspan(7, 13, color="#999999", alpha=0.15)
    error.set(title="D  Triangle slot error", xlabel="Time (s)", ylabel="RMS position error (m)")
    error.legend(frameon=False, fontsize=8)
    _, vehicle = points(data["Docking"], "probe", "second")
    route.plot(*vehicle.T, color=colors[0], lw=2)
    route.scatter(0, 4, color=colors[0], s=50)
    route.scatter(7, 0, color=colors[2], s=60, marker="s")
    route.scatter(10, 0, color=colors[1], s=100, marker="D")
    for point, label, offset in (((0, 4), "Start", (5, 5)), ((7, 0), "Approach / departure", (-20, 12)),
                                  ((10, 0), "Berth", (-5, -17))):
        route.annotate(label, point, xytext=offset, textcoords="offset points", fontsize=8)
    route.set(title="E  Docking route", xlabel="X (m)", ylabel="Y (m)", xlim=(-1, 11), ylim=(-1.5, 5), aspect="equal")
    for name, label, color, end in (
        ("Docking", "Nominal", colors[0], 25),
        ("DockingCapacity", "Capacity 30 J", colors[2], 25),
        ("DockingLostGrant", "Lost grant, retry", colors[1], 40),
        ("DockingLostConfirmation", "Lost confirmation", "#777777", 25),
        ("DockingCrashCharging", "Crash during charge", "#9d5a91", 25),
    ):
        samples = vector(data[name], "second.energyStorage", "residualEnergyCapacity")
        samples = samples + [(end * 1e9, samples[-1][1])]
        energy.plot([t / 1e9 for t, _ in samples], [v for _, v in samples], label=label, lw=2, color=color)
    energy.set(title="F  Stored energy", xlabel="Time (s)", ylabel="Energy (J)", ylim=(23, 42))
    energy.legend(frameon=False, fontsize=8, loc="upper center", bbox_to_anchor=(0.5, -0.15), ncol=2)
    for axis in axes.flat:
        axis.spines[["top", "right"]].set_visible(False)
    fig.savefig(Path(__file__).with_name("doc") / "formation-docking.png", dpi=170)


if __name__ == "__main__":
    main(Path(sys.argv[1]))
