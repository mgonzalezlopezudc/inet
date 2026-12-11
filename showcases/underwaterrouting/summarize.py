#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later

"""Summarize run 0 of each matched underwater forwarding configuration."""

import argparse
import csv
import shlex
import sys
from collections import defaultdict
from decimal import Decimal
from pathlib import Path


CONFIGURATIONS = (
    "FloodingSparse", "DbrSparse", "FloodingDense", "DbrDense", "FloodingVoid", "DbrVoid",
)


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
                if name in {"submission:vector", "delivery:vector", "transmissionState:vector"}:
                    identifiers[identifier] = (module, name)
            elif line and line[0].isdigit():
                identifier, _, time, value = line.split()
                if identifier in identifiers:
                    vectors[identifiers[identifier]].append((Decimal(time), Decimal(value)))
    return scalars, vectors


def transmission_totals(vectors):
    count = 0
    duration = Decimal(0)
    for (module, name), samples in vectors.items():
        if name != "transmissionState:vector":
            continue
        begin = None
        for time, state in samples:
            if state == 2 and begin is None:
                begin = time
            elif state != 2 and begin is not None:
                count += 1
                duration += time - begin
                begin = None
        if begin is not None:
            raise ValueError(f"{module} still transmits at the end of the run")
    return count, duration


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
    frames, airtime = transmission_totals(vectors)
    submissions = sent + sum(int(value) for (_, name), value in scalars.items() if name == "relaySubmitted")
    if submissions != frames or airtime != frames * Decimal("0.05"):
        raise ValueError(f"{configuration} has unexpected frame count or airtime")
    history_evictions = sum(int(value) for (_, name), value in scalars.items() if name == "historyEvictions")
    return (
        configuration, sent, received, Decimal(received) / sent if sent else "", duplicates,
        mean_latency, frames, Decimal(frames) / received if received else "", airtime, frames * 98,
        history_evictions,
    )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("results", type=Path)
    args = parser.parse_args()
    writer = csv.writer(sys.stdout, lineterminator="\n")
    writer.writerow((
        "configuration", "generated", "delivered", "pdr", "sink_duplicates",
        "mean_latency_s", "acoustic_frames", "frames_per_delivery", "airtime_s", "frame_bytes",
        "history_evictions",
    ))
    writer.writerows(summarize(configuration, args.results) for configuration in CONFIGURATIONS)


if __name__ == "__main__":
    main()
