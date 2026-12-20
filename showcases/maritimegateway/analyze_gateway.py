#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later

"""Check the showcase accounting and write per-run gateway measurements."""

import argparse
import csv
import shlex
import statistics
import sys
from pathlib import Path


EXPECTED_RECORDS = {
    "DirectPathUdp": 8,
    "ContendedAcoustic": 0,
    "BufferedSurface": 8,
    "ChartedMobility": 8,
}
BUOY = "ChartedGateway.buoy.app[0]"
SHORE = "ChartedGateway.shore.app[0]"
POSITIONS = [("ChartedGateway.survey.mobility", f"position{axis}:vector") for axis in "XYZ"]
GATEWAY_VECTORS = [
    (BUOY, "queueWait:vector"), (BUOY, "queueLength:vector"),
    (SHORE, "observationDelay:vector"),
]


def read_scalars(path):
    results = {}
    with path.open() as stream:
        for line in stream:
            if line.startswith("scalar "):
                _, module, name, value = shlex.split(line)
                results[module, name] = float(value)
    return results


def read_vectors(path, requested):
    ids = {}
    samples = {key: [] for key in requested}
    with path.open() as stream:
        for line in stream:
            if line.startswith("vector "):
                _, identifier, module, name, columns = shlex.split(line)
                if (module, name) in samples:
                    if columns != "ETV":
                        raise ValueError(f"{path}: unexpected vector format {columns}")
                    ids[identifier] = (module, name)
            elif line[:1].isdigit():
                fields = line.split()
                if fields[0] in ids:
                    identifier, _, time, value = fields
                    samples[ids[identifier]].append((float(time), float(value)))
    return [samples[key] for key in requested]


def measure(path, record_samples=None):
    config, run = path.stem.split("-#")
    values = read_scalars(path)
    generated = sum(values[f"ChartedGateway.{name}.app[0]", "generated"]
                    for name in ("survey", "sensor"))
    ingress = values[BUOY, "ingress"]
    submitted = values[BUOY, "submitted"]
    unique = values[SHORE, "unique"]
    queued = values[BUOY, "queued"]
    payload = values[SHORE, "uniquePayloadBytes"]
    acoustic_departures = sum(values[f"ChartedGateway.{name}.wlan[0].mac", "sentDownPk:count"]
                              for name in ("survey", "sensor"))
    corrupt_at_buoy = values["ChartedGateway.buoy.wlan[0].mac", "packetDropIncorrectlyReceived:count"]
    unexpected = [values[BUOY, name] for name in (
        "overflow", "malformed", "expiredOnArrival", "expiredInQueue",
        "discardedOnStop", "discardedAfterStop", "localDrop", "socketErrors",
    )] + [values[SHORE, name] for name in ("duplicates", "conflicts", "malformed")]
    expected_corrupt = 4 if config == "ContendedAcoustic" else 0
    if (generated != 8 or acoustic_departures != generated or corrupt_at_buoy != expected_corrupt or
            unique != EXPECTED_RECORDS[config] or
            ingress != values[BUOY, "accepted"] or
            ingress != submitted + queued or submitted != unique or
            queued or any(unexpected) or payload != unique * len("temperature")):
        raise ValueError(f"{path}: unexpected gateway accounting")

    vector_path = path.with_suffix(".vec")
    waits, lengths, delays = read_vectors(vector_path, GATEWAY_VECTORS)
    if len(waits) != submitted or len(delays) != unique or (lengths and lengths[-1][1]):
        raise ValueError(f"{path}: missing delay samples or queue failed to drain")
    if config == "ChartedMobility":
        coordinates = [dict(samples) for samples in read_vectors(vector_path, POSITIONS)]
        for time, waypoint in [(0, (50, 50, -20)), (10, (150, 100, -30)), (20, (250, 150, -30))]:
            if any(time not in samples or abs(samples[time] - value) > 1e-9
                   for samples, value in zip(coordinates, waypoint, strict=True)):
                raise ValueError(f"{path}: position did not reach waypoint at {time} s")
    acoustic = []
    surface = []
    for order, ((departure, wait), (arrival, total)) in enumerate(zip(waits, delays, strict=True)):
        # A single FIFO and point-to-point Ethernet preserve submission order.
        surface_delay = arrival - departure
        acoustic_delay = total - wait - surface_delay
        if not (surface_delay > 0 and acoustic_delay > 0 and wait >= 0):
            raise ValueError(f"{path}: inconsistent hop timestamps")
        acoustic.append(acoustic_delay)
        surface.append(surface_delay)
        if record_samples is not None:
            record_samples.append({
                "config": config,
                "seed": int(run),
                "shore_order": order,
                "creation_s": arrival - total,
                "acoustic_s": acoustic_delay,
                "queue_s": wait,
                "surface_s": surface_delay,
                "end_to_end_s": total,
            })

    return {
        "config": config,
        "seed": int(run),
        "generated": int(generated),
        "acoustic_missing": int(generated - ingress),
        "corrupt_at_buoy": int(corrupt_at_buoy),
        "queued_at_end": int(queued),
        "unique_delivered": int(unique),
        "peak_queue_records": int(max((value for _, value in lengths), default=0)),
        "payload_goodput_bps": payload * 8 / 35,
        "mean_acoustic_s": statistics.mean(acoustic) if acoustic else None,
        "mean_surface_s": statistics.mean(surface) if surface else None,
        "mean_queue_s": statistics.mean(wait for _, wait in waits) if waits else None,
        "mean_end_to_end_s": statistics.mean(delay for _, delay in delays) if delays else None,
        "min_end_to_end_s": min((delay for _, delay in delays), default=None),
        "max_end_to_end_s": max((delay for _, delay in delays), default=None),
    }


