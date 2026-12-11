# SPDX-License-Identifier: LGPL-3.0-or-later

"""Compute freshness and deadline metrics for one recorded observation sink."""

import argparse
import csv
import json
import re
import struct
from collections import Counter
from dataclasses import dataclass, field
from fractions import Fraction


HEADER = struct.Struct("!BIQQH")
COLUMNS = ("kind", "origin", "timeSeconds", "recordHex", "total")


def natural(value):
    if not re.fullmatch(r"[0-9]+", value):
        raise ValueError(f"Expected an unsigned integer, got {value!r}")
    return int(value)


@dataclass(frozen=True)
class Observation:
    event_time: Fraction
    generation: Fraction
    origin: int
    sequence: int
    wire: bytes

    @property
    def identity(self):
        return (self.origin, self.sequence)


@dataclass
class Capture:
    origins: set = field(default_factory=set)
    sent: list = field(default_factory=list)
    received: list = field(default_factory=list)
    generated: dict = field(default_factory=dict)
    sink_total: int | None = None
    finished_at: Fraction | None = None


def read_observation(time, wire):
    if not re.fullmatch(r"(?:[a-fA-F0-9]{2})+", wire):
        raise ValueError("Invalid serialized record")
    wire = bytes.fromhex(wire)
    if len(wire) < HEADER.size:
        raise ValueError("Truncated observation header")
    version, origin, sequence, timestamp, payload_length = HEADER.unpack_from(wire)
    generation = Fraction(timestamp, 10**9)
    if (version != 1 or origin == 0 or payload_length != len(wire) - HEADER.size
            or generation > time):
        raise ValueError("Invalid observation header")
    return Observation(time, generation, origin, sequence, wire)


def read_capture(stream):
    capture = Capture()
    def complete_rows():
        for line in stream:
            if not line.endswith("\n"):
                return
            yield next(csv.reader([line], strict=True))

    rows = complete_rows()
    if tuple(next(rows, ())) != COLUMNS:
        raise ValueError("Invalid capture header")
    last_event = Fraction(0)
    for row in rows:
        if len(row) != len(COLUMNS) or capture.finished_at is not None:
            raise ValueError("Invalid or trailing capture row")
        kind, origin, timestamp, wire, total = row
        if kind == "source" and origin and not (timestamp or wire or total):
            source_id = natural(origin)
            if source_id in capture.origins or not 1 <= source_id < 2**32:
                raise ValueError("Invalid or duplicate declared source")
            capture.origins.add(source_id)
        elif kind in ("sent", "refused", "received") and timestamp and wire and not total:
            time = Fraction(timestamp)
            if time < 0:
                raise ValueError("Negative event time")
            last_event = max(last_event, time)
            event = read_observation(time, wire)
            if kind in ("sent", "refused"):
                if natural(origin) != event.origin or event.origin not in capture.origins:
                    raise ValueError("Source event does not match its declared origin")
                capture.sent.append(event)
            elif origin:
                raise ValueError("The sink row must omit the source recorder ID")
            else:
                capture.received.append(event)
        elif kind == "sourceTotal" and origin and total and not (timestamp or wire):
            source_id = natural(origin)
            if source_id not in capture.origins or source_id in capture.generated:
                raise ValueError("Invalid or duplicate source total")
            capture.generated[source_id] = natural(total)
        elif kind == "sinkTotal" and total and not (origin or timestamp or wire):
            if capture.sink_total is not None:
                raise ValueError("Duplicate sink total")
            capture.sink_total = natural(total)
        elif kind == "finished" and timestamp and not (origin or wire or total):
            capture.finished_at = Fraction(timestamp)
            if capture.finished_at < last_event:
                raise ValueError("Capture ends before its last signal")
        else:
            raise ValueError(f"Invalid capture row {row!r}")
    return capture


def first_receptions(capture, horizon):
    unique = {}
    counts = {"unique": 0, "duplicates": 0, "conflicts": 0}
    for event in sorted(capture.received, key=lambda event: event.event_time):
        if event.event_time > horizon:
            break
        if event.origin not in capture.origins:
            continue
        previous = unique.get(event.identity)
        if previous is None:
            unique[event.identity] = event
            counts["unique"] += 1
        else:
            counts["duplicates"] += 1
            if previous.wire != event.wire:
                counts["conflicts"] += 1
    return unique, counts


