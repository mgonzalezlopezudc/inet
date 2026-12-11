# SPDX-License-Identifier: LGPL-3.0-or-later

"""Validate and replay immutable range observations for a static laboratory fixture."""

import csv
import io
import math
import re
from dataclasses import dataclass
from itertools import groupby
from pathlib import Path


HEADER = ("frameId", "referenceId", "timeNs", "valueM", "valid")
MAX_TIME_NS = (1 << 63) - 1
MAX_TRACE_BYTES = 1024 * 1024
MAX_TRACE_ROWS = 10000
DECIMAL = re.compile(r"[+-]?(?:[0-9]+(?:\.[0-9]*)?|\.[0-9]+)(?:[eE][+-]?[0-9]+)?")


@dataclass(frozen=True)
class RangeObservation:
    frame_id: str
    reference_id: str
    time_ns: int
    value_m: float
    valid: bool


def load_trace(path: Path, frame_id: str, reference_ids) -> tuple[RangeObservation, ...]:
    """Load and validate the entire CSV before exposing any observations."""
    references = frozenset(reference_ids)
    if not frame_id or not references or "" in references:
        raise ValueError("the frame and reference IDs must be nonempty")
    with path.open("rb") as stream:
        content = stream.read(MAX_TRACE_BYTES + 1)
    if len(content) > MAX_TRACE_BYTES:
        raise ValueError("trace exceeds file size limit")
    try:
        return _parse_trace(content.decode("utf-8"), frame_id, references)
    except (UnicodeError, csv.Error) as error:
        raise ValueError("trace is not valid UTF-8 CSV") from error


def _parse_trace(content, frame_id, references):
    reader = csv.reader(io.StringIO(content, newline=""), strict=True)
    if tuple(next(reader, ())) != HEADER:
        raise ValueError("invalid range trace header")
    observations = []
    latest = {}
    for row_number, row in enumerate(reader, 2):
        if len(observations) == MAX_TRACE_ROWS:
            raise ValueError("trace exceeds row limit")
        try:
            frame, reference, time, value, valid = row
            if frame != frame_id or reference not in references:
                raise ValueError("unknown frame or reference ID")
            if not re.fullmatch(r"[0-9]{1,19}", time) or int(time) > MAX_TIME_NS:
                raise ValueError("timeNs is not a representable nonnegative tick")
            tick = int(time)
            if tick <= latest.get(reference, -1):
                raise ValueError("timeNs must increase strictly per reference")
            if not DECIMAL.fullmatch(value):
                raise ValueError("valueM is not a finite nonnegative decimal")
            distance = float(value)
            if not math.isfinite(distance) or distance < 0:
                raise ValueError("valueM is not a finite nonnegative decimal")
            # A nonzero decimal that underflows is neither an exact placeholder
            # nor a representable positive distance.
            significand = value.lower().partition("e")[0]
            if distance == 0 and any(digit in "123456789" for digit in significand):
                raise ValueError("valueM underflows the measurement representation")
            if valid not in ("0", "1") or (valid == "0" and distance != 0):
                raise ValueError("invalid validity flag or unavailable measurement")
        except ValueError as error:
            raise ValueError(f"range trace row {row_number} has invalid data ({error})") from error
        latest[reference] = tick
        observations.append(RangeObservation(frame, reference, tick, distance or 0.0, valid == "1"))
    return tuple(sorted(observations, key=lambda row: (row.time_ns, row.reference_id)))


def replay_ticks(observations: tuple[RangeObservation, ...]):
    """Yield the validated observations in complete, timestamp-ordered groups."""
    for tick, rows in groupby(observations, key=lambda row: row.time_ns):
        yield tick, tuple(rows)
