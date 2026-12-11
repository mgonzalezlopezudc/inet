#!/usr/bin/env python3
#
# SPDX-License-Identifier: LGPL-3.0-or-later
#

"""Generate a local track from prescribed current and through-water velocity."""

import argparse
import csv
import json
import math
import os
import tempfile
from pathlib import Path

from prepare_bathymetry import BathymetryGrid
from prepare_underwater_track import decimal_value, prepare


CURRENT_FIELDS = ["vx_mps", "vy_mps", "vz_mps"]
THROUGH_WATER_FIELDS = ["water_vx_mps", "water_vy_mps", "water_vz_mps"]


def generate(current_file, initial):
    x, y, depth = initial
    if not all(map(math.isfinite, initial)) or depth < 0:
        raise ValueError("the initial position must be finite with nonnegative depth")
    points = []
    with Path(current_file).open(newline="", encoding="utf-8") as source:
        reader = csv.DictReader(source)
        base_fields = ["time_s", *CURRENT_FIELDS]
        if reader.fieldnames == base_fields:
            has_through_water_velocity = False
        elif reader.fieldnames == base_fields + THROUGH_WATER_FIELDS:
            has_through_water_velocity = True
        else:
            raise ValueError("expected time and current components, optionally followed by all through-water components")
        previous_time = None
        previous_velocity = None
        for row in reader:
            if None in row or any(value is None for value in row.values()):
                raise ValueError("every row must match the velocity header")
            time = decimal_value(row["time_s"], "time_s")
            velocity = [float(decimal_value(row[name], name)) for name in CURRENT_FIELDS]
            if has_through_water_velocity:
                through_water = [float(decimal_value(row[name], name)) for name in THROUGH_WATER_FIELDS]
                velocity = [current + own for current, own in zip(velocity, through_water)]
            if not all(map(math.isfinite, velocity)):
                raise ValueError("ground velocity must be finite")
            if previous_time is None:
                if time != 0:
                    raise ValueError("the first current time must be zero")
            else:
                if time <= previous_time:
                    raise ValueError("current times must be strictly increasing")
                duration = float(time - previous_time)
                x += previous_velocity[0] * duration
                y += previous_velocity[1] * duration
                depth -= previous_velocity[2] * duration
                if not all(map(math.isfinite, (x, y, depth))) or depth < 0:
                    raise ValueError("current integration gives an invalid position")
            points.append((str(time), x, y, depth))
            previous_time, previous_velocity = time, velocity
    if len(points) < 2:
        raise ValueError("a current track needs at least two timestamps")
    return points


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--currents", type=Path, required=True)
    parser.add_argument("--metadata", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--initial", type=float, nargs=3, metavar=("X", "Y", "DEPTH"), required=True)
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
        points = generate(args.currents, args.initial)
        args.output.parent.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=args.output.parent) as directory:
            staged = Path(directory) / "track.csv"
            with staged.open("w", newline="", encoding="utf-8") as output:
                writer = csv.writer(output, lineterminator="\n")
                writer.writerow(("time_s", "x_m", "y_m", "depth_m"))
                writer.writerows(points)
            prepare(staged, metadata, args.runtime_scale_exponent, grid, args.clearance)
            os.replace(staged, args.output)
    except (OSError, ValueError, json.JSONDecodeError, OverflowError) as error:
        parser.exit(2, f"generate_drift_track: {error}\n")


if __name__ == "__main__":
    main()
