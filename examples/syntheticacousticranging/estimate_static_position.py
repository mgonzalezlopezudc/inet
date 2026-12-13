# SPDX-License-Identifier: LGPL-3.0-or-later

"""Estimate position within the supported synthetic static laboratory fixture."""

import math
from dataclasses import dataclass
from enum import Enum

from lab_fixture import FIXTURE_FRAME, FIXTURE_GEOMETRY
from itertools import groupby

from range_trace import MAX_TIME_NS, RangeObservation


FIXTURE_TOLERANCE_M = 0.1


class Status(Enum):
    VALID = "valid"
    INSUFFICIENT = "insufficient"
    DEGENERATE = "degenerate"
    INCONSISTENT = "inconsistent"
    INVALID_INPUT = "invalid input"
    SOLVER_FAILURE = "solver failure"


@dataclass(frozen=True)
class Estimate:
    frame_id: str
    observation_time_ns: int | None
    status: Status
    position_m: tuple[float, float, float] | None = None
    residual_m: float | None = None
    oldest_observation_time_ns: int | None = None


def _solve(usable):
    squared_origin_range = usable["origin"].value_m ** 2
    return tuple(
        (16 + squared_origin_range - usable[reference].value_m ** 2) / 8
        for reference in ("east", "south", "up")
    )


def _valid_tick(tick):
    return type(tick) is int and 0 <= tick <= MAX_TIME_NS


def evaluate_snapshot(
    observations: tuple[RangeObservation, ...],
    now_ns: int,
    max_age_ns: int,
    geometry=FIXTURE_GEOMETRY,
) -> Estimate:
    """Evaluate the latest sample per reference without updating prior state."""
    invalid = Estimate(FIXTURE_FRAME, None, Status.INVALID_INPUT)
    if not _valid_tick(now_ns) or not _valid_tick(max_age_ns) or max_age_ns == 0:
        return invalid
    latest = {}
    seen = set()
    references = dict(geometry)
    for row in observations:
        if (
            row.frame_id != FIXTURE_FRAME
            or row.reference_id not in references
            or not _valid_tick(row.time_ns)
            or row.time_ns > now_ns
            or (row.available_ns is not None and
                (not _valid_tick(row.available_ns) or row.available_ns < row.time_ns or row.available_ns > now_ns))
            or not math.isfinite(row.value_m)
            or row.value_m < 0
            or type(row.valid) is not bool
            or (not row.valid and row.value_m != 0)
        ):
            return invalid
        key = (row.reference_id, row.time_ns)
        if key in seen:
            return invalid
        seen.add(key)
        previous = latest.get(row.reference_id)
        if previous is None or row.time_ns > previous.time_ns:
            latest[row.reference_id] = row
    usable = {
        reference: row for reference, row in latest.items()
        if row.valid and now_ns - row.time_ns <= max_age_ns
    }
    observation_time = max((row.time_ns for row in usable.values()), default=None)
    oldest_observation_time = min((row.time_ns for row in usable.values()), default=None)
    if len(usable) < 4:
        return Estimate(FIXTURE_FRAME, observation_time, Status.INSUFFICIENT,
                        oldest_observation_time_ns=oldest_observation_time)
    if len(geometry) != 4 or references != dict(FIXTURE_GEOMETRY):
        return Estimate(FIXTURE_FRAME, observation_time, Status.DEGENERATE,
                        oldest_observation_time_ns=oldest_observation_time)
    failure = Estimate(FIXTURE_FRAME, observation_time, Status.SOLVER_FAILURE,
                       oldest_observation_time_ns=oldest_observation_time)
    try:
        position = _solve(usable)
        if not all(map(math.isfinite, position)):
            return failure
        residuals = [math.dist(position, point) - usable[key].value_m for key, point in geometry]
        residual = math.hypot(*residuals) / 2
    except ArithmeticError:
        return failure
    if not math.isfinite(residual):
        return failure
    if residual > FIXTURE_TOLERANCE_M:
        return Estimate(FIXTURE_FRAME, observation_time, Status.INCONSISTENT, residual_m=residual,
                        oldest_observation_time_ns=oldest_observation_time)
    return Estimate(FIXTURE_FRAME, observation_time, Status.VALID, position, residual,
                    oldest_observation_time_ns=oldest_observation_time)


def replay_estimates(observations: tuple[RangeObservation, ...], end_ns: int, max_age_ns: int):
    """Evaluate the validated trace through an inclusive simulation horizon."""
    if not _valid_tick(end_ns) or not _valid_tick(max_age_ns) or max_age_ns == 0:
        raise ValueError("the evaluation horizon and positive age limit must be representable ticks")
    if any(not _valid_tick(row.time_ns) or
           (row.available_ns is not None and
            (not _valid_tick(row.available_ns) or row.available_ns < row.time_ns)) for row in observations):
        raise ValueError("observation and availability times must be representable and ordered")
    # A range is stamped at request transmit end but becomes usable only
    # after the endpoint publishes the completed exchange.
    ordered = sorted(observations, key=lambda row: (row.available_ns if row.available_ns is not None else row.time_ns,
                                                    row.time_ns, row.reference_id))
    groups = iter((tick, tuple(rows)) for tick, rows in groupby(
        ordered, key=lambda row: row.available_ns if row.available_ns is not None else row.time_ns))
    incoming = next(groups, None)
    latest = {}
    tick = 0
    while tick <= end_ns:
        if incoming is not None and incoming[0] == tick:
            for row in incoming[1]:
                previous = latest.get(row.reference_id)
                if previous is None or row.time_ns > previous.time_ns:
                    latest[row.reference_id] = row
            incoming = next(groups, None)
        yield tick, evaluate_snapshot(tuple(latest.values()), tick, max_age_ns)

        # Form a deadline only for a sample that remains usable and whose
        # expiry is representable within the evaluation horizon.
        next_tick = incoming[0] if incoming is not None else end_ns + 1
        for row in latest.values():
            if row.valid and tick - row.time_ns <= max_age_ns < end_ns - row.time_ns:
                next_tick = min(next_tick, row.time_ns + max_age_ns + 1)
        tick = next_tick
