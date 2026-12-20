# SPDX-License-Identifier: LGPL-3.0-or-later
"""Plot verified energy trajectories and shared-station scheduling results."""
from pathlib import Path
import sys

import matplotlib.pyplot as plt
import numpy as np

from check_energy_shared_dock import check
from check_observations import vector


def main(*roots):
    data, results = check(*roots)
    colors = ("#20648a", "#b96b33", "#43856c", "#9d5a91", "#777777")
    fig, axes = plt.subplots(2, 2, figsize=(11, 7.5), layout="constrained")
    battery, path, queue, missions = axes.flat
    for i, (name, label) in enumerate((
        ("EnergyMission", "Charge first (30 J)"),
        ("EnergyMissionUnaware", "Unconditional (30 J)"),
        ("EnergyMissionSufficient", "Direct (70 J)"),
        ("EnergyMissionInsufficientCharge", "Short charge (30 J)"),
        ("EnergyMissionRefused", "Refuse (16 J)"),
    )):
        energy = vector(data[name], "second.energyStorage", "residualEnergyCapacity")
        trace = [*energy, (40e9, results[name][4])]
        battery.plot([t / 1e9 for t, _ in trace], [value for _, value in trace],
                     color=colors[i], lw=2, label=label)
    battery.axhline(8, ls=":", lw=1.3, color="#888888", label="Mission reserve")
    battery.set(title="A  Battery during survey decisions", xlabel="Time (s)", ylabel="Stored energy (J)", xlim=(0, 40))
    battery.legend(frameon=False, fontsize=8, loc="upper right")
    for name, label, color, style in (
        ("EnergyMission", "Charge first", colors[0], "-"),
        ("EnergyMissionUnaware", "Unconditional", colors[1], "--"),
        ("EnergyMissionSufficient", "Direct", colors[2], ":"),
    ):
        x = vector(data[name], "probe", "secondX")
        y = vector(data[name], "probe", "secondY")
        path.plot([t / 1e9 for t, _ in x],
                  [np.hypot(a, b - 4) for (_, a), (_, b) in zip(x, y)],
                  color=color, ls=style, lw=2, label=label)
    path.set(title="B  Distance from survey home", xlabel="Time (s)", ylabel="Distance (m)", xlim=(0, 40))
    path.legend(frameon=False, fontsize=8)
    for i, name in enumerate(("SharedDockFifo", "SharedDockPriority")):
        order = [0, 1, 2] if i == 0 else [0, 2, 1]
        waits = {vehicle: entry[1] for vehicle, entry in zip(order, results[name][2])}
        bars = queue.bar(np.arange(3) + (i - 0.5) * 0.34, [waits[j] for j in range(3)],
                         width=0.34, color=colors[i], label="FIFO" if i == 0 else "Priority")
        queue.bar_label(bars, fmt="%.1f", fontsize=8, padding=2)
    queue.set(title="C  Shared berth waiting time", ylabel="Queue wait (s)", xticks=range(3),
              xticklabels=["AUV 0", "AUV 1", "AUV 2"], ylim=(0, 32))
    queue.legend(frameon=False, fontsize=8, loc="upper left")
    cases = ("SharedDockEnergyMissions", "SharedDockEnergyPriority",
             "SharedDockEnergyLongChargeFifo", "SharedDockEnergyLongChargePriority")
    charged = [len(results[name][0]) for name in cases]
    completed = [len(results[name][1]) for name in cases]
    missions.bar(np.arange(4) - 0.17, charged, width=0.34, label="Charged", color="#a6b9c9")
    bars = missions.bar(np.arange(4) + 0.17, completed, width=0.34, label="Survey completed", color=colors[0])
    for i, bar in enumerate(bars):
        vehicles = ", ".join(str(v) for v in results[cases[i]][1])
        missions.text(bar.get_x() + bar.get_width() / 2, bar.get_height() + 0.05, vehicles,
                      ha="center", va="bottom", fontsize=8)
    missions.set(title="D  Integrated fleet outcomes", ylabel="Vehicles", ylim=(0, 3.2),
                 yticks=[0, 1, 2, 3], xticks=range(4),
                 xticklabels=["FIFO\n6 s", "Priority\n6 s", "FIFO\n8 s", "Priority\n8 s"])
    missions.legend(frameon=False, fontsize=8)
    for axis in axes.flat:
        axis.spines[["top", "right"]].set_visible(False)
    fig.savefig(Path(__file__).with_name("doc") / "energy-shared-dock.png", dpi=170)


if __name__ == "__main__":
    main(*(Path(arg) for arg in sys.argv[1:]))
