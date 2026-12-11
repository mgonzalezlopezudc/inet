# SPDX-License-Identifier: LGPL-3.0-or-later

"""Measure numeric reconstruction from recorded final-sink observations."""

import argparse
import csv
import json
import math
import re
import struct
from fractions import Fraction

from observation_freshness import HEADER, first_receptions, natural, read_capture


READING = struct.Struct("!BBQd")
DECIMAL = re.compile(r"[+-]?(?:[0-9]+\.?[0-9]*|\.[0-9]+)(?:[eE][+-]?[0-9]+)?")


def read_samples(stream):
    rows = csv.reader(stream, strict=True)
    if next(rows, []) != ["timeNs", "valueC"]:
        raise ValueError("Invalid sample trace header")
    previous_ns = -1
    for row in rows:
        if len(row) != 2 or not DECIMAL.fullmatch(row[1]):
            raise ValueError("Invalid sample row")
        nanoseconds = natural(row[0])
        value = float(row[1])
        if nanoseconds <= previous_ns or nanoseconds >= 2**64 or not math.isfinite(value):
            raise ValueError("Sample times must be increasing and values finite")
        previous_ns = nanoseconds
        yield Fraction(nanoseconds, 10**9), value


def reconstruct(capture, origin, samples):
    if origin not in capture.origins:
        raise ValueError("Origin does not belong to the capture cohort")
    samples = list(samples)
    result = {"samples": len(samples), "definedSamples": 0, "coverage": None, "maeC": None}
    if not samples or capture.finished_at is None or capture.finished_at < samples[-1][0]:
        return result
    if capture.sink_total != len(capture.received):
        return result

    first, _ = first_receptions(capture, samples[-1][0])
    events = []
    seen_samples = set()
    for receipt in first.values():
        if receipt.origin != origin:
            continue
        payload = receipt.wire[HEADER.size:]
        if len(payload) != READING.size:
            raise ValueError("This capture does not use the fixed numeric payload")
        version, unit, sequence, value = READING.unpack(payload)
        if ((version, unit) != (1, 1) or not math.isfinite(value)
                or value == 0 and math.copysign(1, value) < 0):
            raise ValueError("Invalid numeric payload")
        if sequence not in seen_samples:
            seen_samples.add(sequence)
            events.append((receipt.event_time, receipt.generation, value))
    events.sort(key=lambda event: event[0])

    next_delivery = 0
    freshest = None
    remembered = 0.0
    absolute_error = Fraction(0)
    for tick, sample in samples:
        while next_delivery < len(events) and events[next_delivery][0] <= tick:
            _, generated, value = events[next_delivery]
            if freshest is None or generated > freshest:
                freshest, remembered = generated, value
            next_delivery += 1
        if freshest is not None:
            result["definedSamples"] += 1
            absolute_error += abs(Fraction(sample) - Fraction(remembered))
    defined = result["definedSamples"]
    result["coverage"] = Fraction(defined, len(samples))
    if defined:
        result["maeC"] = float(absolute_error / defined)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("capture", type=argparse.FileType("r", encoding="utf-8"))
    parser.add_argument("trace", type=argparse.FileType("r", encoding="utf-8"))
    parser.add_argument("--origin", required=True, type=int)
    args = parser.parse_args()
    try:
        with args.capture, args.trace:
            result = reconstruct(read_capture(args.capture), args.origin, read_samples(args.trace))
    except (ValueError, csv.Error, OverflowError) as error:
        parser.error(str(error))
    print(json.dumps(result, indent=2, default=str))


if __name__ == "__main__":
    main()
