#!/usr/bin/env python3
#
# SPDX-License-Identifier: LGPL-3.0-or-later
#

"""Independent control points for the local underwater scene convention."""

import math
import shutil
import subprocess
import unittest


def local_coordinates(latitude, longitude, altitude, anchor):
    """Convert WGS84 coordinates to an anchored east, south, up frame."""
    semi_major = 6378137.0
    eccentricity_squared = 6.6943799901413165e-3

    def ecef(lat, lon, height):
        lat, lon = map(math.radians, (lat, lon))
        radius = semi_major / math.sqrt(1 - eccentricity_squared * math.sin(lat) ** 2)
        return (
            (radius + height) * math.cos(lat) * math.cos(lon),
            (radius + height) * math.cos(lat) * math.sin(lon),
            (radius * (1 - eccentricity_squared) + height) * math.sin(lat),
        )

    anchor_latitude, anchor_longitude, anchor_altitude = anchor
    latitude_rad, longitude_rad = map(math.radians, (anchor_latitude, anchor_longitude))
    origin = ecef(*anchor)
    point = ecef(latitude, longitude, altitude)
    dx, dy, dz = (value - base for value, base in zip(point, origin))
    east = -math.sin(longitude_rad) * dx + math.cos(longitude_rad) * dy
    north = (-math.sin(latitude_rad) * math.cos(longitude_rad) * dx
             - math.sin(latitude_rad) * math.sin(longitude_rad) * dy
             + math.cos(latitude_rad) * dz)
    up = (math.cos(latitude_rad) * math.cos(longitude_rad) * dx
          + math.cos(latitude_rad) * math.sin(longitude_rad) * dy
          + math.sin(latitude_rad) * dz)
    return east, -north, up


class UnderwaterCoordinateTest(unittest.TestCase):
    anchor = (40.0, -8.0, 20.0)
    controls = [
        (40.0, -8.0),
        (40.0, -7.999),
        (39.999, -8.0),
        (40.01, -7.99),
        (39.99, -8.01),
    ]

    def test_axes_and_depth_sign(self):
        self.assertEqual(local_coordinates(*self.anchor, self.anchor), (0.0, 0.0, 0.0))
        east = local_coordinates(40, -7.999, 20, self.anchor)
        south = local_coordinates(39.999, -8, 20, self.anchor)
        self.assertAlmostEqual(east[0], 85.394124354212, places=7)
        self.assertAlmostEqual(south[1], 111.034972028316, places=7)
        surface_z, depth = 2.0, 150.0
        self.assertEqual(surface_z - depth, -148.0)

    @unittest.skipUnless(shutil.which("cct"), "PROJ cct is unavailable")
    def test_against_proj_topocentric_pipeline(self):
        data = "".join(f"{lon} {lat} 20 0\n" for lat, lon in self.controls)
        command = [
            "cct", "-d", "12", "+proj=pipeline",
            "+step", "+proj=unitconvert", "+xy_in=deg", "+xy_out=rad",
            "+step", "+proj=cart", "+ellps=WGS84",
            "+step", "+proj=topocentric", "+ellps=WGS84",
            "+lat_0=40", "+lon_0=-8", "+h_0=20",
        ]
        result = subprocess.run(command, input=data, text=True, capture_output=True, check=True)
        rows = [list(map(float, line.split())) for line in result.stdout.splitlines()]
        self.assertEqual(len(rows), len(self.controls))
        for (lat, lon), (east, north, up, _) in zip(self.controls, rows):
            actual = local_coordinates(lat, lon, 20, self.anchor)
            self.assertLess(math.dist(actual, (east, -north, up)), 1e-8)


if __name__ == "__main__":
    unittest.main()
