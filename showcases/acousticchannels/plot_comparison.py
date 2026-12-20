#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later

"""Compare recorded propagation delay and power for fixed or moving replay."""

import argparse
import csv
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np


def vector(module, name):
    from omnetpp.scave import results
    rows = results.get_vectors(f'module =~ "**.{module}" AND name =~ "{name}:vector"')
    if len(rows) != 1:
        raise ValueError(f"Expected one {module}.{name} vector, found {len(rows)}")
    return rows.iloc[0]


def packet_results(path, source_power, noise_power):
    from omnetpp.scave import results
    results.set_inputs([str(path)])
    tx = vector("transmitter", "transmissionState")
    rx = vector("receiver", "receptionState")
    snir = vector("receiver", "minSnir")
    departures = tx.vectime[tx.vecvalue == 2]  # TRANSMITTING
    arrivals = rx.vectime[rx.vecvalue == 3]  # RECEIVING
    if not (len(departures) == len(arrivals) == len(snir.vecvalue) == 3):
        raise ValueError(f"Expected three non-overlapping departures and receptions in {path}")
    if np.any(~np.isfinite(snir.vecvalue)) or np.any(snir.vecvalue <= 0):
        raise ValueError(f"Invalid SNIR in {path}")
    if np.any(arrivals < departures) or np.any(snir.vectime <= arrivals):
        raise ValueError(f"Unexpected departure, arrival or reception order in {path}")
    loss_db = 10 * np.log10(source_power / (noise_power * snir.vecvalue))
    return departures, arrivals - departures, loss_db


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("result_directory", type=Path, nargs="?")
    parser.add_argument("output_directory", type=Path, nargs="?")
    parser.add_argument("--generated", type=Path)
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()
    if args.generated or args.output:
        if not (args.generated and args.output) or args.result_directory or args.output_directory:
            parser.error("use --generated RUN_DIRECTORY --output OUTPUT_DIRECTORY")
        from generatedcomparison import render
        return render(args.generated, args.output, plt)
    if not args.result_directory or not args.output_directory:
        parser.error("both legacy result and output directories are required")
    args.output_directory.mkdir(parents=True, exist_ok=True)

    plt.style.use(Path(__file__).resolve().parents[1] / "maritime/figures.mplstyle")
    fig, (delay_axis, loss_axis) = plt.subplots(2, 1, sharex=True, figsize=(7.1, 5.2), layout="constrained")
    fig.suptitle("Stationary acoustic channel replay")
    with (args.output_directory / "comparison.csv").open("w", newline="") as output:
        writer = csv.writer(output, lineterminator="\n")
        writer.writerow(["configuration", "departure_s", "delay_s", "loss_db"])
        for config, label, style in [
            ("AnalyticReplay", "Analytical direct path", dict(marker="o", facecolors="none", edgecolors="#2856a1", s=95)),
            ("ImportedReplay", "Imported snapshots", dict(marker="D", color="#ad501d", s=35)),
        ]:
            path = args.result_directory / f"{config}-#0.vec"
            departures, delays, losses = packet_results(path, source_power=1e-6, noise_power=1e-12)
            for departure, delay, loss in zip(departures, delays, losses, strict=True):
                writer.writerow([config, f"{departure:.9f}", f"{delay:.9f}", f"{loss:.9f}"])
            delay_axis.scatter(departures, delays * 1000, label=label, **style)
            loss_axis.scatter(departures, losses, **style)

    for axis in (delay_axis, loss_axis):
        axis.axvline(10, color="#7c7c7c", linestyle="--", linewidth=1)
        axis.grid(axis="y", alpha=0.25)
        axis.set_xlim(0, 12)
    delay_axis.set_ylabel("Arrival delay (ms)")
    delay_axis.set_ylim(95, 125)
    delay_axis.legend(loc="upper left", frameon=False)
    loss_axis.set_ylabel("Power loss (dB)")
    loss_axis.set_xlabel("Departure time (s)")
    loss_axis.annotate("Dataset snapshot changes", xy=(10, 34.8), xytext=(5.4, 36.3),
                       arrowprops=dict(arrowstyle="->", color="#666666"), color="#444444")
    fig.savefig(args.output_directory / "comparison.png", dpi=180)


if __name__ == "__main__":
    main()
