#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later

"""Summarize run 0 of each matched underwater forwarding configuration."""

import argparse
import csv
import shlex
import sys
from bisect import bisect_right
from collections import defaultdict
from decimal import Decimal
from pathlib import Path


CONFIGURATIONS = (
    "FloodingSparse", "DbrSparse", "VbfSparse",
    "FloodingDense", "DbrDense", "VbfDense",
    "FloodingVoid", "DbrVoid", "VbfVoid",
)
AODV_CONFIGURATIONS = ("AodvAcoustic", "AodvDefaultTimers", "AodvVoid")
ESTIMATE_CONFIGURATIONS = (
    "DbrSparse", "DbrDeeperEstimate", "DbrNoProgressEstimate",
    "VbfSparse", "VbfPipeEdgeEstimate", "VbfOutsidePipeEstimate",
)
VECTOR_NAMES = {
    "submission:vector", "delivery:vector", "transmissionState:vector",
    "packetSent:vector(packetBytes)", "packetReceived:vector(packetBytes)",
}
PREAMBLE = Decimal("0.01")
BITRATE = 19600
TICK = Decimal("0.000000001")


def load_outputs(base_path):
    scalars = {}
    with base_path.with_suffix(".sca").open() as stream:
        for line in stream:
            if line.startswith("scalar "):
                _, module, name, value = shlex.split(line)
                scalars[module, name] = Decimal(value)
    vectors = defaultdict(list)
    identifiers = {}
    with base_path.with_suffix(".vec").open() as stream:
        for line in stream:
            if line.startswith("vector "):
                _, identifier, module, name, _ = shlex.split(line)
                if name in VECTOR_NAMES:
                    identifiers[identifier] = (module, name)
            elif line and line[0].isdigit():
                identifier, _, time, value = line.split()
                if identifier in identifiers:
                    vectors[identifiers[identifier]].append((Decimal(time), Decimal(value)))
    return scalars, vectors


def transmission_durations(vectors):
    for (module, name), samples in vectors.items():
        if name != "transmissionState:vector":
            continue
        begin = None
        for time, state in samples:
            if state == 2 and begin is None:
                begin = time
            elif state != 2 and begin is not None:
                yield time - begin
                begin = None
        if begin is not None:
            raise ValueError(f"{module} still transmits at the end of the run")


def frame_duration(frame_bytes):
    return PREAMBLE + (Decimal(frame_bytes * 8) / BITRATE).quantize(TICK)


def summarize(configuration, directory):
    scalars, vectors = load_outputs(directory / (configuration + "-#0"))
    root = "UnderwaterRoutingComparison."

    def app_count(host, counter):
        return int(scalars[root + host + ".app[0]", counter])

    sent = app_count("source", "sourceSubmitted")
    received = app_count("sink", "sinkUnique")
    duplicates = app_count("sink", "duplicate")
    start = [time for time, value in vectors[root + "source.app[0]", "submission:vector"] if value > 0]
    delivery = [time for time, value in vectors[root + "sink.app[0]", "delivery:vector"] if value > 0]
    if len(start) != sent or len(delivery) != received:
        raise ValueError(f"{configuration} has unequal event and scalar totals")
    mean_latency = ""
    if len(start) == len(delivery) and sent and all(
        send <= receive and (i == len(start) - 1 or receive < start[i + 1])
        for i, (send, receive) in enumerate(zip(start, delivery))
    ):
        mean_latency = (sum(delivery) - sum(start)) / sent
    durations = list(transmission_durations(vectors))
    frames, airtime = len(durations), sum(durations)
    submissions = sent + sum(int(value) for (_, name), value in scalars.items() if name == "relaySubmitted")
    frame_bytes = 130 if configuration.startswith("Vbf") else 98
    if submissions != frames or airtime != frames * frame_duration(frame_bytes):
        raise ValueError(f"{configuration} has unexpected frame count or airtime")
    history_evictions = sum(int(value) for (_, name), value in scalars.items() if name == "historyEvictions")
    return (
        configuration, sent, received, Decimal(received) / sent if sent else "", duplicates,
        mean_latency, frames, Decimal(frames) / received if received else "", airtime, frames * frame_bytes,
        history_evictions,
    )


def summarize_aodv(configuration, directory):
    scalars, vectors = load_outputs(directory / (configuration + "-#0"))
    source = "UnderwaterRoutingComparison.source.app[0].io"
    sink = "UnderwaterRoutingComparison.sink.app[0]"
    offers = vectors[source, "packetSent:vector(packetBytes)"]
    receipts = vectors[sink, "packetReceived:vector(packetBytes)"]
    starts = [time for time, _ in offers]
    if (starts != [1, 6, 11] or len(offers) != scalars[source, "packetSent:count"] or
            len(receipts) != scalars[sink, "packetReceived:count"] or
            any(size != 5 for _, size in offers + receipts)):
        raise ValueError(f"{configuration} does not match the three-record, five-byte workload")

    delays = {}
    for time, _ in receipts:
        # In this fixture each delivered record must arrive before the next offer.
        index = bisect_right(starts, time) - 1
        if index < 0 or index in delays:
            raise ValueError(f"{configuration} has an unexpected receipt at {time}")
        delays[index] = time - starts[index]

    # These are complete acoustic frame sizes for the fixture's UDP data, RREQ and RREP.
    size_by_duration = {frame_duration(size): size for size in (68, 87, 83)}
    durations = list(transmission_durations(vectors))
    if not durations or any(duration not in size_by_duration for duration in durations):
        raise ValueError(f"{configuration} has missing or unrecognized acoustic frame durations")
    frame_sizes = [size_by_duration[duration] for duration in durations]
    data_frames = frame_sizes.count(68)
    control_frames = len(frame_sizes) - data_frames
    control_bytes = sum(size for size in frame_sizes if size != 68)
    delivered = len(delays)
    return (
        configuration, len(offers), delivered, Decimal(delivered) / len(offers),
        sum(delays.values()) / delivered if delivered else "",
        data_frames, control_frames, control_bytes,
        Decimal(len(frame_sizes)) / delivered if delivered else "", sum(durations), sum(frame_sizes),
    )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("results", type=Path)
    group = parser.add_mutually_exclusive_group()
    group.add_argument("--aodv", action="store_true", help="summarize the three AODV controls")
    group.add_argument("--estimate-bias", action="store_true", help="summarize the six static estimate comparisons")
    args = parser.parse_args()
    writer = csv.writer(sys.stdout, lineterminator="\n")
    if args.aodv:
        writer.writerow((
            "configuration", "generated", "delivered", "pdr", "mean_latency_s",
            "data_frames", "control_frames", "control_frame_bytes",
            "frames_per_delivery", "airtime_s", "frame_bytes",
        ))
        writer.writerows(summarize_aodv(configuration, args.results) for configuration in AODV_CONFIGURATIONS)
        return
    writer.writerow((
        "configuration", "generated", "delivered", "pdr", "sink_duplicates",
        "mean_latency_s", "acoustic_frames", "frames_per_delivery", "airtime_s", "frame_bytes",
        "history_evictions",
    ))
    configurations = ESTIMATE_CONFIGURATIONS if args.estimate_bias else CONFIGURATIONS
    writer.writerows(summarize(configuration, args.results) for configuration in configurations)


if __name__ == "__main__":
    main()
