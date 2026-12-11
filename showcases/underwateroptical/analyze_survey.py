#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later

"""Compute first-delivery goodput and delay from the matched survey vectors."""

import argparse
from decimal import Decimal
from pathlib import Path
import shlex


PACKET_BYTES = "packetReceived:vector(packetBytes)"
RECORD_SEQUENCE = "rcvdPkSeqNo:vector"


def load_survey(path, bearer):
    root = "OpticalAcousticSurvey"
    source = f"{root}.surveyor.app[0]"
    sink = f"{root}.logger.app[0]"
    sent = "packetSent:vector(packetBytes)"
    mac_events = "sentDownPk:vector(packetBytes)"
    interfaces = [f"{root}.surveyor.wlan[{index}].mac" for index in range(2)]
    expected = {(source, sent), (sink, PACKET_BYTES), (sink, RECORD_SEQUENCE)}
    expected.update((interface, mac_events) for interface in interfaces)
    series = {key: {} for key in expected}
    vector_keys = {}
    with path.open(encoding="utf-8") as vector_file:
        for line in vector_file:
            if line.startswith("vector "):
                _, vector_id, module, name, columns = shlex.split(line)
                key = module, name
                if key in expected:
                    if columns != "ETV" or key in vector_keys.values():
                        raise ValueError(f"{path}: expected one ETV series for {key}")
                    vector_keys[vector_id] = key
            elif line and line[0].isdigit():
                vector_id, *values = line.split()
                if vector_id in vector_keys:
                    event, tick, value = values
                    samples = series[vector_keys[vector_id]]
                    key = int(event), Decimal(tick)
                    number = Decimal(value)
                    if key in samples or not number.is_finite() or number != int(number):
                        raise ValueError(f"{path}: duplicate sample or invalid integral value")
                    samples[key] = int(number)
    if expected != set(vector_keys.values()):
        raise ValueError(f"{path}: required survey vector declarations are missing")

    sent_samples = series[(source, sent)]
    offers = {
        sequence: (tick, sent_samples[(event, tick)])
        for sequence, (event, tick) in enumerate(sorted(sent_samples))
    }
    selected_interface = 0 if bearer == "optical" else 1
    counts = [len(series[(interface, mac_events)]) for interface in interfaces]
    if counts[selected_interface] != len(offers) or counts[1 - selected_interface] != 0:
        raise ValueError(f"{path}: frame counts {counts} disagree with fixed bearer {bearer}")

    sequences = series[(sink, RECORD_SEQUENCE)]
    received_bytes = series[(sink, PACKET_BYTES)]
    if sequences.keys() != received_bytes.keys():
        raise ValueError(f"{path}: sink sequence numbers and payload lengths do not reconcile")
    receipts = [(sequence, event[1], received_bytes[event]) for event, sequence in sequences.items()]
    return offers, receipts


def merge_windows(windows, horizon):
    merged = []
    for start, end in sorted(windows):
        if not start.is_finite() or not end.is_finite() or start >= end:
            raise ValueError("contact window endpoints must be finite and increasing")
        start, end = max(start, Decimal(0)), min(end, horizon)
        if start >= end:
            continue
        if merged and start <= merged[-1][1]:
            merged[-1] = merged[-1][0], max(end, merged[-1][1])
        else:
            merged.append((start, end))
    return merged


def measure(offers, receipts, windows, horizon):
    if not horizon.is_finite() or horizon <= 0:
        raise ValueError("survey horizon must be finite and positive")
    contacts = merge_windows(windows, horizon)
    contact_duration = sum((end - start for start, end in contacts), Decimal(0))
    received_sequences = set()
    total_bytes = 0
    contact_bytes = 0
    delays = []
    for sequence, tick, size in sorted(receipts, key=lambda row: row[1]):
        if tick < 0 or tick >= horizon or sequence in received_sequences:
            continue
        if sequence not in offers:
            raise ValueError(f"received unknown sequence {sequence}")
        generation, offered_size = offers[sequence]
        if generation < 0 or tick < generation or offered_size != size or size < 0:
            raise ValueError(f"receipt conflicts with offer {sequence}")
        received_sequences.add(sequence)
        total_bytes += size
        if any(start <= tick < end for start, end in contacts):
            contact_bytes += size
        delays.append(tick - generation)

    return {
        "offered": len(offers),
        "delivered": len(received_sequences),
        "delivered_bytes": total_bytes,
        "contact_duration_s": contact_duration,
        "contact_fraction": contact_duration / horizon,
        "survey_goodput_Bps": Decimal(total_bytes) / horizon,
        "contact_goodput_Bps": Decimal(contact_bytes) / contact_duration if contact_duration else None,
        "mean_delay_s": sum(delays) / len(delays) if delays else None,
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("vectors", type=Path)
    parser.add_argument("--bearer", choices=("optical", "acoustic"), required=True)
    parser.add_argument("--horizon", type=Decimal, default=Decimal(8))
    parser.add_argument("--window", nargs=2, type=Decimal, action="append", default=None, metavar=("START", "END"))
    args = parser.parse_args()
    windows = args.window if args.window is not None else [(Decimal(0), Decimal("2.5")), (Decimal("5.5"), Decimal(8))]
    offers, receipts = load_survey(args.vectors, args.bearer)
    for metric, value in measure(offers, receipts, windows, args.horizon).items():
        if value is not None:
            print(f"{metric}={value}")


if __name__ == "__main__":
    main()
