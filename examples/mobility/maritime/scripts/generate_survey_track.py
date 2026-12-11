#!/usr/bin/env python3
#
# SPDX-License-Identifier: LGPL-3.0-or-later
#

"""Generate a BonnMotion track for a prescribed civilian underwater survey."""

import argparse
import csv
import json
import math
import os
import tempfile
from decimal import Decimal, DecimalException, ROUND_HALF_EVEN, localcontext
from pathlib import Path

from prepare_bathymetry import BathymetryGrid
from prepare_underwater_track import decimal_value, prepare, scale_exponent, tick_text

MAX_WAYPOINT_VISITS = 10000


def read_waypoints(path):
    with path.open(newline="", encoding="utf-8") as source:
        reader = csv.reader(source)
        if next(reader, None) != ["x_m", "y_m", "depth_m", "dwell_s"]:
            raise ValueError("waypoint header must be x_m,y_m,depth_m,dwell_s")
        waypoints = []
        for row in reader:
            if len(row) != 4 or len(waypoints) == MAX_WAYPOINT_VISITS:
                raise ValueError("invalid row width or too many waypoints")
            x, y, depth, dwell = (decimal_value(value, name) for value, name in
                                  zip(row, ("x_m", "y_m", "depth_m", "dwell_s")))
            if depth < 0 or dwell < 0:
                raise ValueError("depth and dwell must be nonnegative")
            if not all(math.isfinite(float(value)) for value in (x, y, depth)):
                raise ValueError("waypoints must fit finite playback coordinates")
            waypoints.append(((x, y, depth), dwell))
        if not waypoints:
            raise ValueError("survey requires at least one waypoint")
        return waypoints


def survey_knots(waypoints, speed, repeats, exponent):
    if speed <= 0 or repeats < 1 or len(waypoints) * repeats > MAX_WAYPOINT_VISITS:
        raise ValueError("require positive speed and 1 to 10000 waypoint visits")
    knots = [(0, waypoints[0][0])]
    with localcontext() as context:
        context.prec = 80
        ticks_per_second = Decimal(10) ** -exponent
        elapsed = Decimal(0)

        def append_phase(duration, point):
            nonlocal elapsed
            elapsed += duration
            tick = (elapsed * ticks_per_second).to_integral_value(rounding=ROUND_HALF_EVEN)
            if tick > 2**63 - 1:
                raise ValueError("survey duration exceeds the timestamp range")
            if tick <= knots[-1][0]:
                raise ValueError("a positive survey phase collapses at the track resolution")
            knots.append((int(tick), point))

        previous = waypoints[0][0]
        for _ in range(repeats):
            for point, dwell in waypoints:
                if point != previous:
                    distance = sum((end - start)**2 for start, end in zip(previous, point)).sqrt()
                    append_phase(distance / speed, point)
                if dwell > 0:
                    append_phase(dwell, point)
                previous = point
    return knots


def prepare_survey(waypoints, metadata, runtime_exponent, grid, clearance, speed, repeats, staging):
    exponent = scale_exponent(metadata.get("simulationTimeScaleExponent"), "track scale exponent")
    start = decimal_value(metadata.get("startTime_s", 0), "startTime_s")
    with localcontext() as context:
        context.prec = max(80, len(start.as_tuple().digits))
        start_tick = start.scaleb(-exponent)
        if start_tick != start_tick.to_integral_value():
            raise ValueError("the survey start must be an exact track tick")
    knots = survey_knots(waypoints, speed, repeats, exponent)
    input_path = staging / "depth-track.csv"
    with input_path.open("w", newline="", encoding="utf-8") as output:
        writer = csv.writer(output)
        writer.writerow(("time_s", "x_m", "y_m", "depth_m"))
        for tick, point in knots:
            writer.writerow((tick_text(tick, exponent), *point))
    trace = prepare(input_path, metadata, runtime_exponent, grid, clearance)
    fields = trace.split()
    playback_points = [tuple(map(float, fields[i + 1:i + 4])) for i in range(0, len(fields), 4)]
    playback_ticks = [int(Decimal(fields[i]).scaleb(-exponent))
                      for i in range(0, len(fields), 4)]
    segments = []
    initial_hold = len(playback_points) - len(knots)
    for i in range(1, len(playback_points)):
        duration_ticks = playback_ticks[i] - playback_ticks[i - 1]
        distance = math.dist(playback_points[i - 1], playback_points[i])
        knot = i - initial_hold
        if knot > 0 and distance == 0 and knots[knot - 1][1] != knots[knot][1]:
            raise ValueError("a moving survey leg collapses in playback coordinates")
        segments.append({"endTick": playback_ticks[i],
                         "effectiveSpeedMps": distance / (duration_ticks * 10.0**exponent)})
    return trace, {"frameId": metadata["frameId"], "simulationTimeScaleExponent": exponent,
                   "segments": segments}


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--waypoints", required=True, type=Path)
    parser.add_argument("--metadata", required=True, type=Path)
    parser.add_argument("--bathymetry-manifest", required=True, type=Path)
    parser.add_argument("--bathymetry-csv", required=True, type=Path)
    parser.add_argument("--clearance", required=True, type=float)
    parser.add_argument("--speed-mps", required=True)
    parser.add_argument("--repeats", type=int, default=1)
    parser.add_argument("--runtime-scale-exponent", required=True, type=int)
    parser.add_argument("--output", required=True, type=Path)
    args = parser.parse_args(argv)
    try:
        waypoints = read_waypoints(args.waypoints)
        metadata = json.loads(args.metadata.read_text(encoding="utf-8"))
        if not isinstance(metadata, dict):
            raise ValueError("track metadata must be an object")
        grid = BathymetryGrid.load(args.bathymetry_manifest, args.bathymetry_csv)
        speed = decimal_value(args.speed_mps, "speed")
        args.output.parent.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=args.output.parent) as directory:
            staging = Path(directory)
            trace, report = prepare_survey(waypoints, metadata, args.runtime_scale_exponent,
                                           grid, args.clearance, speed, args.repeats, staging)
            report_text = json.dumps(report, allow_nan=False)
            staged_trace = staging / "survey.trace"
            staged_trace.write_text(trace, encoding="utf-8")
            os.replace(staged_trace, args.output)
        print(report_text)
    except (OSError, ValueError, DecimalException, OverflowError) as error:
        parser.exit(2, f"generate_survey_track: {error}\n")


if __name__ == "__main__":
    main()
