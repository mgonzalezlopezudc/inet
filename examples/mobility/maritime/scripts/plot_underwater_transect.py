#!/usr/bin/env python3
#
# SPDX-License-Identifier: LGPL-3.0-or-later
#

"""Draw a local bathymetry cross-section using prepared coordinates."""

import argparse
import csv
import math
import os
import tempfile
from pathlib import Path

from prepare_bathymetry import BathymetryGrid


def sample_transect(grid, start, end, samples):
    if samples < 2:
        raise ValueError("the transect needs at least two samples")
    if not all(map(math.isfinite, (*start, *end))):
        raise ValueError("transect coordinates must be finite")
    dx, dy = end[0] - start[0], end[1] - start[1]
    length = math.hypot(dx, dy)
    if not math.isfinite(length) or length <= 0:
        raise ValueError("transect length must be finite and positive")
    result = []
    for index in range(samples):
        fraction = index / (samples - 1)
        kind, depth = grid.lookup(start[0] + fraction * dx, start[1] + fraction * dy)
        result.append((fraction * length, kind, depth))
    return result


def project_track(track_path, start, end, tolerance):
    dx, dy = end[0] - start[0], end[1] - start[1]
    length = math.hypot(dx, dy)
    if not math.isfinite(length) or length <= 0 or not math.isfinite(tolerance) or tolerance < 0:
        raise ValueError("transect length and tolerance are invalid")
    points = []
    with Path(track_path).open(newline="", encoding="utf-8") as source:
        reader = csv.DictReader(source)
        if reader.fieldnames != ["time_s", "x_m", "y_m", "depth_m"]:
            raise ValueError("track header must be time_s,x_m,y_m,depth_m")
        for row in reader:
            x, y, depth = (float(row[field]) for field in ("x_m", "y_m", "depth_m"))
            if not all(map(math.isfinite, (x, y, depth))) or depth < 0:
                raise ValueError("track points must be finite with nonnegative depth")
            along = ((x - start[0]) * dx + (y - start[1]) * dy) / length
            cross = abs((x - start[0]) * dy - (y - start[1]) * dx) / length
            if 0 <= along <= length and cross <= tolerance:
                points.append((along, depth))
    return points


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--manifest", type=Path, required=True)
    parser.add_argument("--depth-csv", type=Path, required=True)
    parser.add_argument("--start", type=float, nargs=2, required=True, metavar=("X", "Y"))
    parser.add_argument("--end", type=float, nargs=2, required=True, metavar=("X", "Y"))
    parser.add_argument("--samples", type=int, default=201)
    parser.add_argument("--track", type=Path)
    parser.add_argument("--track-tolerance", type=float, default=0.01)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args(argv)
    try:
        grid = BathymetryGrid.load(args.manifest, args.depth_csv)
        samples = sample_transect(grid, args.start, args.end, args.samples)
        track = project_track(args.track, args.start, args.end, args.track_tolerance) if args.track else []
        import matplotlib
        matplotlib.use("Agg")
        import matplotlib.pyplot as plt
        figure, axis = plt.subplots(figsize=(8, 4))
        axis.step([row[0] for row in samples],
                  [row[2] if row[1] == "wet" else math.nan for row in samples],
                  where="mid", label="Bottom")
        if track:
            axis.plot([point[0] for point in track], [point[1] for point in track], "o-", label="Track")
        axis.axhline(0, color="tab:blue", linewidth=1)
        axis.set(xlabel="Distance along transect (m)", ylabel="Depth below surface (m)")
        axis.invert_yaxis()
        axis.legend()
        figure.tight_layout()
        args.output.parent.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=args.output.parent) as directory:
            staged = Path(directory) / args.output.name
            figure.savefig(staged)
            os.replace(staged, args.output)
        plt.close(figure)
    except (OSError, ValueError, ImportError) as error:
        parser.exit(2, f"plot_underwater_transect: {error}\n")


if __name__ == "__main__":
    main()
