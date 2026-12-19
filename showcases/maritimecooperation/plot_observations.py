# SPDX-License-Identifier: LGPL-3.0-or-later
"""Reproduce the geometry and tracking comparison from verified vectors."""
from pathlib import Path
import sys

import matplotlib.pyplot as plt

from check_observations import check, estimates, vector


def main(root):
    data = check(root)
    fig = plt.figure(figsize=(13.5, 4.1), layout="constrained")
    fig.get_layout_engine().set(wspace=0.15)
    geometry = fig.add_subplot(131, projection="3d")
    anchors = [(0, 0, -10), (30, 0, -10), (0, 30, -10), (0, 0, -40)]
    _, fix = estimates(data["Localization"], "vehicle.app[0]")[0]
    for i, anchor in enumerate(anchors):
        geometry.scatter(*anchor, color="#20648a", s=45)
        geometry.text(*anchor, f"  A{i}", fontsize=9)
        geometry.plot(*zip(anchor, fix), color="#7d9bac", ls=":", lw=1.5)
    geometry.scatter(*fix, color="#b96b33", s=70, marker="D", label="Position fix")
    geometry.set(xlabel="X (m)", ylabel="Y (m)",
                 title="A  Surveyed anchors")
    geometry.legend(loc="upper left", frameon=False, fontsize=8)
    tracking = fig.add_subplot(132)
    for name, label, color, style in (
        ("Tracking", "Prediction", "#20648a", "-"),
        ("TrackingHoldLast", "Last report", "#b96b33", "--"),
        ("TrackingLoss", "Prediction with loss", "#777777", ":"),
    ):
        times, distances = zip(*vector(data[name], "probe", "separation"))
        tracking.plot([t / 1e9 for t in times], distances, color=color, ls=style, lw=2, label=label)
    tracking.axvspan(7, 13, color="#999999", alpha=0.15)
    tracking.set(title="B  Following separation", xlabel="Time (s)", ylabel="Distance (m)", xlim=(0, 20))
    tracking.legend(frameon=False, fontsize=8)
    validity = fig.add_subplot(133)
    for name, module, label, offset, end in (
        ("LocalizationExpiry", "vehicle.app[0]", "Localization", 0, 9),
        ("TrackingLoss", "second.app[0]", "Tracking", 2, 20),
    ):
        samples = [(0, 0), *vector(data[name], module, "estimateValid")]
        samples.append((end * 1e9, samples[-1][1]))
        validity.step([t / 1e9 for t, _ in samples], [offset + v for _, v in samples],
                      where="post", label=label, lw=2)
    validity.set(title="C  Estimate lifetime", xlabel="Time (s)", xlim=(0, 20),
                 yticks=[0, 1, 2, 3], yticklabels=["Invalid", "Valid", "Invalid", "Valid"])
    validity.legend(frameon=False, fontsize=8, loc="center right")
    for axis in (tracking, validity):
        axis.spines[["top", "right"]].set_visible(False)
    fig.savefig(Path(__file__).with_name("doc") / "observations.png", dpi=170)


if __name__ == "__main__":
    main(Path(sys.argv[1]))
