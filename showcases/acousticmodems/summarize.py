#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later

"""Check the seeded receiver sweep and summarize packet delivery."""

import argparse
import csv
import math
import sys
from collections import defaultdict
from pathlib import Path


NOISE_RANGES_PW = {"Quiet": (0.1, 1), "Transition": (1, 10), "Noisy": (10, 20)}
SEEDS = set(range(64))
ROOT = "ModemTimingSweep."
FIELDS = {
    ("scalar", ROOT + "source", "packets:count"): "offered",
    ("scalar", ROOT + "service", "serviceAttempts:count"): "attempts",
    ("scalar", ROOT + "sink", "packets:count"): "delivered",
    ("param", ROOT + "radioMedium.backgroundNoise", "power"): "noise",
}


def receive_noise_ceiling():
    frequency_squared = 11.52**2
    absorption_db_per_km = (0.11 / (1 + 1 / frequency_squared)
                            + 44 / (1 + 4100 / frequency_squared)
                            + 0.000275 * frequency_squared + 0.003)
    received_pw = 1e6 * 300**-1.5 * 10**(-absorption_db_per_km * 0.299 / 10)
    return received_pw / 10**(14 / 10)


def wilson(successes, trials):
    proportion = successes / trials
    z = 1.959963984540054
    denominator = 1 + z**2 / trials
    center = (proportion + z**2 / (2 * trials)) / denominator
    half_width = z * math.sqrt(proportion * (1 - proportion) / trials + z**2 / (4 * trials**2)) / denominator
    return max(0, center - half_width), min(1, center + half_width)


def read_runs(path):
    runs = defaultdict(dict)
    with open(path, newline="", encoding="utf-8") as result_file:
        for row in csv.DictReader(result_file):
            name = row["attrname"] if row["type"] == "runattr" else None
            if name in {"configname", "repetition", "seedset"}:
                runs[row["run"]][name] = row["attrvalue"]
            key = FIELDS.get((row["type"], row["module"], row["name"]))
            if key:
                record = runs[row["run"]]
                if key in record:
                    raise ValueError(f"{row['run']}: duplicate {key}")
                record[key] = row["value"]
    return runs


def summarize(runs):
    delivered = {config: {} for config in NOISE_RANGES_PW}
    noise_ceiling = receive_noise_ceiling()
    for run, values in runs.items():
        config = values["configname"]
        seed = int(values["repetition"])
        noise_dbm, unit = values["noise"][:-3], values["noise"][-3:]
        noise_pw = 10**(float(noise_dbm) / 10 + 9)
        lower, upper = NOISE_RANGES_PW[config]
        if unit != "dBm" or not lower <= noise_pw <= upper:
            raise ValueError(f"{run}: noise outside the configured interval")
        successes = int(values["delivered"])
        if int(values["offered"]) != 1 or int(values["attempts"]) != 1 or successes != int(noise_pw < noise_ceiling):
            raise ValueError(f"{run}: disagrees with the independent link budget")
        if seed in delivered[config] or int(values["seedset"]) != seed:
            raise ValueError(f"{run}: unexpected or duplicate seed")
        delivered[config][seed] = successes
    results = []
    for config, samples in delivered.items():
        if samples.keys() != SEEDS:
            raise ValueError(f"{config}: expected one trial per seed from 0 to 63")
        trials = len(samples)
        successes = sum(samples.values())
        low, high = wilson(successes, trials)
        results.append((config, trials, successes, successes / trials, low, high))
    return results


def plot(results, output):
    import matplotlib

    matplotlib.use("Agg")
    import matplotlib.pyplot as plt

    plt.style.use(Path(__file__).resolve().parents[1] / "maritime/figures.mplstyle")
    figure, axis = plt.subplots(figsize=(7.8, 3.2), layout="constrained")
    for index, (config, trials, successes, fraction, low, high) in enumerate(results):
        axis.hlines(index, 100 * low, 100 * high, linewidth=2, color="#2856a1")
        axis.plot(100 * fraction, index, "o", markersize=8, color="#2856a1")
        axis.text(116, index, f"{successes}/{trials}", va="center", ha="right")
    axis.set_yticks(range(len(results)), [row[0] for row in results])
    axis.invert_yaxis()
    axis.set_xlim(-4, 118)
    axis.set_xticks(range(0, 101, 20))
    axis.set_xlabel("Delivered service units (%)")
    axis.set_title("Fixed modem service across seeded noise levels", loc="left", weight="bold")
    axis.grid(axis="x", color="#e2e8ee")
    axis.set_axisbelow(True)
    axis.spines[["top", "right", "left"]].set_visible(False)
    figure.savefig(output, dpi=180)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("input", help="CSV-R export of the three configurations")
    parser.add_argument("--plot", help="Output figure path (requires Matplotlib)")
    args = parser.parse_args()
    results = summarize(read_runs(args.input))
    writer = csv.writer(sys.stdout, lineterminator="\n")
    writer.writerow(["configuration", "attempts", "delivered", "fraction", "wilson95_low", "wilson95_high"])
    for config, attempts, successes, fraction, low, high in results:
        writer.writerow([config, attempts, successes, f"{fraction:.6f}", f"{low:.6f}", f"{high:.6f}"])
    if args.plot:
        plot(results, args.plot)
