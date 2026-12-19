# SPDX-License-Identifier: LGPL-3.0-or-later
"""Plot the measured first receiver power cycle for three path and schedule pairs."""
import json
from pathlib import Path
import sys

import matplotlib.pyplot as plt

from check_listening import read, verify


def plot(root):
    cases = {r["config"]: root / r["directory"] for r in json.loads((root / "results.json").read_text())}
    figure, axes = plt.subplots(3, 1, figsize=(8, 4.8), sharex=True, layout="constrained")
    labels = [("ListenVertical", "A   Direct path · original window"),
              ("ListenBottom", "B   Bottom reflection · original window"),
              ("ListenShifted", "C   Bottom reflection · shifted window")]
    for ax, (name, label) in zip(axes, labels):
        verify(cases[name], name)
        data = read(cases[name])
        points = dict(data["energyConsumer", "powerConsumption:vector"])
        points[1_650_000_000] = 0.001
        samples = sorted((t / 1e6 - 1000, p * 1000) for t, p in points.items() if 1e9 <= t <= 1.65e9)
        arrival = next(t / 1e6 - 1000 for t, state in data["receiver", "receptionState:vector"] if state == 3)
        ax.axvspan(arrival, arrival + 300, color="#dcecf2")
        ax.step([0] + [t for t, _ in samples], [1] + [p for _, p in samples], where="post", color="#006862", lw=2)
        success = bool(data["sink", "packetLengths:vector"])
        ax.text(645, 92, "Delivered" if success else "Cut short", ha="right", color="#006862" if success else "#a34014", weight="bold")
        ax.set(xlim=(0, 650), ylim=(-4, 115), yticks=[0, 40, 80, 100], ylabel="mW")
        ax.set_title(label, loc="left", fontsize=11, weight="bold", color="#17374b")
        ax.spines[["top", "right"]].set_visible(False)
    axes[-1].set_xlabel("Time after first transmission starts (ms)")
    figure.savefig(Path(__file__).parent / "doc" / "listening.png", dpi=150)


if __name__ == "__main__":
    plot(Path(sys.argv[1]))
