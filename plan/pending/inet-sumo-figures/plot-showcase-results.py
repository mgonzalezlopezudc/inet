#!/usr/bin/env python3
"""Reproduce the figure files from the showcase runs described in the summary."""

import argparse
import re
from pathlib import Path

import matplotlib

matplotlib.use("Agg")

import matplotlib.pyplot as plt
from matplotlib.ticker import MultipleLocator
from omnetpp.scave import results


def save_svg(figure, path):
    figure.savefig(path, metadata={"Date": None})
    svg = path.read_text(encoding="utf-8")
    path.write_text(re.sub(r"[ \t]+$", "", svg, flags=re.MULTILINE), encoding="utf-8")


def read_counts(run_directory, config):
    files = list(run_directory.glob("*.sca"))
    if len(files) != 1:
        raise ValueError(f"Expected exactly one scalar file in {run_directory}")
    results.set_inputs([str(files[0])])
    sent = results.get_scalars(
        'name =~ "packetSent:count" AND module =~ "**.vehicle[*].app[0]"',
        include_runattrs=True,
    )
    received = results.get_scalars(
        'name =~ "packetReceived:count" AND module =~ "**.roadsideUnit.app[0]"',
        include_runattrs=True,
    )
    if len(sent) != 2 or len(received) != 1:
        raise ValueError(f"Expected two vehicle apps and one roadside app in {run_directory}")
    for frame in (sent, received):
        if set(frame["configname"]) != {config} or set(frame["runnumber"].astype(str)) != {"0"}:
            raise ValueError(f"Unexpected run metadata in {run_directory}")
    return int(sent["value"].sum()), int(received["value"].iloc[0])


def plot_delivery(run_directory, destination):
    conditions = [
        ("Clear path · TraCI", "clear", "General"),
        ("Clear path · Embedded", "embedded", "Embedded"),
        ("Warehouse · TraCI", "shadow", "BuildingShadow"),
    ]
    counts = [read_counts(run_directory / directory, config) for _, directory, config in conditions]
    fig, axis = plt.subplots(figsize=(8, 3.1), layout="constrained")
    for row, (sent, received) in enumerate(counts):
        axis.barh(row, sent, color="#e2e8f0", height=0.56)
        axis.barh(row, received, color="#0f766e", height=0.56)
        axis.text(received - 0.6, row, str(received), ha="right", va="center", color="white", weight="bold")
        axis.text(sent + 0.55, row, f"{100 * received / sent:.0f}%", va="center", color="#334155")
    axis.set(
        title="Roadside telemetry delivery",
        xlabel="UDP broadcasts in 14 s (teal = received, full bar = sent)",
        yticks=range(len(conditions)),
        yticklabels=[label for label, _, _ in conditions],
        xlim=(0, max(sent for sent, _ in counts) * 1.14),
    )
    axis.invert_yaxis()
    axis.xaxis.set_major_locator(MultipleLocator(10))
    axis.grid(axis="x", color="#dbe4ed")
    axis.set_axisbelow(True)
    save_svg(fig, destination / "roadside-delivery.svg")
    plt.close(fig)


def read_speed(eventlog):
    event_time = re.compile(r"^E # \d+ t (\S+)")
    sample = re.compile(r"^- (?:\[DETAIL\]|DETAIL:)\s+SUMO sample northCar (.*)$")
    times, speeds = [], []
    with eventlog.open() as stream:
        timestamp = None
        for line in stream:
            if event := event_time.match(line):
                timestamp = float(event[1])
            if (record := sample.match(line)) and timestamp is not None and 0.1 <= timestamp <= 1.6:
                times.append(timestamp)
                speeds.append(float(record[1].split()[-2]))
    if [round(t * 10) for t in times] != list(range(1, 17)):
        raise ValueError(f"Expected one sample per traffic step from 0.1 to 1.6 s in {eventlog}")
    return times, speeds


def plot_advisory(run_directory, destination):
    times, response = read_speed(run_directory / "response.elog")
    no_response = read_speed(run_directory / "no-response.elog")
    no_delivery = read_speed(run_directory / "no-delivery.elog")
    if no_response != no_delivery or times != no_response[0]:
        raise ValueError("The speed traces for the two controls differ or the time grids do not match")
    fig, axis = plt.subplots(figsize=(8, 3.9), layout="constrained")
    axis.step(times, response, where="post", label="Advisory received and acted on", color="#0f766e", linewidth=2.2)
    axis.step(times, no_response[1], where="post", label="No response and no delivery (overlap)",
              color="#2f5496", linestyle="--", linewidth=1.8)
    axis.axvline(0.2, color="#64748b", linestyle=":", linewidth=1.1)
    axis.axvline(1.2, color="#64748b", linestyle=":", linewidth=1.1)
    axis.text(0.215, 8.95, "Request submitted", color="#475569", fontsize=9)
    axis.text(1.215, 8.95, "Release submitted", color="#475569", fontsize=9)
    axis.set(title="Speed of the car receiving the crossing advisory",
             xlabel="Simulation time [s]", ylabel="Sampled speed [m/s]", xlim=(0.1, 1.6))
    axis.xaxis.set_major_locator(MultipleLocator(0.2))
    axis.grid(axis="y", color="#dbe4ed")
    axis.set_axisbelow(True)
    axis.legend(loc="upper center", bbox_to_anchor=(0.5, -0.22), ncols=2, frameon=False)
    save_svg(fig, destination / "signal-advisory-speed.svg")
    plt.close(fig)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("run_directory", type=Path)
    parser.add_argument("destination", type=Path)
    args = parser.parse_args()
    args.destination.mkdir(parents=True, exist_ok=True)
    plt.rcParams.update({
        "font.size": 11,
        "axes.spines.top": False,
        "axes.spines.right": False,
        "axes.titleweight": "bold",
        "svg.fonttype": "none",
        "svg.hashsalt": "inet-sumo",
    })
    plot_delivery(args.run_directory, args.destination)
    plot_advisory(args.run_directory, args.destination)


if __name__ == "__main__":
    main()
