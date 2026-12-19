# SPDX-License-Identifier: LGPL-3.0-or-later
"""Plot the two exact equal-depth rays from rays.ini."""
from pathlib import Path

import matplotlib.pyplot as plt
import numpy as np

from check_rays import CASES


def plot():
    figure, axes = plt.subplots(figsize=(8, 3.2), layout="constrained")
    axes.set_facecolor("#f2f8fb")
    axes.axhline(200, color="#516677", dashes=(4, 3))
    axes.text(500, 199.2, "Straight path", ha="center", color="#435967")
    for name, color in [("UpwardRay", "#006e75"), ("DownwardRay", "#994611")]:
        span, depth, _, gradient = CASES[name]
        x = np.linspace(0, span, 501)
        speed = 1500 + gradient * depth
        local = np.sqrt(speed**2 + gradient**2 * x * (span - x))
        depths = depth + (local - speed) / gradient
        axes.plot(x, depths, color=color, linewidth=2.5)
        middle = depths[len(x) // 2]
        axes.text(span / 2, middle + np.sign(gradient) * 1.7,
                  f"Gradient {gradient:+.1f} (m/s)/m    ·    {middle:.2f} m",
                  color=color, ha="center", va="center", weight="bold")
    axes.scatter([0, 1000], [200, 200], color="#17374b", zorder=3)
    axes.set(xlabel="Horizontal range (m)", ylabel="Depth (m)", ylim=(212, 188), xlim=(-20, 1020))
    axes.spines[["top", "right"]].set_visible(False)
    axes.set_title("Direct rays between stations at 200 m depth", loc="left", weight="bold", color="#17374b")
    figure.savefig(Path(__file__).parent / "doc" / "rays.png", dpi=150)


if __name__ == "__main__":
    plot()
