# SPDX-License-Identifier: LGPL-3.0-or-later
"""Show the individual geometries used by the three stationary route controls."""
from pathlib import Path

import matplotlib.pyplot as plt


def plot():
    figure, ax = plt.subplots(figsize=(7, 5), layout="constrained")
    ax.axhspan(0, 250, color="#eaf6fa")
    ax.axhline(0, color="#398bb2", linewidth=2)
    ax.axhline(250, color="#916637", linewidth=3)
    ax.plot([0, 300], [50, 100], "--", color="#435967", linewidth=2)
    ax.plot([0, 100, 300], [50, 0, 100], color="#007a75", linewidth=2.5)
    ax.plot([0, 300 * 200 / 350, 300], [50, 250, 100], color="#a44a15", linewidth=2.5)
    ax.scatter([0, 300], [50, 100], color="#132c41", zorder=4)
    for x, y, text, color in [(200, 21, "Surface · 335.41 m", "#006a66"),
                              (138, 91, "Direct · 304.14 m", "#435967"),
                              (170, 172, "Bottom · 460.98 m", "#993711"),
                              (17, 33, "Tx", "#132c41"), (283, 83, "Rx", "#132c41")]:
        ax.text(x, y, text, color=color, ha="center", va="center", weight="bold")
    ax.set(aspect="equal", xlim=(-12, 312), ylim=(255, -5), xlabel="Horizontal range (m)", ylabel="Depth (m)")
    ax.set_title("Three routes tested separately", loc="left", weight="bold", color="#132c41")
    ax.spines[["top", "right"]].set_visible(False)
    figure.savefig(Path(__file__).parent / "doc" / "reflection.png", dpi=150)


if __name__ == "__main__":
    plot()
