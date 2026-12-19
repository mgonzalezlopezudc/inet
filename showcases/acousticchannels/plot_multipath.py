# SPDX-License-Identifier: LGPL-3.0-or-later
"""Illustrate the measured receive window and its calculated ray contributions."""
from pathlib import Path
import sys

import matplotlib.pyplot as plt

from check_multipath import DURATION, rays, verify


def plot(root):
    results = verify(root)
    paths = rays(1, 1)
    reference = results["EchoDirect"]["receiver", "minSnir:vector"][0][1]
    fig, (left, right) = plt.subplots(2, 1, figsize=(9, 5), layout="constrained", sharex=True)
    colors = ["#20677d", "#55a590", "#e4a344"]
    for i, ((delay, fraction), color, label) in enumerate(zip(paths, colors, ["Direct", "Surface", "Bottom"])):
        left.barh(i, DURATION / 1e6, left=delay / 1e6, height=0.56, color=color)
        left.text(delay / 1e6 + 10, i, f"{fraction:.2f} × direct power", va="center", color="white" if i == 0 else "#163341")
    left.set(yticks=[0, 1, 2], yticklabels=["Direct", "Surface", "Bottom"], ylim=(2.6, -0.6))
    left.set_title("A   Three delayed copies of one 300 ms transmission", loc="left", weight="bold")
    boundaries = sorted({t for delay, _ in paths for t in (delay, delay + DURATION)})
    x = [boundaries[0]] + boundaries + [boundaries[-1]]
    values = [0] + [sum(gain for delay, gain in paths if delay <= t < delay + DURATION) for t in boundaries] + [0]
    right.step([t / 1e6 for t in x], values, where="post", color="#20677d", lw=2, label="Calculated sum")
    actual = results["EchoBoth"]["measurement", "peakSnir:vector"][0][1] / reference
    right.hlines(actual, paths[-1][0] / 1e6, (paths[0][0] + DURATION) / 1e6,
                 color="#ad3925", ls=":", lw=2.5, label=f"Measured peak {actual:.3f}×")
    end = results["EchoBoth"]["sink", "packetLengths:vector"][0][0] / 1e6 - 1000
    right.axvline(end, color="#ad3925", ls="--", label="Measured indication")
    for ax in (left, right):
        ax.axvline(paths[0][0] / 1e6 + 350, color="#777", ls=":", lw=1.5)
        ax.spines[["top", "right"]].set_visible(False)
    right.text(557, 1.65, "Following frame\ncan arrive here", ha="left", fontsize=9, color="#555")
    right.set(xlabel="Time after first departure (ms)", ylabel="Power / direct power", xlim=(180, 660), ylim=(0, 2.8))
    right.set_title("B   Superposed power and the occupied receive window", loc="left", weight="bold")
    right.legend(frameon=False, loc="upper left", fontsize=9)
    fig.savefig(Path(__file__).parent / "doc" / "multipath.png", dpi=150)


if __name__ == "__main__":
    plot(Path(sys.argv[1]))
