#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later

"""Check matched acoustic access workloads and report one row per run."""

import argparse
import csv
import math
import shlex
import statistics
import sys
from collections import defaultdict
from decimal import Decimal
from pathlib import Path


ROOT = "AcousticAccessComparison."
SENSORS = ("sensorA", "sensorB")
NODES = (*SENSORS, "sink")
HORIZON = Decimal(240)
TICK = Decimal("0.000000001")
PAYLOAD_BYTES = 192
FRAME_TYPES = {
    Decimal("0.25"): (38, True),
    Decimal("0.7875"): (253, False),
    Decimal("0.7925"): (255, False),
    Decimal("0.8"): (258, False),
}
SHORT_RANGE_PROFILES = ("AlohaShortRange", "FamaShortRange", "ToneShortRange")
CONTENTION_PROFILES = (*SHORT_RANGE_PROFILES, "CsmaShortRange", "TdmaShortRange")
TONE_AIRTIME = Decimal("0.005")
TONE_BYTES = 12
SIGNALS = {
    "packetSent:vector(packetBytes)", "applicationDelay:vector",
    "transmissionState:vector", "powerConsumption:vector",
}


def read_outputs(path):
    scalars, metadata = {}, {}
    with path.open() as stream:
        for line in stream:
            if line.startswith("scalar "):
                _, module, name, value = shlex.split(line)
                scalars[module, name] = Decimal(value)
            elif line.startswith(("itervar ", "attr ")):
                _, name, value = shlex.split(line)
                metadata[name] = value
    identifiers = {}
    vectors = defaultdict(list)
    with path.with_suffix(".vec").open() as stream:
        for line in stream:
            if line.startswith("vector "):
                _, identifier, module, name, _ = shlex.split(line)
                if name in SIGNALS:
                    identifiers[identifier] = (module, name)
            elif line and line[0].isdigit():
                identifier, _, time, value = line.split()
                if identifier in identifiers:
                    vectors[identifiers[identifier]].append((Decimal(time), Decimal(value)))
    return scalars, metadata, vectors


def complete_transmissions(states):
    begin = None
    for time, state in states:
        if state == 2 and begin is None:
            begin = time
        elif state != 2 and begin is not None:
            yield time - begin
            begin = None
    if begin is not None:
        raise ValueError("unfinished transmission at the observation horizon")


def integrate_power(samples):
    if not samples or samples[0][0] != 0:
        raise ValueError("power vector must start at zero")
    energy = Decimal(0)
    for (time, power), (next_time, _) in zip(samples, samples[1:] + [(HORIZON, 0)]):
        if not time <= next_time <= HORIZON or not power.is_finite() or power < 0:
            raise ValueError("invalid radio power vector")
        energy += (next_time - time) * power
    return energy


