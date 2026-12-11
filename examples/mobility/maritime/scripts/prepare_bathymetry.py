#!/usr/bin/env python3
#
# SPDX-License-Identifier: LGPL-3.0-or-later
#

"""Validate and publish a normalized local bathymetry grid."""

import argparse
import csv
import json
import math
import re
import tempfile
from pathlib import Path

from prepare_geo_map import publish_files


class BathymetryGrid:
    """Pixel-centred grid with half-open cell bounds in east/south metres."""

    def __init__(self, manifest, rows, expected_frame=None):
        if not isinstance(manifest, dict):
            raise ValueError("the grid manifest must be an object")
        self.manifest = manifest
        self.frame_id = self._text(manifest, "frameId")
        if expected_frame is not None and self.frame_id != expected_frame:
            raise ValueError("the bathymetry and scene frame IDs differ")
        self.origin_x = self._number(manifest, "originX")
        self.origin_y = self._number(manifest, "originY")
        self.dx = self._number(manifest, "dx")
        self.dy = self._number(manifest, "dy")
        self.surface_z = self._number(manifest, "surfaceZ")
        if self.dx <= 0 or self.dy <= 0:
            raise ValueError("grid spacing must be positive")
        self.nx = self._dimension(manifest, "nx")
        self.ny = self._dimension(manifest, "ny")
        self.nodata = self._text(manifest, "nodata")
        if self.nodata != self.nodata.strip():
            raise ValueError("the nodata marker must not have surrounding whitespace")
        if self.nodata.lower() == "land":
            raise ValueError("nodata and land markers must differ")
        self._text(manifest, "verticalDatum")
        source = manifest.get("source")
        if not isinstance(source, dict):
            raise ValueError("the grid source must be an object")
        for field in ("dataset", "version", "license", "preprocessing"):
            self._text(source, field)
        if not re.fullmatch(r"[a-fA-F0-9]{64}", self._text(source, "sha256")):
            raise ValueError("the source sha256 must contain 64 hexadecimal digits")
        if len(rows) != self.ny or any(len(row) != self.nx for row in rows):
            raise ValueError("grid dimensions do not match the CSV rows")
        self.cells = [self._parse_row(row) for row in rows]
        self.min_x = self.origin_x - self.dx / 2
        self.min_y = self.origin_y - self.dy / 2
        self.max_x = self.origin_x + (self.nx - 0.5) * self.dx
        self.max_y = self.origin_y + (self.ny - 0.5) * self.dy
        if not all(map(math.isfinite, (self.min_x, self.min_y, self.max_x, self.max_y))):
            raise ValueError("grid bounds must be finite")
        if self.min_x >= self.max_x or self.min_y >= self.max_y:
            raise ValueError("grid spacing is too small for the coordinate magnitudes")

    @staticmethod
    def _text(mapping, key):
        value = mapping.get(key)
        if not isinstance(value, str) or not value.strip():
            raise ValueError(f"{key} must be a nonempty string")
        return value

    @staticmethod
    def _number(mapping, key):
        value = mapping.get(key)
        if isinstance(value, bool) or not isinstance(value, (int, float)) or not math.isfinite(value):
            raise ValueError(f"{key} must be a finite number")
        return float(value)

    @staticmethod
    def _dimension(mapping, key):
        value = mapping.get(key)
        if isinstance(value, bool) or not isinstance(value, int) or value <= 0:
            raise ValueError(f"{key} must be a positive integer")
        return value

    def _parse_row(self, row):
        cells = []
        for text in row:
            text = text.strip()
            if text == self.nodata:
                cells.append(("nodata", None))
            elif text.lower() == "land":
                cells.append(("land", None))
            else:
                try:
                    depth = float(text)
                except ValueError as exc:
                    raise ValueError(f"invalid bathymetry value {text!r}") from exc
                if not math.isfinite(depth) or depth <= 0:
                    raise ValueError("wet-cell depths must be finite and positive")
                cells.append(("wet", depth))
        return cells

    @classmethod
    def load(cls, manifest_path, depth_path, expected_frame=None):
        with Path(manifest_path).open(encoding="utf-8") as source:
            manifest = json.load(source)
        with Path(depth_path).open(newline="", encoding="utf-8") as source:
            rows = list(csv.reader(source))
        return cls(manifest, rows, expected_frame)

    def lookup(self, x, y):
        if not math.isfinite(x) or not math.isfinite(y):
            raise ValueError("lookup coordinates must be finite")
        if not (self.min_x <= x < self.max_x and self.min_y <= y < self.max_y):
            return "outside", None
        # A value below the upper bound can round to the cell count when the
        # offset is divided by the spacing.
        column = min(self.nx - 1, math.floor((x - self.min_x) / self.dx))
        row = min(self.ny - 1, math.floor((y - self.min_y) / self.dy))
        return self.cells[row][column]

    def validate_position(self, x, y, depth, clearance=0):
        if not math.isfinite(depth) or depth < 0:
            raise ValueError("depth must be finite and nonnegative")
        if not math.isfinite(clearance) or clearance < 0:
            raise ValueError("clearance must be finite and nonnegative")
        kind, bottom = self.lookup(x, y)
        if kind != "wet":
            raise ValueError(f"position is in a {kind} cell")
        if depth > bottom - clearance:
            raise ValueError("position is below the available water column")

    def validate_segment(self, start, end, clearance=0):
        """Validate all cells crossed by a linear (x, y, depth) segment."""
        self.validate_position(*start, clearance)
        self.validate_position(*end, clearance)
        x0, y0, d0 = start
        x1, y1, d1 = end
        change_x, change_y, change_d = x1 - x0, y1 - y0, d1 - d0
        if not all(map(math.isfinite, (change_x, change_y, change_d))):
            raise ValueError("segment differences must be finite")
        events = {0.0, 1.0}
        for origin, spacing, count, value, change in (
            (self.min_x, self.dx, self.nx, x0, change_x),
            (self.min_y, self.dy, self.ny, y0, change_y),
        ):
            if change != 0:
                for index in range(count + 1):
                    fraction = (origin + index * spacing - value) / change
                    if 0 < fraction < 1:
                        events.add(fraction)
        fractions = sorted(events)
        for fraction in fractions[1:-1]:
            self.validate_position(x0 + change_x * fraction,
                                   y0 + change_y * fraction,
                                   d0 + change_d * fraction, clearance)
        for first, last in zip(fractions, fractions[1:]):
            middle = (first + last) / 2
            x = x0 + change_x * middle
            y = y0 + change_y * middle
            # Depth is linear, so its maximum on this cell interval is at
            # one of the interval endpoints.
            depth = max(d0 + change_d * first, d0 + change_d * last)
            self.validate_position(x, y, depth, clearance)

    def write(self, output_directory):
        output_directory = Path(output_directory)
        output_directory.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=output_directory) as directory:
            stage = Path(directory)
            manifest_path = stage / "manifest.json"
            csv_path = stage / "depth.csv"
            manifest_path.write_text(json.dumps(self.manifest, indent=2) + "\n", encoding="utf-8")
            with csv_path.open("w", newline="", encoding="utf-8") as output:
                writer = csv.writer(output, lineterminator="\n")
                for row in self.cells:
                    writer.writerow([depth if kind == "wet" else self.nodata if kind == "nodata" else "land"
                                     for kind, depth in row])
            publish_files({output_directory / "manifest.json": manifest_path,
                           output_directory / "depth.csv": csv_path})


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--manifest", type=Path, required=True)
    parser.add_argument("--depth-csv", type=Path, required=True)
    parser.add_argument("--output-dir", type=Path, required=True)
    parser.add_argument("--frame-id")
    args = parser.parse_args(argv)
    try:
        grid = BathymetryGrid.load(args.manifest, args.depth_csv, args.frame_id)
        grid.write(args.output_dir)
    except (OSError, ValueError, json.JSONDecodeError) as error:
        parser.exit(2, f"prepare_bathymetry: {error}\n")


if __name__ == "__main__":
    main()
