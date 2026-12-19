# SPDX-License-Identifier: LGPL-3.0-or-later
"""Plot the three survey positions and the measured offer-to-delivery delay."""
from pathlib import Path
import sys

import matplotlib.pyplot as plt

from check_threebearer import check


def plot(root):
    results = check(root)
    colors = ["#087c79", "#b96b33", "#305278"]
    fig, (left, right) = plt.subplots(1, 2, figsize=(10, 4), layout="constrained")
    left.plot([0, 8, 0], [0, 0, 10], color="#acb7bd", lw=1.5, ls="--")
    for (x, y), color, label in zip([(0, 0), (8, 0), (0, 10)], colors,
                                    ["Optical · 1 s", "Induction · 4 s", "Acoustic · 7 s"]):
        left.plot([x, 10], [y, 0], color=color, alpha=0.5, lw=2)
        left.scatter(x, y, color=color, s=90, zorder=3)
        left.annotate(label, (x, y), xytext=(5, 10), textcoords="offset points", color=color, fontsize=9)
    left.scatter(10, 0, color="#263947", marker="s", s=70, zorder=3)
    left.text(10, -1.2, "Logger", ha="center")
    left.set(title="A   Bearer selected at each survey position", xlim=(-1, 12), ylim=(-2, 12),
             xlabel="East (m)", ylabel="North (m)", aspect="equal")
    offers = [1, 4, 7]
    right.plot(offers, results["HybridAcoustic"], color="#9b9b9b", marker="s", lw=1.5, ls="--",
               label="Both preferred probes fail")
    right.plot(offers, results["HybridThree"], color="#263947", lw=1.5, label="Three-bearer policy")
    for t, delay, color, label in zip(offers, results["HybridThree"], colors, ["Optical", "Induction", "Acoustic"]):
        right.scatter(t, delay, color=color, s=70, zorder=3)
        offset = (10, 7) if t != 7 else (-10, -24)
        right.annotate(f"{label}\n{delay:.2f} ms", (t, delay), xytext=offset,
                       textcoords="offset points", ha="right" if t == 7 else "left", color=color, fontsize=9)
    right.set(title="B   Elapsed time including probes", ylabel="Delay (ms)", xlabel="Offer time (s)",
              xticks=offers, xlim=(0.6, 7.4), ylim=(1, 350), yscale="log")
    right.legend(frameon=False, loc="lower right", fontsize=9)
    for ax in (left, right):
        ax.spines[["top", "right"]].set_visible(False)
    fig.savefig(Path(__file__).parent / "doc" / "threebearer.png", dpi=150)


if __name__ == "__main__":
    plot(Path(sys.argv[1]))