def read_run(path):
    scalars, meta, vectors = read_outputs(path)
    profile = meta["configname"]
    is_fama = profile in ("Fama", "FamaShortRange")
    uses_tone = profile == "ToneShortRange"
    key = profile, meta["interval"], meta["range"], int(meta["seedset"]), meta["secondStart"]
    offers = tuple(tuple(vectors[ROOT + host + ".app[0]", "packetSent:vector(packetBytes)"])
                   for host in SENSORS)
    offered = sum(len(records) for records in offers)
    if any(size != PAYLOAD_BYTES for records in offers for _, size in records):
        raise ValueError(f"{path} contains unexpected offered bytes")
    if offered != sum(scalars[ROOT + host + ".app[0]", "packetSent:count"] for host in SENSORS):
        raise ValueError(f"{path} has incomplete packet-sent recording")
    delivered = tuple(int(scalars[ROOT + f"sink.app[{i}]", "packetReceived:count"]) for i in range(len(SENSORS)))
    latencies = []
    for i, records in enumerate(offers):
        events = vectors[ROOT + f"sink.app[{i}]", "applicationDelay:vector"]
        offered_times = {time for time, _ in records}
        origins = [(time - age).quantize(TICK) for time, age in events]
        if len(events) != delivered[i] or len(set(origins)) != len(events) or not set(origins) <= offered_times:
            raise ValueError(f"{path} has incomplete, duplicate or unmatched reception events")
        latencies.extend(time - origin for (time, _), origin in zip(events, origins))
    delivered_total = sum(delivered)
    if any(received > len(records) for received, records in zip(delivered, offers)):
        raise ValueError(f"{path} has more receive events than offers")
    queues = tuple(ROOT + host + ".wlan[0].queue" for host in SENSORS)
    if any(scalars[queue, "queueLength:last"] != 0 for queue in queues):
        raise ValueError(f"{path} still has queued packets at the observation horizon")
    queue_drops = sum(int(scalars[queue, "droppedPacketsQueueOverflow:count"]) for queue in queues)
    reservation_failures = None
    if is_fama:
        macs = tuple(ROOT + host + ".wlan[0].mac" for host in SENSORS)
        succeeded = sum(int(scalars[mac, "reservationSucceeded:last"]) for mac in macs)
        reservation_failures = sum(int(scalars[mac, "reservationFailed:last"]) for mac in macs)
        if succeeded + reservation_failures + queue_drops != offered:
            raise ValueError(f"{path} has unresolved FAMA records at the observation horizon")
    data_frames = control_frames = frame_bytes = control_bytes = 0
    airtime = energy = Decimal(0)
    for name in NODES:
        radio = ROOT + name + ".wlan[0].radio"
        for duration in complete_transmissions(vectors[radio, "transmissionState:vector"]):
            expected_durations = (
                (Decimal("0.25"), Decimal("0.8")) if is_fama
                else (Decimal("0.7875"),) if profile == "CsmaShortRange"
                else (Decimal("0.7925"),)
            )
            if duration not in expected_durations:
                raise ValueError(f"{path} has unexpected on-air duration {duration}")
            num_bytes, control = FRAME_TYPES[duration]
            airtime += duration
            frame_bytes += num_bytes
            if control:
                control_frames += 1
                control_bytes += num_bytes
            else:
                data_frames += 1
        energy += integrate_power(vectors[radio + ".energyConsumer", "powerConsumption:vector"])
        if uses_tone:
            tone_radio = ROOT + name + ".wlan[0].tone.radio"
            for duration in complete_transmissions(vectors[tone_radio, "transmissionState:vector"]):
                if duration != TONE_AIRTIME:
                    raise ValueError(f"{path} has unexpected tone duration {duration}")
                airtime += duration
                frame_bytes += TONE_BYTES
                control_frames += 1
                control_bytes += TONE_BYTES
            energy += integrate_power(vectors[tone_radio + ".energyConsumer", "powerConsumption:vector"])
    if not is_fama and data_frames + queue_drops != offered:
        raise ValueError(f"{path} has unresolved no-ACK records at the observation horizon")
    fairness_denominator = len(SENSORS) * sum(count * count for count in delivered)
    metrics = (
        offered, *delivered, delivered_total / offered if offered else math.nan,
        statistics.mean(latencies) if latencies else math.nan,
        delivered_total * PAYLOAD_BYTES * 8 / HORIZON,
        delivered_total ** 2 / fairness_denominator if fairness_denominator else math.nan,
        data_frames, control_frames, frame_bytes, control_bytes, airtime, energy, queue_drops, reservation_failures,
    )
    return key, offers, metrics


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("results", type=Path)
    parser.add_argument("--short-range", action="store_true", help="compare all three short-range MACs")
    parser.add_argument("--contention", action="store_true", help="compare all five short-range MACs in campaign output")
    args = parser.parse_args()
    runs = {}
    for path in sorted(args.results.glob("*/*.sca" if args.contention else "*.sca")):
        key, offers, metrics = read_run(path)
        if key in runs:
            raise ValueError(f"duplicate run {key}")
        runs[key] = offers, metrics
    starts = ("1.35s", "2s", "2.5s")
    profiles = CONTENTION_PROFILES if args.contention else SHORT_RANGE_PROFILES if args.short_range else ("Aloha", "Fama")
    ranges = ("38m", "75m") if args.short_range or args.contention else ("150m", "300m")
    expected = {(profile, interval, distance, seed, starts[seed])
                for profile in profiles for interval in ("2s", "8s")
                for distance in ranges for seed in range(3)}
    if runs.keys() != expected:
        raise ValueError("expected three matched runs for each profile, interval and range")
    writer = csv.writer(sys.stdout, lineterminator="\n")
    writer.writerow((
        "profile", "interval", "range", "seed_set", "second_start", "offered", "delivered_a",
        "delivered_b", "pdr", "mean_delay_s", "goodput_bps", "jain_fairness", "data_frames",
        "control_frames", "frame_bytes", "control_frame_bytes", "airtime_s", "radio_energy_j",
        "queue_drops", "reservation_failures",
    ))
    for key, (offers, metrics) in sorted(runs.items()):
        baseline = (profiles[0], *key[1:])
        if offers != runs[baseline][0]:
            raise ValueError(f"unmatched source event times or sizes for {key}")
        writer.writerow((*key, *metrics))


if __name__ == "__main__":
    main()
