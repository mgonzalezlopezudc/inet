#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later

"""Summarize run 0 of each matched underwater forwarding configuration."""

import argparse
import csv
import json
import math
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
RUNTIME_CONFIGURATIONS = ("DbrIdeal", "DbrReplayBias", "DbrLive")
RUNTIME_TICKS = 10_000_000_000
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


def summarize_runtime(configuration, directory):
    """Reconcile passive packet, position and radio captures for one 10 s run."""
    path = directory / (configuration + "-#0.csv")
    with path.open(newline="") as stream:
        rows = list(csv.DictReader(stream))
    if not rows or rows[-1]["event"] != "finish" or int(rows[-1]["tick"]) != RUNTIME_TICKS:
        raise ValueError(f"{path} lacks its complete 10 s capture")
    offers, relays, receipts = {}, {}, {}
    states, active, airtime = [], {}, defaultdict(lambda: [0, 0, 0, 0])
    previous_tick = -1
    for row in rows:
        tick = int(row["tick"])
        if tick < previous_tick or not 0 <= tick <= RUNTIME_TICKS:
            raise ValueError(f"{path} has unordered or out-of-range events")
        previous_tick = tick
        event, node = row["event"], row["node"]
        if event in ("sent", "received"):
            identity = (int(row["origin"]), int(row["sequence"]))
            created = int(row["created_tick"])
            if identity[0] != 42 or created > tick:
                raise ValueError(f"{path} has an invalid packet identity or creation time")
            target = offers if event == "sent" and node == "sourceModule" else (
                relays if event == "sent" and node == "relayModule" else (
                    receipts if event == "received" and node == "sinkModule" else None))
            if target is not None:
                if identity in target:
                    raise ValueError(f"{path} has a duplicate {event} for {identity}")
                target[identity] = (tick, created)
        elif event == "estimate":
            status = int(row["status"])
            if status == 5:
                xyz = tuple(float(row[k]) for k in ("x", "y", "z"))
                if not all(math.isfinite(x) for x in xyz):
                    raise ValueError(f"{path} has a nonfinite position")
                expiry = int(row["expiry_tick"])
                oldest = int(row["oldest_tick"])
                if oldest > tick or expiry <= tick:
                    raise ValueError(f"{path} has a stale valid estimate")
                error = math.dist(xyz, (0, 0, -90))
            else:
                expiry, error = tick, None
            states.append((tick, status, expiry, error))
        elif event in ("tx_start", "tx_end"):
            identity = (node, int(row["tx_id"]))
            size = int(row["bytes"])
            if size <= 0:
                raise ValueError(f"{path} has an invalid transmission size")
            if event == "tx_start":
                if identity in active:
                    raise ValueError(f"{path} has duplicate transmission start {identity}")
                active[identity] = (tick, size)
                airtime[node][0] += 1
                airtime[node][1] += size
            else:
                if identity not in active:
                    raise ValueError(f"{path} has an unmatched transmission end {identity}")
                start, initial_size = active.pop(identity)
                if tick < start or size != initial_size:
                    raise ValueError(f"{path} has an inconsistent transmission {identity}")
                airtime[node][2] += tick - start
    for (node, _), (start, _) in active.items():
        airtime[node][2] += RUNTIME_TICKS - start
        airtime[node][3] += 1
    expected = {(42, i) for i in range(4)}
    if set(offers) != expected or [offers[(42, i)][0] for i in range(4)] != [
            2_430_000_000, 4_430_000_000, 6_430_000_000, 8_430_000_000]:
        raise ValueError(f"{path} does not contain the four configured offers")
    if not set(receipts) <= set(relays) <= set(offers):
        raise ValueError(f"{path} has an unmatched relay or sink identity")
    expected_relay_sequences = {
        "DbrIdeal": set(), "DbrReplayBias": {0, 1, 2, 3}, "DbrLive": {1, 3},
    }
    if configuration in expected_relay_sequences:
        expected_relay_ids = {(42, i) for i in expected_relay_sequences[configuration]}
        if set(relays) != expected_relay_ids or set(receipts) != expected_relay_ids:
            raise ValueError(f"{path} does not match the pinned forwarding outcomes")
        for identity in expected_relay_ids:
            if relays[identity][0] != offers[identity][0] + 870_000_000 or receipts[identity][0] != offers[identity][0] + 940_000_000:
                raise ValueError(f"{path} does not match the pinned relay and arrival times")
    for identity, (tick, created) in relays.items():
        if created != offers[identity][1] or tick < offers[identity][0]:
            raise ValueError(f"{path} has an inconsistent relay record")
    for identity, (tick, created) in receipts.items():
        if created != offers[identity][1] or tick < relays[identity][0]:
            raise ValueError(f"{path} has an inconsistent sink record")
    if not states or states[0][0] != 0:
        raise ValueError(f"{path} lacks its initial estimator state")
    valid_ticks, weighted_error = 0, 0.0
    for i, (start, status, expiry, error) in enumerate(states):
        end = states[i + 1][0] if i + 1 < len(states) else RUNTIME_TICKS
        if status == 5:
            duration = max(0, min(end, expiry, RUNTIME_TICKS) - start)
            valid_ticks += duration
            weighted_error += duration * error
    delays = [(tick - offers[key][0]) / 1e9 for key, (tick, _) in receipts.items()]
    ages = [(tick - created) / 1e9 for tick, created in receipts.values()]
    attempted = sum(values[0] for node, values in airtime.items() if node.endswith(".relay.rangingRadio"))
    radio_summary = {node: {"frames": a[0], "bytes": a[1], "airtime_s": a[2] / 1e9, "incomplete": a[3]}
                     for node, a in sorted(airtime.items())}
    return (configuration, len(offers), len(relays), len(receipts), len(offers) - len(receipts),
            sum(delays) / len(delays) if delays else "", sum(ages) / len(ages) if ages else "",
            valid_ticks / RUNTIME_TICKS, weighted_error / valid_ticks if valid_ticks else "",
            attempted, json.dumps(radio_summary, sort_keys=True, separators=(",", ":")))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("results", type=Path)
    group = parser.add_mutually_exclusive_group()
    group.add_argument("--aodv", action="store_true", help="summarize the three AODV controls")
    group.add_argument("--estimate-bias", action="store_true", help="summarize the six static estimate comparisons")
    group.add_argument("--runtime-estimates", action="store_true", help="summarize the three live ranging comparisons")
    args = parser.parse_args()
    writer = csv.writer(sys.stdout, lineterminator="\n")
    if args.runtime_estimates:
        writer.writerow(("configuration", "offered", "forwarded", "delivered", "missing",
                         "mean_latency_s", "mean_age_s", "valid_fraction", "mean_position_error_m",
                         "ranging_attempts", "radio_totals"))
        writer.writerows(summarize_runtime(configuration, args.results) for configuration in RUNTIME_CONFIGURATIONS)
        return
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
