# SPDX-License-Identifier: LGPL-3.0-or-later
"""Illustrate decisions and the measured radiated energy cost of return reports."""
from pathlib import Path
import sys

import matplotlib.pyplot as plt

from check_feedback import CASES, check


def plot(root):
    energy = check(root)
    fig, (left, right) = plt.subplots(1, 2, figsize=(11, 4.5), layout="constrained")
    colors = {"R": "#30648b", "F": "#087c79"}
    rows = [("ReturnAdaptive", "Forward noise"), ("ReturnClear", "Clear links"),
            ("ReturnPulse", "Clear + lost report"), ("ReturnLate", "Clear + slow returns"),
            ("ReturnExpired", "Clear + expired reports")]
    for y, (name, label) in enumerate(rows):
        modes, flags = CASES[name][:2]
        for i, (mode, decoded) in enumerate(zip(modes, flags)):
            left.scatter(1 + 2 * i, y, marker="s", s=360, color=colors[mode], zorder=3)
            left.text(1 + 2 * i, y, mode if decoded == "1" else "×", color="white",
                      ha="center", va="center", weight="bold")
    left.set(title="A   Forward mode at each offer", xlabel="Departure (s)", xticks=[1, 3, 5, 7, 9, 11],
             yticks=range(len(rows)), yticklabels=[label for _, label in rows], ylim=(len(rows) - 0.4, -0.6))
    left.text(0.02, -0.21, "R robust   ·   F fast   ·   × decode failed", transform=left.transAxes, fontsize=9)
    cases = [("Fixed robust", (180, 0)), ("Ideal feedback", (101.25, 0)),
             ("1 µW return", energy["ReturnAdaptive"]), ("25 nW return", energy["ReturnEfficient"])]
    for i, (label, (forward, reverse)) in enumerate(cases):
        right.barh(i, forward, color="#30648b", label="Forward" if i == 0 else None)
        right.barh(i, reverse, left=forward, color="#e2a04a", label="Return reports" if i == 0 else None)
        right.text(forward + reverse + 16, i, f"{forward + reverse:.2f}", va="center", fontsize=9)
    right.set(title="B   Total radiated energy for six offers", xlabel="Energy (nJ)", yticks=range(len(cases)),
              yticklabels=[label for label, _ in cases], ylim=(3.6, -0.6), xlim=(0, 1900))
    right.legend(frameon=False, loc="lower right", fontsize=9)
    for ax in (left, right):
        ax.spines[["top", "right"]].set_visible(False)
    fig.savefig(Path(__file__).parent / "doc" / "feedback.png", dpi=150)


if __name__ == "__main__":
    plot(Path(sys.argv[1]))
