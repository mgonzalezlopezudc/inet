#!/usr/bin/env python3
"""Summarize matched acoustic simulations and make comparison plots."""

import argparse
import csv
import math
import shlex
import statistics
from collections import defaultdict
from pathlib import Path

import matplotlib.pyplot as plt
from scipy.stats import t


NODES = ("sensorA", "sensorB", "sink")
DURATION = 120.0
OFFER_DURATION = 90.0
PAYLOAD_BYTES = 72


def read_scalars(path):
    values = {}
    metadata = {}
    for line in path.read_text().splitlines():
        parts = shlex.split(line)
        if not parts:
            continue
        if parts[0] == "scalar" and len(parts) == 4:
            values[(parts[1], parts[2])] = float(parts[3])
        elif parts[0] in ("attr", "itervar") and len(parts) == 3:
            metadata[parts[1]] = parts[2]
        elif parts[0] == "par" and parts[2] == "startTime" and ".sensor" in parts[1]:
            metadata[parts[1]] = parts[3]
    return values, metadata


def read_vectors(path):
    definitions = {}
    series = defaultdict(list)
    for line in path.read_text().splitlines():
        parts = line.split()
        if not parts:
            continue
        if parts[0] == "vector" and len(parts) == 5:
            module, name = parts[2], parts[3]
            if name in ("powerConsumption:vector", "queueingTime:vector", "accessWait:vector", "endToEndDelay:vector"):
                definitions[parts[1]] = (module, name)
        elif parts[0] in definitions and len(parts) == 4:
            series[definitions[parts[0]]].append((float(parts[2]), float(parts[3])))
    return series


def percentile(values, fraction):
    if not values:
        return math.nan
    ordered = sorted(values)
    index = (len(ordered) - 1) * fraction
    lower = math.floor(index)
    upper = math.ceil(index)
    return ordered[lower] + (ordered[upper] - ordered[lower]) * (index - lower)


def integrate_power(series):
    if not series or series[0][0] != 0:
        raise ValueError("power vector must start at simulation time zero")
    total = 0.0
    for (time, power), (next_time, _) in zip(series, series[1:] + [(DURATION, 0)]):
        if next_time < time or next_time > DURATION:
            raise ValueError("power vector contains an invalid timestamp")
        total += (next_time - time) * power
    return total


def read_run(path):
    values, meta = read_scalars(path)
    vectors = read_vectors(path.with_suffix(".vec"))
    sent = sum(values[(f"SharedChannel.{node}.app[0]", "packetSent:count")] for node in NODES[:2])
    received = values[("SharedChannel.sink.app[0]", "packetReceived:count")]
    delivered_bytes = values[("SharedChannel.sink.app[0]", "packetReceived:sum(packetBytes)")]
    queue_drops = sum(values[(f"SharedChannel.{node}.wlan[0].queue", "droppedPacketsQueueOverflow:count")] for node in NODES[:2])
    energy = sum(integrate_power(vectors[(f"SharedChannel.{node}.wlan[0].radio.energyConsumer", "powerConsumption:vector")]) for node in NODES)
    waits = [value for node in NODES[:2]
             for _, value in vectors[(f"SharedChannel.{node}.wlan[0].queue", "queueingTime:vector")]]
    access = [value for node in NODES[:2]
              for _, value in vectors[(f"SharedChannel.{node}.wlan[0].mac", "accessWait:vector")]]
    delays = [value for _, value in vectors[("SharedChannel.sink.app[0]", "endToEndDelay:vector")]]
    metrics = {
        "offered_bps": sent * PAYLOAD_BYTES * 8 / OFFER_DURATION,
        "delivery_ratio": received / sent if sent else math.nan,
        "goodput_bps": delivered_bytes * 8 / DURATION,
        "delay_p50_s": percentile(delays, 0.50),
        "delay_p95_s": percentile(delays, 0.95),
        "queue_wait_mean_s": statistics.mean(waits) if waits else math.nan,
        "access_wait_mean_s": statistics.mean(access) if access else math.nan,
        "queue_drops": queue_drops,
        "energy_per_delivered_byte_j": energy / delivered_bytes if delivered_bytes else math.nan,
    }
    key = (meta["configname"], meta["interval"], int(meta["repetition"]))
    starts = tuple(meta[f"SharedChannel.{node}.app[0]"] for node in NODES[:2])
    return key, starts, metrics


