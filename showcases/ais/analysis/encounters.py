# SPDX-License-Identifier: LGPL-3.0-or-later
"""Reconstruct local closest approaches from synchronous AIS tracker samples."""
import argparse
from collections import defaultdict
import csv
from itertools import combinations
import math
from pathlib import Path

from measurements import read_run


def relative(a, b):
    """Project nearby vessel estimates onto a shared east/north tangent plane."""
    lat = math.radians((a.prediction_latitude + b.prediction_latitude) / 2)
    lon = math.remainder(b.prediction_longitude - a.prediction_longitude, 360)
    if abs(lat) > math.radians(80):
        raise ValueError("Polar track outside local projection domain")
    return (math.radians(lon) * 6371008.7714 * math.cos(lat),
            math.radians(b.prediction_latitude - a.prediction_latitude) * 6371008.7714)


def closest(old, current, dt, horizon):
    if not dt > 0 or not horizon > 0:
        raise ValueError("Require positive sampling and prediction intervals")
    vx, vy = ((b - a) / dt for a, b in zip(old, current))
    x, y = current
    speed2 = vx * vx + vy * vy
    t = min(horizon, max(0, -(x * vx + y * vy) / speed2)) if speed2 else 0
    return t, math.hypot(x + t * vx, y + t * vy)


def history(run, horizon=90, window=10, fix_error=5, drift=0.5):
    """Use only fresh tracker predictions and an explicit position error scenario."""
    if not all(math.isfinite(x) and x >= 0 for x in (horizon, window, fix_error, drift)) or not min(window, horizon):
        raise ValueError("Invalid uncertainty or time limits")
    groups = defaultdict(dict)
    for row in run.records["TRACK"]:
        if row.status == 1 and None not in (row.prediction_longitude, row.prediction_latitude, row.age):
            groups[row.time, row.receiver][row.source] = row
    tick = 10.0 ** run.scale
    lookback = round(window / tick)
    if not lookback:
        raise ValueError("Window below timestamp resolution")
    for (time, receiver), rows in sorted(groups.items()):
        past = groups.get((time - lookback, receiver), {})
        for a, b in combinations(sorted(rows.keys() & past.keys()), 2):
            current = relative(rows[a], rows[b])
            old = relative(past[a], past[b])
            if max(math.hypot(*current), math.hypot(*old)) > 50000:
                continue
            dt = lookback * tick
            lead, distance = closest(old, current, dt, horizon)
            # Propagate both endpoint error bounds through linear extrapolation.
            present = 2 * fix_error + drift * tick * (rows[a].age + rows[b].age)
            previous = 2 * fix_error + drift * tick * (past[a].age + past[b].age)
            radius = present + lead / dt * (present + previous)
            yield dict(time_s=time * tick, receiver=receiver, first=a, second=b, lead_s=lead,
                       separation_m=math.hypot(*current), closest_m=distance,
                       lower_at_lead_m=max(0, distance - radius), upper_at_lead_m=distance + radius)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("input", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--horizon", type=float, default=90)
    parser.add_argument("--window", type=float, default=10)
    parser.add_argument("--fix-error", type=float, default=5)
    parser.add_argument("--drift", type=float, default=0.5)
    args = parser.parse_args()
    rows = list(history(read_run(args.input), args.horizon, args.window, args.fix_error, args.drift))
    if not rows:
        parser.error("No eligible pairs with fresh samples at both endpoints")
    with args.output.open("x", newline="") as stream:
        writer = csv.DictWriter(stream, fieldnames=rows[0].keys())
        writer.writeheader()
        writer.writerows(rows)


if __name__ == "__main__":
    main()
