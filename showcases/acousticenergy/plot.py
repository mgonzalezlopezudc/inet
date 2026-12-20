# SPDX-License-Identifier: LGPL-3.0-or-later
"""Check run 0 of each five-second experiment and plot the electrical budget."""

import math
from pathlib import Path
import sys

import matplotlib.pyplot as plt


def read_run(directory, name, packets, duration):
    with (directory / f"{name}-#0.sca").open() as stream:
        values = {fields[1:3]: float(fields[3]) for line in stream
                  if (fields := tuple(line.split())) and fields[0] == "scalar"
                  and fields[2] in ("packetReceived:count", "powerConsumption:timeavg")}
    if values["AcousticEnergy.buoy.app[0]", "packetReceived:count"] != packets:
        raise ValueError(f"{name}: unexpected number of deliveries")
    energies = []
    for host, watts in (("sensor", 1), ("buoy", 0.2)):
        energy = 5 * values[f"AcousticEnergy.{host}.energyStorage", "powerConsumption:timeavg"]
        if not math.isclose(energy, 0.5 + duration * (watts - 0.1), abs_tol=1e-8):
            raise ValueError(f"{name}: unexpected {host} energy {energy} J")
        energies.append(energy)
    return energies


def main(directory, output):
    runs = [read_run(directory, "Listening", 0, 0),
            read_run(directory, "OneReport", 1, 1.18),
            read_run(directory, "TwoReports", 2, 1.784)]
    plt.style.use(Path(__file__).resolve().parents[1] / "maritime/figures.mplstyle")
    plt.rcParams.update({"svg.hashsalt": "acousticenergy", "font.size": 13,
                         "text.color": "#103550", "axes.labelcolor": "#103550",
                         "xtick.color": "#103550", "ytick.color": "#103550"})
    figure, axes = plt.subplots(2, 1, figsize=(9, 5.3), sharex=True, layout="constrained")
    for i, (ax, label, color) in enumerate(zip(axes, ["Sensor", "Buoy"], ["#2856a1", "#00776f"])):
        ax.set_title(label, loc="left", weight="bold", color=color)
        ax.set_axisbelow(True)
        ax.grid(axis="x", color="#e2ebef")
        ax.spines[:].set_visible(False)
        ax.tick_params(length=0, pad=8)
        ax.set_yticks([2, 1, 0], ["Listening", "1 × 72 B", "2 × 36 B"])
        ax.set_xlim(0, 2.55)
        for y, row in zip([2, 1, 0], runs):
            ax.barh(y, row[i], height=0.56, color=color)
            ax.barh(y, runs[0][i], height=0.56, color="#a8c6d6")
            ax.text(row[i] + 0.04, y, f"{row[i]:.4f}", va="center")
    axes[-1].set_xlabel("Electrical energy in five seconds (J)")
    figure.savefig(output, metadata={"Date": None})


if __name__ == "__main__":
    main(Path(sys.argv[1]), Path(sys.argv[2]))