def confidence(values):
    finite = [value for value in values if math.isfinite(value)]
    if not finite:
        return math.nan, math.nan, 0
    mean = statistics.mean(finite)
    half_width = t.ppf(0.975, len(finite) - 1) * statistics.stdev(finite) / math.sqrt(len(finite)) if len(finite) > 1 else math.nan
    return mean, half_width, len(finite)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("results", type=Path, help="directory with paired Aloha and Csma .sca and .vec files")
    parser.add_argument("--output", type=Path, default=Path("analysis"), help="output directory")
    args = parser.parse_args()
    runs = {}
    for path in sorted(args.results.glob("*.sca")):
        key, starts, metrics = read_run(path)
        if key in runs:
            raise ValueError(f"duplicate run {key}")
        runs[key] = (starts, metrics)
    if not runs:
        raise ValueError("no simulation results found")
    for profile, interval, repetition in runs:
        other = ("Csma" if profile == "Aloha" else "Aloha", interval, repetition)
        if (other not in runs or runs[other][0] != runs[(profile, interval, repetition)][0] or
                runs[other][1]["offered_bps"] != runs[(profile, interval, repetition)][1]["offered_bps"]):
            raise ValueError(f"missing or unmatched workload for {(profile, interval, repetition)}")

    groups = defaultdict(list)
    for (profile, interval, _), (_, metrics) in runs.items():
        groups[(profile, interval)].append(metrics)
    expected = {(profile, interval) for profile in ("Aloha", "Csma") for interval in ("2s", "5s", "10s")}
    if set(groups) != expected or any(len(group) != 10 for group in groups.values()):
        raise ValueError("expected ten matched repetitions for each profile and interval")

    args.output.mkdir(parents=True, exist_ok=True)
    rows = []
    for (profile, interval), samples in sorted(groups.items()):
        row = {"profile": profile, "interval": interval, "replications": len(samples)}
        for metric in samples[0]:
            mean, half_width, count = confidence([sample[metric] for sample in samples])
            row[metric] = mean
            row[metric + "_ci95"] = half_width
            row[metric + "_n"] = count
        rows.append(row)
    with (args.output / "summary.csv").open("w", newline="") as stream:
        writer = csv.DictWriter(stream, fieldnames=rows[0].keys(), lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)

    panels = [
        ("delivery_ratio", "Delivered / generated"),
        ("goodput_bps", "Application goodput (bit/s)"),
        ("delay_p95_s", "95th percentile delay (s)"),
        ("access_wait_mean_s", "Mean access wait (s)"),
        ("queue_drops", "Queue drops (packets)"),
        ("energy_per_delivered_byte_j", "Electrical energy / delivered byte (J/B)"),
    ]
    figure, axes = plt.subplots(3, 2, figsize=(11, 12), layout="constrained")
    for axis, (metric, label) in zip(axes.flat, panels):
        for profile in ("Aloha", "Csma"):
            subset = sorted((row for row in rows if row["profile"] == profile), key=lambda row: row["offered_bps"])
            axis.errorbar([row["offered_bps"] for row in subset], [row[metric] for row in subset],
                          yerr=[row[metric + "_ci95"] for row in subset], marker="o", capsize=3, label=profile)
        axis.set(xlabel="Offered application load (bit/s)", ylabel=label)
        axis.grid(alpha=0.25)
        axis.legend()
    figure.savefig(args.output / "comparison.png", dpi=160)
    print(f"Wrote {len(rows)} groups from {len(runs)} matched runs to {args.output}")


if __name__ == "__main__":
    main()
