#!/usr/bin/env python3
"""Convert selected SUMO rectangles into INET physical environment objects."""

import argparse
import math
from pathlib import Path
import xml.etree.ElementTree as ET


def get_rectangle(polygon, cartesian):
    marker = polygon.get("geo")
    if marker not in ("false", "0") and not (marker is None and cartesian):
        raise ValueError("the footprint must use SUMO network Cartesian coordinates")

    points = []
    for token in polygon.get("shape", "").split():
        try:
            x, y = map(float, token.split(","))
        except ValueError as error:
            raise ValueError(f"invalid vertex {token!r}") from error
        if not math.isfinite(x) or not math.isfinite(y):
            raise ValueError(f"nonfinite vertex {token!r}")
        points.append((x, y))
    if len(points) > 1 and points[0] == points[-1]:
        points.pop()

    if len(points) != 4 or len(set(points)) != 4:
        raise ValueError("expected four distinct rectangle corners")
    xs, ys = zip(*points)
    if len(set(xs)) != 2 or len(set(ys)) != 2:
        raise ValueError("expected an axis-aligned rectangle")
    for (x1, y1), (x2, y2) in zip(points, points[1:] + points[:1]):
        if x1 != x2 and y1 != y2:
            raise ValueError("expected consecutive corners along the rectangle perimeter")

    width = max(xs) - min(xs)
    depth = max(ys) - min(ys)
    if not math.isfinite(width) or not math.isfinite(depth):
        raise ValueError("rectangle dimensions must be finite")
    return min(xs), min(ys), width, depth


def convert(root, footprint_ids, height, material, cartesian=False):
    if not math.isfinite(height) or height <= 0:
        raise ValueError("building height must be finite and positive")
    if not material.strip():
        raise ValueError("select an INET material")
    if len(set(footprint_ids)) != len(footprint_ids):
        raise ValueError("select each footprint ID once")

    environment = ET.Element("environment")
    for footprint_id in footprint_ids:
        polygons = [polygon for polygon in root.iter("poly") if polygon.get("id") == footprint_id]
        if len(polygons) != 1:
            raise ValueError(f"expected exactly one footprint {footprint_id!r}, found {len(polygons)}")
        try:
            x, y, width, depth = get_rectangle(polygons[0], cartesian)
        except ValueError as error:
            raise ValueError(f"footprint {footprint_id!r}: {error}") from error
        ET.SubElement(environment, "object", {
            "name": footprint_id,
            "position": f"min {x:.17g} {y:.17g} 0",
            "shape": f"cuboid {width:.17g} {depth:.17g} {height:.17g}",
            "material": material,
        })
    ET.indent(environment)
    return ET.ElementTree(environment)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("footprints", type=Path)
    parser.add_argument("environment", type=Path)
    parser.add_argument("--id", dest="footprint_ids", action="append", required=True)
    parser.add_argument("--height", type=float, required=True, help="Positive building height in metres")
    parser.add_argument("--material", required=True, help="INET material name")
    parser.add_argument("--cartesian", action="store_true", help="Declare unmarked footprints to be in SUMO network coordinates")
    args = parser.parse_args()
    try:
        result = convert(ET.parse(args.footprints).getroot(), args.footprint_ids, args.height, args.material, args.cartesian)
        args.environment.write_bytes(ET.tostring(result.getroot(), encoding="utf-8", xml_declaration=True) + b"\n")
    except (OSError, ValueError, ET.ParseError) as error:
        parser.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()
