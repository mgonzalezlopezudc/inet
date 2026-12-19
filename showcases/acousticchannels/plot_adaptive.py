# SPDX-License-Identifier: LGPL-3.0-or-later
"""Plot measured mode choices, packet outcomes and cumulative transmitted energy."""
import json
from pathlib import Path
import sys

import matplotlib.pyplot as plt
from matplotlib.lines import Line2D

from check_adaptive import main
from check_listening import read


def plot(root):
    main(root)
    cases = {r["config"]: root / r["directory"] for r in json.loads((root / "results.json").read_text())}
    figure, (timeline, energy) = plt.subplots(2, 1, figsize=(8, 5), layout="constrained", sharex=True)
    colors = {"Robust": "#35496a", "Adaptive": "#007466", "Fast": "#a04a1d"}
    for index, (policy, color) in enumerate(colors.items()):
        data = read(cases["Modem" + policy])
        modes = data["transmitter", "fastMode:vector"]
        outcomes = data["transmitter", "decoded:vector"]
        times = [t / 1e9 for t, _ in modes]
        totals = [0]
        for x, (_, fast), (_, ok) in zip(times, modes, outcomes):
            timeline.scatter(x, index, marker="s" if fast else "o", color=color, s=170)
            if not ok:
                timeline.scatter(x, index, marker="x", color="white", s=65, linewidth=2)
            totals.append(totals[-1] + (3.75 if fast else 30))
        energy.plot([0] + times, totals, color=color, marker=".", linewidth=2)
        energy.text(11.25, totals[-1], f"{totals[-1]:g}", va="center", color=color, weight="bold")
    timeline.set(yticks=[0, 1, 2], yticklabels=list(colors), ylim=(2.65, -0.75))
    timeline.set_title("A   Mode and outcome at each departure", loc="left", weight="bold")
    timeline.legend(handles=[Line2D([], [], color="#425268", ls="", marker=m, label=l)
                             for m, l in [("o", "Robust"), ("s", "Fast"), ("x", "Decode failure")]],
                    ncol=3, loc="upper left", bbox_to_anchor=(0, 0), frameon=False)
    timeline.text(6, -0.48, "10× noise", ha="center", color="#714309", weight="bold")
    energy.set_title("B   Cumulative radiated energy by departure", loc="left", weight="bold")
    energy.set(ylabel="Energy (nJ)", xlabel="Departure time (s)", ylim=(0, 200), xticks=times, xlim=(0, 12.8))
    for ax in (timeline, energy):
        ax.axvspan(4, 8, color="#fff1d2", zorder=-1)
        ax.spines[["top", "right"]].set_visible(False)
    figure.savefig(Path(__file__).parent / "doc" / "adaptive.png", dpi=150)


if __name__ == "__main__":
    plot(Path(sys.argv[1]))