def freshness(events, start, horizon):
    latest = None
    previous = start
    area = duration = peak = Fraction(0)
    for time, generation in sorted(events) + [(horizon, None)]:
        end = max(start, time)
        if latest is not None and end > previous:
            area += (end - previous) * (end + previous - 2 * latest) / 2
            duration += end - previous
            peak = max(peak, end - latest)
        previous = end
        if generation is not None and (latest is None or latest < generation):
            latest = generation
    return {
        "areaSecondsSquared": area if duration else None,
        "definedSeconds": duration,
        "coverage": duration / (horizon - start),
        "meanSeconds": area / duration if duration else None,
        "peakSeconds": peak if duration else None,
    }


def deadlines(sent, first, complete, start, horizon, deadline):
    counts = dict.fromkeys(("matured", "timely", "late", "missing", "unknown", "censored"), 0)
    for identity, generated in sent.items():
        if not start <= generated.generation <= horizon:
            continue
        due = generated.generation + deadline
        if due > horizon:
            counts["censored"] += 1
            continue
        counts["matured"] += 1
        receipt = first.get(identity)
        if receipt is not None and receipt.wire == generated.wire:
            counts["timely" if receipt.event_time <= due else "late"] += 1
        else:
            counts["missing" if complete else "unknown"] += 1
    counts["successRatio"] = (Fraction(counts["timely"], counts["matured"])
                              if complete and counts["matured"] else None)
    return counts


def analyze(capture, *, start, horizon, deadline):
    start, horizon, deadline = map(Fraction, (start, horizon, deadline))
    if not 0 <= start < horizon or deadline < 0:
        raise ValueError("Require 0 <= start < horizon and a nonnegative deadline")
    if not capture.origins:
        raise ValueError("Declare the source IDs that belong to the sink cohort")
    through_horizon = capture.finished_at is not None and capture.finished_at >= horizon
    sink_complete = through_horizon and capture.sink_total == len(capture.received)
    sent = {event.identity: event for event in capture.sent}
    captured_counts = Counter(event.origin for event in capture.sent)
    source_complete = (through_horizon and len(sent) == len(capture.sent)
                       and all(event.event_time == event.generation for event in capture.sent)
                       and all(capture.generated.get(origin) == captured_counts[origin]
                               for origin in capture.origins))
    first, reception_counts = first_receptions(capture, horizon)
    matching = all(identity in sent and sent[identity].wire == event.wire
                   and sent[identity].event_time <= event.event_time
                   for identity, event in first.items())
    deadline_complete = sink_complete and source_complete and matching
    origin_events = {origin: [] for origin in capture.origins}
    for event in first.values():
        origin_events[event.origin].append((event.event_time, event.generation))
    return {
        "sinkCaptureComplete": sink_complete,
        "sourceCaptureComplete": source_complete,
        "deadlineCaptureComplete": deadline_complete,
        "capturedSources": dict(captured_counts),
        "receipts": reception_counts,
        "origins": {origin: freshness(events, start, horizon) if sink_complete else None
                    for origin, events in sorted(origin_events.items())},
        "deadline": deadlines(sent, first, deadline_complete, start, horizon, deadline),
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("capture", type=argparse.FileType("r", encoding="utf-8"))
    parser.add_argument("--start", default=Fraction(0), type=Fraction, help="warm-up end in seconds")
    parser.add_argument("--horizon", required=True, type=Fraction, help="observation end in seconds")
    parser.add_argument("--deadline", required=True, type=Fraction, help="delivery deadline in seconds")
    args = parser.parse_args()
    try:
        with args.capture:
            result = analyze(read_capture(args.capture), start=args.start,
                             horizon=args.horizon, deadline=args.deadline)
    except (ValueError, csv.Error) as error:
        parser.error(str(error))
    print(json.dumps(result, indent=2, default=str))


if __name__ == "__main__":
    main()
