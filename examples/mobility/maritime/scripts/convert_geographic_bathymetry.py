#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later

"""Resample a local EPSG:4326 elevation crop into an east/south depth grid."""

import argparse
import csv
import hashlib
import json
import math
import tempfile
from pathlib import Path

from prepare_bathymetry import BathymetryGrid
from prepare_geo_map import publish_files


def local_to_geographic(transform, east, north, altitude):
    from pyproj.enums import TransformDirection

    e, n = east, north
    # Invert x/y on the constant ellipsoidal-height surface, not on the
    # tangent plane: its inverse has a different height.
    for _ in range(5):
        longitude, latitude, _ = transform.transform(e, n, 0, direction=TransformDirection.INVERSE)
        actual_e, actual_n, _ = transform.transform(longitude, latitude, altitude)
        e += east-actual_e
        n += north-actual_n
    if math.hypot(east-actual_e, north-actual_n) > 1e-6:
        raise ValueError("horizontal inversion did not converge")
    return longitude, latitude


def convert(source_path, config):
    # Optional dependencies are used only during offline preparation.
    import pyproj
    import rasterio

    source = config["source"]
    digest = hashlib.sha256(source_path.read_bytes()).hexdigest()
    if digest != source["sha256"]:
        raise ValueError("source raster SHA-256 does not match the manifest")
    anchor = config["anchor"]
    lat, lon, alt = (float(anchor[key]) for key in
                     ("latitudeDeg", "longitudeDeg", "ellipsoidalAltitudeM"))
    x0, y0, dx, dy = (float(config[key]) for key in ("originX", "originY", "dx", "dy"))
    nx, ny = config["nx"], config["ny"]
    surface, reference = float(config["surfaceZ"]), float(config["sourceSurfaceElevationM"])
    if (not all(map(math.isfinite, (lat, lon, alt, x0, y0, dx, dy, surface, reference)))
            or not -90 < lat < 90 or not -180 <= lon <= 180 or dx <= 0 or dy <= 0
            or type(nx) is not int or type(ny) is not int or not 1 <= nx <= 10000
            or not 1 <= ny <= 10000 or nx * ny > 1000000):
        raise ValueError("invalid anchor or grid geometry")
    if not config.get("verticalDatum") or not config.get("verticalConversion"):
        raise ValueError("source datum and source-to-surface conversion are required")
    # This limit follows the independently checked 2 km tangent-plane extent.
    if max(math.hypot(x, y) for x in (x0-dx/2, x0+(nx-.5)*dx)
           for y in (y0-dy/2, y0+(ny-.5)*dy)) > 2000:
        raise ValueError("grid exceeds the verified 2 km horizontal extent")
    pipeline = ("+proj=pipeline +step +proj=unitconvert +xy_in=deg +xy_out=rad "
                "+step +proj=cart +ellps=WGS84 +step +proj=topocentric +ellps=WGS84 "
                f"+lat_0={lat} +lon_0={lon} +h_0={alt}")
    transform = pyproj.Transformer.from_pipeline(pipeline)
    rows = []
    with rasterio.open(source_path) as raster:
        if raster.crs is None or raster.crs.to_epsg() != 4326 or raster.count != 1:
            raise ValueError("source must be a single-band EPSG:4326 raster")
        for j in range(ny):
            row = []
            for i in range(nx):
                east, north = x0+i*dx, -(y0+j*dy)
                longitude, latitude = local_to_geographic(transform, east, north, alt)
                r, c = raster.index(longitude, latitude)
                if not (0 <= r < raster.height and 0 <= c < raster.width):
                    raise ValueError("local grid centre falls outside source raster")
                elevation = next(raster.sample([(longitude, latitude)], masked=True))[0]
                if bool(getattr(elevation, "mask", False)):
                    row.append("-9999")
                elif not math.isfinite(float(elevation)):
                    raise ValueError("nonfinite source elevation")
                elif float(elevation) >= reference:
                    row.append("land")
                else:
                    row.append(repr(reference-float(elevation)))
            rows.append(row)
    manifest = {key: config[key] for key in ("frameId", "originX", "originY", "dx", "dy", "nx", "ny", "surfaceZ", "verticalDatum", "source")}
    manifest.update(nodata="-9999", anchor=anchor,
                    verticalConversion=config["verticalConversion"],
                    sourceSurfaceElevationM=reference,
                    axes=["east", "south", "up"], units="m",
                    extentM={"minX": x0-dx/2, "maxX": x0+(nx-.5)*dx,
                             "minY": y0-dy/2, "maxY": y0+(ny-.5)*dy},
                    horizontalAlignmentCheck="see environment-results.md",
                    verticalUncertainty=config.get("verticalUncertainty", "unknown"),
                    transform=f"pyproj {pyproj.__version__}, PROJ {pyproj.proj_version_str}; WGS84 topocentric",
                    resampling="nearest source pixel centre")
    BathymetryGrid(manifest, rows)
    return manifest, rows


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, required=True)
    parser.add_argument("--config", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True, help="directory for manifest.json and depth.csv")
    args = parser.parse_args(argv)
    try:
        config = json.loads(args.config.read_text(encoding="utf-8"))
        manifest, rows = convert(args.source, config)
        args.output.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=args.output) as directory:
            stage = Path(directory)
            (stage / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
            with (stage / "depth.csv").open("w", newline="", encoding="utf-8") as target:
                csv.writer(target, lineterminator="\n").writerows(rows)
            publish_files({args.output / name: stage / name for name in ("manifest.json", "depth.csv")})
    except (OSError, ValueError, KeyError, TypeError, ImportError) as error:
        parser.exit(2, f"convert_geographic_bathymetry: {error}\n")


if __name__ == "__main__":
    main()
