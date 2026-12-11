#!/usr/bin/env python3
#
# SPDX-License-Identifier: LGPL-3.0-or-later
#

import math
import unittest

from prepare_bathymetry import BathymetryGrid
from test_prepare_bathymetry import sample_manifest


class UnderwaterTrackConstraintsTest(unittest.TestCase):
    def setUp(self):
        self.grid = BathymetryGrid(sample_manifest(), [
            ["20", "40", "60"],
            ["40", "land", "60"],
            ["20", "10", "60"],
        ])

    def test_stationary_and_clearance(self):
        self.grid.validate_position(10, 20, 0)
        self.grid.validate_position(10, 20, 19, clearance=1)
        for depth, clearance in ((19.000001, 1), (-1, 0), (0, 21), (math.nan, 0), (1, -1)):
            with self.subTest(depth=depth, clearance=clearance), self.assertRaises(ValueError):
                self.grid.validate_position(10, 20, depth, clearance)

    def test_valid_segment_and_exact_clearance(self):
        self.grid.validate_segment((10, 20, 0), (14, 20, 39), clearance=1)
        self.grid.validate_segment((10, 20, 0), (10, 20, 0))

    def test_crosses_land_or_shallow_despite_wet_endpoints(self):
        with self.assertRaisesRegex(ValueError, "land"):
            self.grid.validate_segment((10, 24, 5), (14, 24, 5))
        with self.assertRaisesRegex(ValueError, "water column"):
            self.grid.validate_segment((10, 28, 15), (14, 28, 15))

    def test_corner_and_grid_line_ownership(self):
        # A diagonal through the lower-left corner of the land cell is
        # rejected even if the endpoints lie in wet cells.
        with self.assertRaisesRegex(ValueError, "land"):
            self.grid.validate_segment((10, 20, 1), (14, 28, 1))
        # x=11 belongs to the cell on its right, including along a boundary.
        with self.assertRaisesRegex(ValueError, "land"):
            self.grid.validate_segment((11, 20, 1), (11, 28, 1))
        self.grid.validate_segment((9, 18, 1), (9, 29.999, 1))

    def test_outside_and_nonfinite(self):
        with self.assertRaisesRegex(ValueError, "outside"):
            self.grid.validate_segment((10, 20, 1), (15, 20, 1))
        with self.assertRaises(ValueError):
            self.grid.validate_segment((10, 20, 1), (math.inf, 20, 1))


if __name__ == "__main__":
    unittest.main()
