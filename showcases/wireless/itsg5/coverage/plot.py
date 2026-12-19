#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Verify and render the four matched SumoCoverage runs."""

import argparse
import csv
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.patches import Patch
import numpy as np
from omnetpp.scave import results


TIMES = (0.05, 0.85, 1.65, 2.45)
CONDITIONS = {
    ("sparse", "car"): "One car",
    ("dense", "car"): "Three cars",
    ("sparse", "truck"): "One truck",
    ("dense", "truck"): "Truck and two cars",
}
GRID = {
    "sourceX": "-11m", "sourceY": "-12m", "sourceZ": "1.3m",
    "receiverZ": "1.3m", "firstX": "-56m", "firstY": "2m",
    "spacing": "1m", "columns": "91", "rows": "41",
    "frequency": "5.9GHz", "transmitPower": "10mW",
}


def load_runs(directory):
    files = [str(directory / f"coverage-{i}.vec") for i in range(4)]
    results.set_inputs(files)
    data = results.get_vectors(
        'module =~ "SumoCoverage.probe" AND name =~ "receivedPower:vector"',
        include_attrs=True, include_runattrs=True, include_itervars=True, include_config_entries=True,
    )
    runs = {}
    for _, row in data.iterrows():
        key = row.traffic, row.body
        if key not in CONDITIONS or key in runs:
            raise ValueError(f"Unexpected or duplicate condition {key}")
        expected = {
            "network": "SumoCoverage", "unit": "W", "seedset": "0", "*.sumoManager.sumoSeed": "42",
            "*.sumoManager.sumoConfiguration": f'absFilePath("{row.traffic}.sumocfg")',
            "*.physicalEnvironment.vehicleGeometry": f'xmldoc("{row.body}.xml")',
            "*.radioMedium.pathLoss.typename": "FreeSpacePathLoss",
            "*.radioMedium.obstacleLoss.typename": "DielectricObstacleLoss",
            **{f"*.probe.{name}": value for name, value in GRID.items()},
        }
        for field, value in expected.items():
            if row[field] != value:
                raise ValueError(f"{row.runID} has {field}={row[field]}, expected {value}")
        expected_times = np.repeat(TIMES, 41 * 91)
        if row.vectime.size != expected_times.size or not np.allclose(row.vectime, expected_times, rtol=0, atol=1e-14):
            raise ValueError(f"Missing, extra or mistimed samples in {row.runID}")
        power = row.vecvalue.reshape(len(TIMES), 41, 91)
        if not np.all(np.isfinite(power)) or np.any(power < 0) or np.any(power > power[0]) or np.any(power[0] == 0):
            raise ValueError(f"Invalid received power or clear reference in {row.runID}")
        runs[key] = power
    if runs.keys() != CONDITIONS.keys():
        raise ValueError("Expected sparse and dense runs for each central body")
    clear = runs["sparse", "car"][0]
    if any(not np.array_equal(values[0], clear) for values in runs.values()):
        raise ValueError("Unmatched clear-path references")
    for shape in ("car", "truck"):
        sparse, dense = runs["sparse", shape], runs["dense", shape]
        if np.any(dense > sparse) or not np.any(dense < sparse):
            raise ValueError(f"Extra vehicles must only add attenuation for {shape}")
        # A receiver at (-11, 10) is across the road from the fixed source.
        if not sparse[1, 8, 45] < clear[8, 45] or sparse[3, 8, 45] != clear[8, 45]:
            raise ValueError(f"Missing obstruction or recovery at the fixed receiver for {shape}")
    return runs


def write_summary(runs, filename):
    with filename.open("w", newline="") as stream:
        writer = csv.writer(stream)
        writer.writerow(["traffic", "body", "time_s", "receivers", "attenuated", "zero_power", "below_minus85dBm"])
        for key in CONDITIONS:
            power = runs[key]
            for time, sample in zip(TIMES, power):
                writer.writerow([*key, time, sample.size, np.sum(sample < power[0]),
                                 np.sum(sample == 0), np.sum(sample < 1e-3 * 10**(-85 / 10))])


def draw(runs, filename):
    figure, axes = plt.subplots(4, 3, figsize=(12.8, 9.5), sharex=True, sharey=True)
    figure.subplots_adjust(left=0.16, right=0.98, bottom=0.14, top=0.89, wspace=0.06, hspace=0.15)
    figure.suptitle("How moving vehicles attenuate a 5.9 GHz link", fontsize=18, weight="bold", y=0.982)
    figure.text(0.5, 0.938, "Extra loss relative to the clear road at 0.05 s   •   1 m receiver grid   •   Antennas at 1.3 m",
                ha="center", color="#3f5265")
    palette = matplotlib.colormaps["YlOrRd"].copy()
    palette.set_bad("#183756")
    for row, (key, caption) in enumerate(CONDITIONS.items()):
        power = runs[key]
        loss = -10 * np.ma.log10(np.ma.masked_equal(power, 0) / power[0])
        for column, time in enumerate(TIMES[1:]):
            axis = axes[row, column]
            image = axis.imshow(loss[column + 1], extent=(-56.5, 34.5, 1.5, 42.5), origin="lower",
                                interpolation="nearest", cmap=palette, vmin=0, vmax=3)
            if row == 0:
                axis.set_title(f"{time:.2f} s", fontsize=12, weight="bold")
            if column == 0:
                axis.text(-0.15, 0.5, caption, transform=axis.transAxes, ha="right", va="center",
                          fontsize=10, weight="bold")
            axis.tick_params(length=2, labelsize=9)
            axis.set_xticks([-50, -30, -10, 10, 30])
            axis.set_yticks([10, 20, 30, 40])
            for spine in axis.spines.values():
                spine.set_color("#8b9baf")
    figure.text(0.57, 0.099, "Receiver x (m)", ha="center")
    figure.text(0.014, 0.51, "Receiver y (m)", va="center", rotation="vertical")
    colorbar = figure.colorbar(image, cax=figure.add_axes([0.19, 0.056, 0.43, 0.013]), orientation="horizontal")
    colorbar.set_label("Extra loss (dB)")
    figure.legend(handles=[Patch(color="#183756", label="Zero modeled power")],
                  loc="lower left", bbox_to_anchor=(0.68, 0.027), frameon=False)
    figure.savefig(filename, dpi=160)
    plt.close(figure)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path, help="directory containing coverage-0.vec through coverage-3.vec")
    args = parser.parse_args()
    runs = load_runs(args.directory)
    write_summary(runs, args.directory / "coverage.csv")
    draw(runs, args.directory / "coverage.png")


if __name__ == "__main__":
    main()
