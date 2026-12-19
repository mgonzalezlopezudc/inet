# SPDX-License-Identifier: LGPL-3.0-or-later
"""Show measured pointing error and simulated actuator energy."""
import math
from pathlib import Path
import sys

import matplotlib.pyplot as plt

from check_dynamictracking import verify


def plot(root):
    data = verify(root)
    fig, axes = plt.subplots(2, 1, figsize=(9, 5), layout="constrained", sharex=True)
    for name, label, color in (("TrackDynamic", "45°/s", "#087c79"),
                               ("TrackSlow", "10°/s", "#bc6039"),
                               ("TrackStopped", "Fixed axes", "#304963")):
        for ax, metric in zip(axes, ("pointingError:vector", "steeringEnergy:vector")):
            samples = data[name]["surveyor", metric]
            scale = 180 / math.pi if metric.startswith("pointing") else 1
            ax.step([t / 1e9 for t, _ in samples], [v * scale for _, v in samples],
                    where="post", color=color, lw=2, label=label)
    axes[0].axhline(20, color="#777", ls="--", label="20° cone")
    for ax in axes:
        for t in (1, 4, 7):
            ax.axvline(t, color="#b4b8bf", ls=":", lw=1.1)
        ax.set_xlim(0, 8)
        ax.spines[["top", "right"]].set_visible(False)
    axes[0].set(title="A   Pointing error at each 100 ms sample", ylabel="Error (degrees)")
    axes[1].set(title="B   Cumulative steering energy at the surveyor", ylabel="Energy (J)", xlabel="Simulation time (s)")
    handles, labels = axes[0].get_legend_handles_labels()
    fig.legend(handles, labels, frameon=False, ncol=4, loc="outside lower center", fontsize=9)
    fig.savefig(Path(__file__).parent / "doc" / "dynamictracking.png", dpi=150)


if __name__ == "__main__":
    plot(Path(sys.argv[1]))
