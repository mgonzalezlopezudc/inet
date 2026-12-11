#!/usr/bin/env python3
#
# SPDX-License-Identifier: LGPL-3.0-or-later
#

import json
import importlib.util
import math
import tempfile
import unittest
from pathlib import Path

from prepare_bathymetry import BathymetryGrid, main
from test_underwater_coordinates import local_coordinates


def sample_manifest():
    return {
        "frameId": "synthetic-east-south-up",
        "originX": 10, "originY": 20, "dx": 2, "dy": 4,
        "nx": 3, "ny": 3, "surfaceZ": 0, "nodata": "-9999",
        "verticalDatum": "synthetic local surface",
        "source": {"dataset": "synthetic", "version": "1", "license": "CC0",
                   "sha256": "0" * 64, "preprocessing": "synthetic fixture"},
    }


ROWS = [["20", "40", "60"], ["40", "land", "60"], ["-9999", "20", "40"]]


class BathymetryGridTest(unittest.TestCase):
    def setUp(self):
        self.grid = BathymetryGrid(sample_manifest(), ROWS)

    def test_centres_and_axis_orientation(self):
        self.assertEqual(self.grid.lookup(10, 20), ("wet", 20))
        self.assertEqual(self.grid.lookup(12, 20), ("wet", 40))
        self.assertEqual(self.grid.lookup(12, 24), ("land", None))
        self.assertEqual(self.grid.lookup(10, 28), ("nodata", None))
        self.assertEqual(self.grid.lookup(14, 28), ("wet", 40))

    def test_boundaries_and_outside(self):
        self.assertEqual(self.grid.lookup(9, 18), ("wet", 20))
        self.assertEqual(self.grid.lookup(11 - 1e-8, 20), ("wet", 20))
        self.assertEqual(self.grid.lookup(11, 20), ("wet", 40))
        self.assertEqual(self.grid.lookup(10, 22 - 1e-8), ("wet", 20))
        self.assertEqual(self.grid.lookup(10, 22), ("wet", 40))
        for point in [(9 - 1e-8, 20), (15, 20), (10, 18 - 1e-8), (10, 30)]:
            self.assertEqual(self.grid.lookup(*point), ("outside", None))
        with self.assertRaises(ValueError):
            self.grid.lookup(math.nan, 20)
        edge = math.nextafter(self.grid.max_x, -math.inf)
        self.assertEqual(self.grid.lookup(edge, 20), ("wet", 60))

    def test_rejects_bad_metadata_and_rows(self):
        for field, value in (("dx", 0), ("dy", math.inf), ("nx", True), ("surfaceZ", math.nan)):
            manifest = sample_manifest()
            manifest[field] = value
            with self.subTest(field=field), self.assertRaises(ValueError):
                BathymetryGrid(manifest, ROWS)
        with self.assertRaises(ValueError):
            BathymetryGrid(sample_manifest(), ROWS[:2])
        for invalid in ("0", "-1", "nan", "inf", "unknown"):
            with self.subTest(value=invalid), self.assertRaises(ValueError):
                BathymetryGrid(sample_manifest(), [[invalid, "40", "60"], *ROWS[1:]])
        with self.assertRaises(ValueError):
            BathymetryGrid(sample_manifest(), ROWS, expected_frame="different")
        manifest = sample_manifest()
        manifest["nodata"] = " -9999 "
        with self.assertRaises(ValueError):
            BathymetryGrid(manifest, ROWS)

    def test_publication_and_rejected_replacement(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            manifest = root / "input.json"
            depths = root / "input.csv"
            manifest.write_text(json.dumps(sample_manifest()), encoding="utf-8")
            depths.write_text("\n".join(",".join(row) for row in ROWS) + "\n", encoding="utf-8")
            output = root / "output"
            main(["--manifest", str(manifest), "--depth-csv", str(depths),
                  "--output-dir", str(output), "--frame-id", "synthetic-east-south-up"])
            original = [(output / name).read_bytes() for name in ("manifest.json", "depth.csv")]
            loaded = BathymetryGrid.load(output / "manifest.json", output / "depth.csv")
            self.assertEqual(loaded.cells, self.grid.cells)
            depths.write_text("20,40,-3\n", encoding="utf-8")
            with self.assertRaises(SystemExit):
                main(["--manifest", str(manifest), "--depth-csv", str(depths),
                      "--output-dir", str(output)])
            self.assertEqual(original, [(output / name).read_bytes() for name in ("manifest.json", "depth.csv")])


@unittest.skipUnless(importlib.util.find_spec("rasterio") and importlib.util.find_spec("pyproj"),
                     "optional rasterio and pyproj are needed for geographic conversion")
class GeographicBathymetryTest(unittest.TestCase):
    def test_crop_and_independent_local_controls(self):
        import rasterio
        from convert_geographic_bathymetry import convert, local_to_geographic
        from pyproj import Transformer

        fixture = Path(__file__).resolve().parents[3] / "underwatermobility/data/geographic"
        config = json.loads((fixture / "config.json").read_text(encoding="utf-8"))
        manifest, rows = convert(fixture / "gebco2025-crop.tif", config)
        expected = BathymetryGrid.load(fixture / "local/manifest.json", fixture / "local/depth.csv")
        self.assertEqual(BathymetryGrid(manifest, rows).cells, expected.cells)
        # Independently solve the geographic point with direct WGS84 ECEF
        # formulas, and manually index the north-up source grid. Controls
        # cover the anchor and centres near each of the four extent edges.
        anchor = (40.0, -9.0, 0.0)
        transform = Transformer.from_pipeline(
            "+proj=pipeline +step +proj=unitconvert +xy_in=deg +xy_out=rad "
            "+step +proj=cart +ellps=WGS84 +step +proj=topocentric +ellps=WGS84 "
            "+lat_0=40 +lon_0=-9 +h_0=0")
        with rasterio.open(fixture / "gebco2025-crop.tif") as raster:
            data = raster.read(1)
            for x, y in ((0, 0), (-600, 0), (600, 0), (0, -600), (0, 600),
                         (-600, -600), (600, -600), (-600, 600), (600, 600)):
                lat, lon = 40.0-y/111035, -9.0+x/85394
                for _ in range(5):
                    east, south, _ = local_coordinates(lat, lon, 0, anchor)
                    east_lat, south_lat, _ = local_coordinates(lat+1e-5, lon, 0, anchor)
                    east_lon, south_lon, _ = local_coordinates(lat, lon+1e-5, 0, anchor)
                    a, b = (east_lat-east)/1e-5, (east_lon-east)/1e-5
                    c, d = (south_lat-south)/1e-5, (south_lon-south)/1e-5
                    determinant = a*d-b*c
                    lat += ((x-east)*d-b*(y-south))/determinant
                    lon += (a*(y-south)-(x-east)*c)/determinant
                east, south, _ = local_coordinates(lat, lon, 0, anchor)
                self.assertLess(math.hypot(east-x, south-y), 0.1*min(config["dx"], config["dy"]))
                generated_lon, generated_lat = local_to_geographic(transform, x, -y, 0)
                east, south, _ = local_coordinates(generated_lat, generated_lon, 0, anchor)
                self.assertLess(math.hypot(east-x, south-y), 0.1*min(config["dx"], config["dy"]))
                col = math.floor((lon-raster.bounds.left)/raster.res[0])
                row = math.floor((raster.bounds.top-lat)/raster.res[1])
                self.assertEqual(expected.lookup(x, y), ("wet", -float(data[row, col])))
        self.assertEqual(expected.lookup(0, 0), ("wet", 36.0))

        invalid = dict(config)
        invalid["source"] = dict(config["source"], sha256="0" * 64)
        with self.assertRaisesRegex(ValueError, "SHA-256"):
            convert(fixture / "gebco2025-crop.tif", invalid)
        invalid = dict(config, verticalConversion="")
        with self.assertRaisesRegex(ValueError, "datum"):
            convert(fixture / "gebco2025-crop.tif", invalid)
        invalid = dict(config, originX=3000)
        with self.assertRaisesRegex(ValueError, "extent"):
            convert(fixture / "gebco2025-crop.tif", invalid)


if __name__ == "__main__":
    unittest.main()
