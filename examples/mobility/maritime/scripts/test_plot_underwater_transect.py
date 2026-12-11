#!/usr/bin/env python3
#
# SPDX-License-Identifier: LGPL-3.0-or-later
#

import tempfile
import unittest
from pathlib import Path

from plot_underwater_transect import project_track, sample_transect
from prepare_bathymetry import BathymetryGrid
from test_prepare_bathymetry import ROWS, sample_manifest


class UnderwaterTransectTest(unittest.TestCase):
    def test_grid_axis_and_depth_samples(self):
        grid = BathymetryGrid(sample_manifest(), ROWS)
        result = sample_transect(grid, (10, 20), (14, 20), 5)
        self.assertEqual(result, [(0, "wet", 20), (1, "wet", 40), (2, "wet", 40),
                                  (3, "wet", 60), (4, "wet", 60)])

    def test_track_projection_and_offset(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "track.csv"
            path.write_text("time_s,x_m,y_m,depth_m\n0,10,20,3\n1,12,20,7\n"
                            "2,12,21,9\n", encoding="utf-8")
            self.assertEqual(project_track(path, (10, 20), (14, 20), 0.1), [(0, 3), (2, 7)])

    def test_invalid_transect(self):
        grid = BathymetryGrid(sample_manifest(), ROWS)
        with self.assertRaises(ValueError):
            sample_transect(grid, (10, 20), (10, 20), 5)
        with self.assertRaises(ValueError):
            sample_transect(grid, (10, 20), (14, 20), 1)


if __name__ == "__main__":
    unittest.main()