def plot(runs, output):
    import matplotlib.pyplot as plt

    labels = ["Direct path", "Contention", "Buffered surface", "Charted mobility"]
    configurations = [[row for row in runs if row["config"] == name] for name in EXPECTED_RECORDS]
    plt.style.use(Path(__file__).resolve().parents[1] / "maritime/figures.mplstyle")
    fig, (delivery, latency) = plt.subplots(2, 1, figsize=(7.6, 5.2), layout="constrained")
    positions = range(len(labels))
    delivery.bar(positions, [statistics.mean(row["unique_delivered"] for row in group)
                             for group in configurations], color="#00776f", width=0.56)
    delivery.set(ylabel="Records delivered", ylim=(0, 9), yticks=range(0, 9, 2))
    delivery.axhline(8, color="#687882", linewidth=1, linestyle="--", label="Generated")
    delivery.legend(loc="lower center", bbox_to_anchor=(0.5, 1), frameon=False)
    bottom = [0.0] * len(labels)
    for metric, label, color in [
        ("mean_acoustic_s", "Acoustic hop", "#00776f"),
        ("mean_queue_s", "Buoy queue", "#d98218"),
        ("mean_surface_s", "Surface hop", "#6d4c9e"),
    ]:
        values = [statistics.mean(row[metric] or 0 for row in group) for group in configurations]
        latency.bar(positions, values, bottom=bottom, label=label, width=0.56, color=color)
        bottom = [base + value for base, value in zip(bottom, values, strict=True)]
    latency.set(ylabel="Mean delay (s)", ylim=(0, 15))
    latency.text(1, 0.45, "No delivery", ha="center", color="#45525e")
    latency.legend(loc="upper left", frameon=False)
    for axis in (delivery, latency):
        axis.set_xticks(list(positions), labels)
        axis.spines[["top", "right"]].set_visible(False)
    fig.savefig(output, dpi=180)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("result_dir", type=Path)
    parser.add_argument("--plot", type=Path, help="optionally render a comparison plot with Matplotlib")
    parser.add_argument("--records", type=Path, help="optionally write all received record delays to a CSV")
    parser.add_argument("--qtenv-vector", type=Path, help="compare ChartedMobility run 0 with its Qtenv vectors")
    args = parser.parse_args()
    paths = [candidate for candidate in args.result_dir.glob("*-#*.sca")
             if candidate.stem.split("-#")[0] in EXPECTED_RECORDS]
    record_samples = [] if args.records else None
    runs = [measure(path, record_samples) for path in sorted(paths)]
    if {(row["config"], row["seed"]) for row in runs} != {
            (config, seed) for config in EXPECTED_RECORDS for seed in range(5)}:
        raise ValueError("Expected five matched seeds for each named configuration")
    if args.qtenv_vector:
        vectors = POSITIONS + GATEWAY_VECTORS
        headless = read_vectors(args.result_dir / "ChartedMobility-#0.vec", vectors)
        interactive = read_vectors(args.qtenv_vector, vectors)
        if headless != interactive:
            raise ValueError("Qtenv position or gateway samples differ from Cmdenv")
    writer = csv.DictWriter(sys.stdout, fieldnames=runs[0].keys())
    writer.writeheader()
    writer.writerows(runs)
    if args.records:
        with args.records.open("w", newline="") as stream:
            writer = csv.DictWriter(stream, fieldnames=record_samples[0].keys())
            writer.writeheader()
            writer.writerows(record_samples)
    if args.plot:
        plot(runs, args.plot)


if __name__ == "__main__":
    main()
