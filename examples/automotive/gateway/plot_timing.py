#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Plot run 0 from the CAN gateway example, including its outage control."""

from collections import defaultdict
from pathlib import Path

import matplotlib.pyplot as plt


def read_vectors(config):
    vectors = defaultdict(list)
    names = {}
    with Path(f"results/{config}-#0.vec").open() as stream:
        for line in stream:
            fields = line.split()
            if fields[:1] == ["vector"] and fields[4] == "ETV":
                names[fields[1]] = (fields[2].removeprefix("AutomotiveGateway."), fields[3].split(":")[0])
            elif len(fields) == 4 and fields[0] in names:
                vectors[names[fields[0]]].append((float(fields[2]), float(fields[3])))
    return vectors


def plot():
    blue, teal, orange, ink = "#2D6596", "#008477", "#BB4D2B", "#172E44"
    plt.rcParams.update({"font.size": 11, "text.color": ink, "axes.labelcolor": ink,
                         "xtick.color": ink, "ytick.color": ink})
    fig, (delay, outage) = plt.subplots(2, 1, figsize=(10, 5.7), layout="constrained")
    for ax in (delay, outage):
        ax.spines[:].set_visible(False)
        ax.grid(axis="x", color="#D8E1E9")
        ax.tick_params(length=0, pad=6)
        ax.set_axisbelow(True)

    delay.set_title("A    Time to the first Ethernet delivery", loc="left", weight="bold", pad=12)
    for row, config in enumerate(("TimeAware", "General")):
        values = read_vectors(config)
        arrival, can_time = values["gateway.host", "gatewayIngressDelay"][0]
        delivered, _ = values["receiver.socket", "packetReceived"][0]
        wait = values["gateway.eth.queue.queue[0]", "queueingTime"][0][1] if config == "TimeAware" else 0
        left = 0
        for width, label, colour in [(can_time, "CAN", blue), (wait, "Gate wait", teal)]:
            if width:
                width *= 1e6
                delay.barh(row, width, left=left, height=0.46, color=colour)
                delay.text(left + width / 2, row, f"{label}   {width:.0f} µs", color="white",
                           ha="center", va="center", weight="bold")
                left += width
        total = (delivered - arrival + can_time) * 1e6
        delay.barh(row, total - left, left=left, height=0.46, color=orange)
        delay.text(total + 9, row, f"{total:.2f} µs", va="center", weight="bold")
    delay.set(yticks=[0, 1], yticklabels=["TimeAware", "General"], xlim=(0, 610),
              ylim=(-0.6, 1.6), xlabel="Time since CAN source release (µs)")

    outage.set_title("B    Gateway and FlexRay events during recovery", loc="left", weight="bold", pad=14)
    values = read_vectors("Outage")
    outage.axvspan(75, 105, color="#F8E8DE")
    for row, key, colour, marker in [
        (2, ("gateway.host", "gatewayOutageDropped"), orange, "X"),
        (1, ("gateway.host", "gatewayIngressDelay"), blue, "o"),
        (0, ("peer[0].host", "receivedOnA"), teal, "|"),
    ]:
        times = [t * 1000 for t, value in values[key] if row or value == 3]
        outage.scatter(times, [row] * len(times), marker=marker, s=118, linewidths=2, color=colour)
    outage.set(yticks=[0, 1, 2], yticklabels=["Slot 3 at peer 0", "Admitted", "Dropped"],
               xticks=range(75, 176, 10), xlim=(70, 180), ylim=(-0.65, 2.65), xlabel="Simulation time (ms)")
    fig.savefig("timing.png", dpi=160)


if __name__ == "__main__":
    plot()
