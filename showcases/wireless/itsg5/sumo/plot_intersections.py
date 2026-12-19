#!/usr/bin/env python3
"""Plot the six matched runs produced by tests/misc/sumo/check-intersections.py."""

import argparse
import csv
import math
from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt


ADVICE = ("IntersectionNoAdvice", "IntersectionPerfectAdvice", "IntersectionSpeedAdvice")
PRIORITY = ("CorridorFixed", "CorridorUnmatched", "CorridorPriority")
COLORS = ("#4e6278", "#bd7015", "#007c78")
INK = "#162e44"


def read_trips(directory):
    trips = {}
    with (directory / "trips.csv").open(newline="") as stream:
        for row in csv.DictReader(stream):
            key = row["config"], row["vehicle"]
            if key in trips:
                raise ValueError(f"Duplicate trip {key}")
            travel, wait = float(row["travel_s"]), float(row["waiting_s"])
            if not (math.isfinite(travel) and 0 <= wait <= travel):
                raise ValueError(f"Invalid trip {key}")
            trips[key] = (travel, wait)
    expected = {(config, car) for config in ADVICE for car in ("west", "south")}
    expected.update((config, car) for config in PRIORITY for car in ("emergency", "ordinary1", "ordinary2"))
    if trips.keys() != expected:
        raise ValueError(f"Unexpected or missing trips {trips.keys() ^ expected}")
    return trips


def read_west(directory, config):
    """Keep the first 15 s of committed SUMO samples, including stopped steps."""
    times, speeds = [], []
    now = None
    with (directory / config / "simulation.log").open() as stream:
        for line in stream:
            if "SUMO step " in line:
                now = float(line.split()[-1])
                if now > 15:
                    break
            elif "SUMO sample west " in line:
                times.append(now)
                speeds.append(float(line.split()[-2]))
    if times != [step / 10 for step in range(1, 151)] or any(not math.isfinite(s) or s < 0 for s in speeds):
        raise ValueError(f"Expected 150 valid west approach samples in {config}")
    return times, speeds


def plot(directory, output):
    trips = read_trips(directory)
    samples = [read_west(directory, config) for config in ADVICE]
    if samples[1] != samples[2]:
        raise ValueError("Ideal and radio speed traces differ, so a shared line would hide a difference")
    plt.rcParams.update({
        "font.size": 11, "text.color": INK, "axes.labelcolor": INK, "xtick.color": INK, "ytick.color": INK,
        "axes.spines.top": False, "axes.spines.right": False, "axes.edgecolor": "#c1cbd2",
        "axes.titleweight": "bold", "axes.titlelocation": "left", "axes.titlepad": 12,
        "axes.axisbelow": True, "grid.color": "#e6ebef",
    })
    fig = plt.figure(figsize=(12, 7.9), layout="constrained")
    grid = fig.add_gridspec(2, 2, width_ratios=(0.9, 1.65), hspace=0.16, wspace=0.08)
    speed = fig.add_subplot(grid[0, :])
    waiting = fig.add_subplot(grid[1, 0])
    journey = fig.add_subplot(grid[1, 1])
    speed.set_title("A   West approach speed during the first 15 seconds")
    speed.set(xlim=(0, 15), ylim=(-0.2, 7.55), xlabel="Simulation time (s)", ylabel="Speed (m/s)")
    speed.set_xticks(range(16))
    speed.grid(axis="y")
    speed.step(*samples[0], where="post", linewidth=2.5, color=COLORS[0], label="No advice")
    speed.step(*samples[2], where="post", linewidth=2.5, color=COLORS[2], label="Radio and ideal advice")
    speed.legend(loc="lower left", frameon=False)

    waiting.set_title("B   West vehicle waiting time")
    labels = ("No advice", "Ideal timing", "Radio timing")
    bars = waiting.barh(labels, [trips[config, "west"][1] for config in ADVICE], color=COLORS, height=0.52)
    waiting.invert_yaxis()
    waiting.bar_label(bars, fmt="%.1f", padding=5, fontweight="bold")
    waiting.set(xlim=(0, 3.75), xlabel="Waiting time (s)")
    waiting.grid(axis="x")
    journey.set_title("C   Travel time across the two junctions")
    for i, (config, label, color) in enumerate(zip(PRIORITY, ("Fixed", "Unmatched ID", "Priority"), COLORS)):
        values = [trips[config, car][0] for car in ("emergency", "ordinary1", "ordinary2")]
        bars = journey.bar([group + (i - 1) * 0.275 for group in range(3)], values, width=0.25, label=label, color=color)
        journey.bar_label(bars, fmt="%.1f", padding=3, fontsize=10)
    journey.set_xticks(range(3), ["Emergency vehicle", "Crossing car 1", "Crossing car 2"])
    journey.set(ylim=(0, 47), ylabel="Trip duration (s)")
    journey.grid(axis="y")
    journey.legend(ncols=3, loc="upper center", frameon=False)
    fig.savefig(output, dpi=160, facecolor="white", bbox_inches="tight")
    plt.close(fig)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path, help="Output directory from check-intersections.py")
    parser.add_argument("--output", type=Path, default=Path("intersection-results.png"))
    args = parser.parse_args()
    plot(args.directory, args.output)
