#!/usr/bin/env python3
#
# SPDX-License-Identifier: LGPL-3.0-or-later
#

"""Prepare a local depth track for BonnMotion playback."""

import argparse
import csv
import json
import math
import os
import tempfile
from decimal import Decimal, InvalidOperation, ROUND_HALF_EVEN, localcontext
from pathlib import Path

from prepare_bathymetry import BathymetryGrid

MAX_SIMTIME_DOUBLE = 9.22337203685e18


def decimal_value(value, name):
    try:
        result = Decimal(value)
    except (InvalidOperation, ValueError, TypeError) as error:
        raise ValueError(f"{name} must be a finite decimal") from error
    if not result.is_finite():
        raise ValueError(f"{name} must be a finite decimal")
    return result


def scale_exponent(value, name):
    if isinstance(value, bool) or not isinstance(value, int) or not -18 <= value <= 0:
        raise ValueError(f"{name} must be an integer from -18 to 0")
    return value


def tick_text(ticks, exponent):
    if exponent == 0:
        return str(ticks)
    denominator = 10 ** -exponent
    whole, fraction = divmod(ticks, denominator)
    return f"{whole}.{fraction:0{-exponent}d}"


def prepare(input_path, metadata, runtime_exponent, grid=None, clearance=0):
    if not isinstance(metadata, dict):
        raise ValueError("track metadata must be an object")
    exponent = scale_exponent(metadata.get("simulationTimeScaleExponent"),
                              "simulationTimeScaleExponent")
    runtime_exponent = scale_exponent(runtime_exponent, "runtime simulation scale exponent")
    frame = metadata.get("frameId")
    if not isinstance(frame, str) or not frame.strip():
        raise ValueError("frameId must be a nonempty string")
    if grid is not None and frame != grid.frame_id:
        raise ValueError("the track and bathymetry frame IDs differ")
    start = decimal_value(metadata.get("startTime_s", "0"), "startTime_s")
    surface = decimal_value(metadata.get("surfaceZ", 0), "surfaceZ")
    if start < 0:
        raise ValueError("startTime_s must be nonnegative")
    if not math.isfinite(float(surface)):
        raise ValueError("surfaceZ is outside the finite coordinate range")
    extent = metadata.get("extentM")
    if not isinstance(extent, dict) or set(extent) != {"minX", "maxX", "minY", "maxY"}:
        raise ValueError("extentM must contain minX, maxX, minY and maxY")
    bounds = [float(decimal_value(extent[name], name)) for name in ("minX", "maxX", "minY", "maxY")]
    if not all(map(math.isfinite, bounds)) or bounds[0] >= bounds[1] or bounds[2] >= bounds[3]:
        raise ValueError("extentM must contain finite increasing bounds")
    if grid is not None and float(surface) != grid.surface_z:
        raise ValueError("track and bathymetry surfaceZ values differ")
    if not math.isfinite(clearance) or clearance < 0:
        raise ValueError("clearance must be finite and nonnegative")

    waypoints = []
    first_time = None
    with Path(input_path).open(newline="", encoding="utf-8") as source:
        reader = csv.DictReader(source)
        if reader.fieldnames != ["time_s", "x_m", "y_m", "depth_m"]:
            raise ValueError("track header must be time_s,x_m,y_m,depth_m")
        previous_time = None
        previous_tick = None
        with localcontext() as context:
            context.prec = 80
            for row in reader:
                if None in row or any(value is None for value in row.values()):
                    raise ValueError("every track row must contain four fields")
                time = decimal_value(row["time_s"], "time_s")
                if time < 0 or (previous_time is not None and time <= previous_time):
                    raise ValueError("track times must be nonnegative and strictly increasing")
                if first_time is None:
                    first_time = time
                values = [float(decimal_value(row[name], name)) for name in ("x_m", "y_m", "depth_m")]
                if not all(map(math.isfinite, values)) or values[2] < 0:
                    raise ValueError("coordinates must be finite and depth nonnegative")
                x, y, depth = values
                if not (bounds[0] <= x <= bounds[1] and bounds[2] <= y <= bounds[3]):
                    raise ValueError("track point is outside extentM")
                tick = int(((start + time) * (Decimal(10) ** -exponent)).to_integral_value(rounding=ROUND_HALF_EVEN))
                if tick < 0 or (previous_tick is not None and tick <= previous_tick):
                    raise ValueError("track timestamps collapse at the declared resolution")
                if grid is not None:
                    if waypoints:
                        grid.validate_segment(waypoints[-1][1:], (x, y, depth), clearance)
                    else:
                        grid.validate_position(x, y, depth, clearance)
                waypoints.append((tick, x, y, depth))
                previous_time, previous_tick = time, tick
    if not waypoints:
        raise ValueError("track must contain at least one row")
    if first_time != 0:
        raise ValueError("the first relative track time must be zero")

    if waypoints[0][0] != 0:
        waypoints.insert(0, (0, *waypoints[0][1:]))
    preflight(waypoints, exponent, runtime_exponent)
    surface_float = float(surface)
    result = []
    for ticks, x, y, depth in waypoints:
        z = surface_float - depth
        if not math.isfinite(z):
            raise ValueError("depth conversion is outside the finite coordinate range")
        result.extend((tick_text(ticks, exponent), repr(x), repr(y), repr(z)))
    return " ".join(result) + "\n"


