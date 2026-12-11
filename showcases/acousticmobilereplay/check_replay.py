#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later

"""Check matched mobile replay results against the declared synthetic link."""

import argparse
from decimal import Decimal
import math
from pathlib import Path


def analytic_gain():
    frequency_squared = 11.52**2
    absorption_db_per_km = (
        0.11 * frequency_squared / (1 + frequency_squared)
        + 44 * frequency_squared / (4100 + frequency_squared)
        + 0.000275 * frequency_squared
        + 0.003
    )
    loss_db = 15 * math.log10(150) + absorption_db_per_km * 0.149
    return 10 ** (-loss_db / 10)


def verify(results, name, reference_gain):
    transmissions, receptions = {}, {}
    with (results / f"{name}-0.tlog").open() as records:
        for line in records:
            fields = line.split()
            direction, packet, start = fields[0], fields[4], Decimal(fields[7])
            events = transmissions if direction == "T" else receptions
            if packet in events:
                raise ValueError(f"{name}: repeated {direction} entry for {packet}")
            events[packet] = start
    expected = {f"survey-observation-{i}": Decimal(1 + i * 5) for i in range(3)}
    if transmissions != expected or receptions != {packet: start + Decimal("0.1") for packet, start in expected.items()}:
        raise ValueError(f"{name}: unexpected departure or arrival")

    stem = results / f"{name}-#0"
    delivered = None
    for line in stem.with_suffix(".sca").read_text().splitlines():
        if line.startswith("scalar MobileChannelReplay.logger.app[0] packetReceived:count "):
            delivered = int(line.split()[-1])
    if delivered != len(expected):
        raise ValueError(f"{name}: expected {len(expected)} UDP receipts, found {delivered}")

    minimum_by_time = []
    vector_id = None
    with stem.with_suffix(".vec").open() as vectors:
        for line in vectors:
            fields = line.split()
            if fields and fields[0] == "vector" and fields[2:4] == [
                "MobileChannelReplay.logger.wlan[0].radio", "minSnir:vector"
            ]:
                vector_id = fields[1]
            elif vector_id is not None and fields and fields[0] == vector_id:
                minimum_by_time.append((Decimal(fields[2]), float(fields[3])))
    if [time for time, _ in minimum_by_time] != [start + Decimal("0.01") for start in receptions.values()]:
        raise ValueError(f"{name}: SNIR samples did not match receiving frame ends")
    expected_snir = 1e-6 * reference_gain / 1e-12
    samples = [value for _, value in minimum_by_time]
    if not all(math.isclose(value, expected_snir, rel_tol=1e-9) for value in samples):
        raise ValueError(f"{name}: SNIR values {samples} disagree with {expected_snir}")
    available = sum(value >= 10 ** (3 / 10) for value in samples)
    print(f"{name}: {delivered}/{len(expected)} UDP receipts, "
          f"{available}/{len(expected)} departures above threshold, "
          f"gain={reference_gain:.10g}, min/mean SNIR={min(samples):.9f}/{sum(samples) / len(samples):.9f}, "
          "delay=0.1 s")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("results", type=Path)
    args = parser.parse_args()
    verify(args.results, "Imported", 0.00004)
    verify(args.results, "Analytical", analytic_gain())


if __name__ == "__main__":
    main()
