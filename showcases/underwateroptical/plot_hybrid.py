# SPDX-License-Identifier: LGPL-3.0-or-later
"""Plot probe-to-delivery times, including negotiation and fallback."""
from pathlib import Path
import sys

import matplotlib.pyplot as plt

from check_hybrid import check


def plot(root):
    results = check(root)
    fig, (left, right) = plt.subplots(1, 2, figsize=(10, 4), layout="constrained",
                                     gridspec_kw={"width_ratios": [1, 1.6]})
    left.set_title("A   Survey geometry", loc="left", weight="bold")
    left.plot([0, 0], [0, 10], color="#007a75", lw=3, marker="o")
    left.plot([0, 10, 0], [10, 0, 0], color="#354961", ls="--")
    left.scatter([10], [0], color="#354961", s=65)
    left.text(0.5, 10, "4 s", va="center")
    left.text(0.5, 0.6, "1 and 7 s")
    left.text(10, -1.2, "Logger", ha="center")
    left.text(1.6, 5.2, "45°")
    left.set(xlim=(-1, 12), ylim=(-2, 11), xlabel="East (m)", ylabel="North (m)", aspect="equal")
    right.set_title("B   Time from probe to delivery", loc="left", weight="bold")
    for pos, name, label, color in [(0, "ProbeSurvey", "Fixed axes", "#b94c36"),
                                    (1, "TrackSurvey", "25° steering", "#007a75")]:
        values = results[name]
        right.plot([1, 4, 7], values, marker="o" if pos else "s", label=label, color=color, lw=2,
                   markersize=6 if pos else 10)
    right.text(4, 190, "177.62 ms", ha="center", color="#98341e")
    right.text(4, 14, "1.77 ms", ha="center", color="#007a75")
    right.set(xlabel="Probe departure (s)", ylabel="Elapsed time (ms)", xticks=[1, 4, 7], ylim=(-6, 212))
    right.legend(frameon=False, loc="upper right", fontsize=9)
    for ax in (left, right):
        ax.spines[["right", "top"]].set_visible(False)
    fig.savefig(Path(__file__).parent / "doc" / "hybrid.png", dpi=150)


if __name__ == "__main__":
    plot(Path(sys.argv[1]))