def preflight(waypoints, exponent, runtime_exponent):
    runtime_ticks = []
    loaded_times = []
    for ticks, _, _, _ in waypoints:
        seconds = Decimal(ticks) * (Decimal(10) ** exponent)
        exact_runtime = seconds * (Decimal(10) ** -runtime_exponent)
        if exact_runtime != exact_runtime.to_integral_value():
            raise ValueError("a timestamp is not representable at the runtime resolution")
        expected = int(exact_runtime)
        loaded = float(tick_text(ticks, exponent))
        scaled = loaded * float(10 ** -runtime_exponent)
        if not math.isfinite(scaled) or scaled > MAX_SIMTIME_DOUBLE:
            raise ValueError("a timestamp exceeds the runtime SimTime range")
        actual = math.floor(scaled + 0.5)
        if actual != expected or (runtime_ticks and actual <= runtime_ticks[-1]):
            raise ValueError("the BonnMotion loader changes or collapses a timestamp")
        runtime_ticks.append(actual)
        loaded_times.append(loaded)

    model_maximum = 0.0
    runtime_maximum = 0.0
    inverse_scale = 1.0 / float(10 ** -runtime_exponent)
    for index in range(1, len(waypoints)):
        first, second = waypoints[index - 1], waypoints[index]
        distance = math.sqrt(sum((second[axis] - first[axis]) ** 2 for axis in (1, 2, 3)))
        loaded_duration = loaded_times[index] - loaded_times[index - 1]
        runtime_duration = (runtime_ticks[index] - runtime_ticks[index - 1]) * inverse_scale
        if not math.isfinite(distance) or loaded_duration <= 0 or runtime_duration <= 0:
            raise ValueError("track segment distance and duration must be finite")
        model_speed = distance / loaded_duration
        runtime_speed = distance / runtime_duration
        if not math.isfinite(model_speed) or not math.isfinite(runtime_speed):
            raise ValueError("track segment speed must be finite")
        model_maximum = max(model_maximum, model_speed)
        runtime_maximum = max(runtime_maximum, runtime_speed)
    if model_maximum < runtime_maximum:
        raise ValueError("the BonnMotion maximum speed underreports the runtime segment speed")


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--input", type=Path, required=True)
    parser.add_argument("--metadata", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--runtime-scale-exponent", type=int, required=True)
    parser.add_argument("--bathymetry-manifest", type=Path)
    parser.add_argument("--bathymetry-csv", type=Path)
    parser.add_argument("--clearance", type=float, default=0)
    args = parser.parse_args(argv)
    try:
        if bool(args.bathymetry_manifest) != bool(args.bathymetry_csv):
            raise ValueError("both bathymetry manifest and CSV are required")
        with args.metadata.open(encoding="utf-8") as source:
            metadata = json.load(source)
        grid = (BathymetryGrid.load(args.bathymetry_manifest, args.bathymetry_csv)
                if args.bathymetry_manifest else None)
        trace = prepare(args.input, metadata, args.runtime_scale_exponent, grid, args.clearance)
        args.output.parent.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=args.output.parent) as directory:
            staged = Path(directory) / "track.trace"
            staged.write_text(trace, encoding="utf-8")
            os.replace(staged, args.output)
    except (OSError, ValueError, json.JSONDecodeError, OverflowError) as error:
        parser.exit(2, f"prepare_underwater_track: {error}\n")


if __name__ == "__main__":
    main()
