#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later

import argparse
import subprocess
from pathlib import Path

import matplotlib.pyplot as plt
from matplotlib.ticker import MaxNLocator
from omnetpp.scave import results


TEAL = "#007579"
ORANGE = "#B94700"


def capture_fields(path, display_filter, *fields):
    command = ["tshark", "-n", "-r", str(path), "-Y", display_filter, "-T", "fields"]
    for field in fields:
        command.extend(("-e", field))
    output = subprocess.run(command, check=True, capture_output=True, text=True).stdout
    return [line.split("\t") for line in output.splitlines()]


def plot_cam_transmissions(result_directory, output_directory):
    figure, axes = plt.subplots(figsize=(7, 2.8), layout="constrained")
    for row, config, color in ((1, "CamStationary", ORANGE), (0, "CamMoving", TEAL)):
        packets = capture_fields(result_directory / f"{config}-cam.pcapng",
                                 "btpb.dstport == 2001", "frame.time_epoch")
        if not packets:
            raise ValueError(f"No transmitted CAMs found for {config}")
        times = [float(timestamp) for (timestamp,) in packets]
        axes.eventplot(times, lineoffsets=row, linelengths=0.56, colors=color, linewidths=2.5)

    axes.set(title="Vehicle CAM transmissions at seed set 0", xlabel="Simulation time (s)",
             xlim=(0, 4), ylim=(-0.55, 1.55), yticks=[0, 1], yticklabels=["Moving", "Parked"])
    axes.grid(axis="x", alpha=0.25)
    figure.savefig(output_directory / "cam-transmissions.png", dpi=220)
    plt.close(figure)


def plot_denm_forwarding(result_directory, output_directory):
    figure, axes = plt.subplots(figsize=(7, 3.1), layout="constrained")
    stations = ("roadside", "relay", "vehicle")
    first_departure = None
    for row, station in enumerate(stations):
        ((timestamp, destination, hop_limit),) = capture_fields(
            result_directory / f"denm-{station}.pcapng",
            "btpb.dstport == 2002 && geonw.seq_num == 0",
            "frame.time_epoch", "wlan.da", "geonw.bh.rhl",
        )
        timestamp = float(timestamp)
        if first_departure is None:
            first_departure = timestamp
        elapsed_ms = 1000 * (timestamp - first_departure)
        broadcast = destination == "ff:ff:ff:ff:ff:ff"
        axes.scatter(elapsed_ms, row, color=ORANGE if broadcast else TEAL,
                     marker="D" if broadcast else "o", s=48, zorder=3)
        mode = "Broadcast" if broadcast else "Unicast"
        axes.annotate(f"{mode}, hop limit {hop_limit}", (elapsed_ms, row),
                      xytext=(9, 0), textcoords="offset points", va="center", fontsize=9)

    axes.set(title="First roadside warning at seed set 0",
             xlabel="Time since first captured transmission (ms)",
             yticks=range(len(stations)), yticklabels=[station.capitalize() for station in stations],
             ylim=(2.55, -0.55), xlim=(-0.05, 1.25))
    axes.grid(axis="x", alpha=0.25)
    figure.savefig(output_directory / "denm-forwarding.png", dpi=220)
    plt.close(figure)


def plot_profile_delivery(result_directory, output_directory):
    configurations = ("Profile1", "Profile2", "Mixed", "MixedNgv")
    results.set_inputs([str(result_directory / f"{config}-#0.sca") for config in configurations])
    scalars = results.get_scalars(
        'module =~ "**.receiver.*" AND (name =~ "camReceived:count" OR name =~ "denmReceived:count")',
        include_runattrs=True,
    )
    if len(scalars) != 8 or set(scalars["seedset"]) != {"0"}:
        raise ValueError("Expected one CAM count and one DENM count for each profile at seed set 0")
    counts = scalars.pivot(index="configname", columns="name", values="value").loc[list(configurations)]

    figure, axes = plt.subplots(figsize=(7, 3.3), layout="constrained")
    for offset, statistic, label, color in (
        (-0.17, "camReceived:count", "Decoded CAMs", TEAL),
        (0.17, "denmReceived:count", "Accepted DENM actions", ORANGE),
    ):
        bars = axes.bar([index + offset for index in range(len(counts))], counts[statistic],
                        width=0.31, label=label, color=color, zorder=3)
        axes.bar_label(bars, fmt="%.0f", padding=4)

    axes.set(title="Facilities messages at the final receiver, seed set 0", ylabel="Messages",
             xticks=range(len(configurations)), xticklabels=configurations)
    axes.set_ylim(0, 1.45 * counts.to_numpy().max() + 0.1)
    axes.yaxis.set_major_locator(MaxNLocator(integer=True))
    axes.grid(axis="y", alpha=0.25)
    axes.legend(loc="upper right")
    figure.savefig(output_directory / "profile-delivery.png", dpi=220)
    plt.close(figure)


def main():
    plt.switch_backend("Agg")
    parser = argparse.ArgumentParser(description="Draw the recorded ITS-G5 road showcase figures.")
    parser.add_argument("--results", type=Path, default=Path("results"))
    parser.add_argument("--output", type=Path, default=Path("results"))
    arguments = parser.parse_args()
    arguments.output.mkdir(parents=True, exist_ok=True)

    plot_cam_transmissions(arguments.results, arguments.output)
    plot_denm_forwarding(arguments.results, arguments.output)
    plot_profile_delivery(arguments.results, arguments.output)


if __name__ == "__main__":
    main()
