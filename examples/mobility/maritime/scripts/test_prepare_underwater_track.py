#!/usr/bin/env python3
#
# SPDX-License-Identifier: LGPL-3.0-or-later
#

import json
import tempfile
import unittest
from pathlib import Path

from prepare_bathymetry import BathymetryGrid
from prepare_underwater_track import main, prepare
from test_prepare_bathymetry import ROWS, sample_manifest


def metadata():
    return {
        "frameId": "synthetic-east-south-up",
        "surfaceZ": 0,
        "startTime_s": "5",
        "simulationTimeScaleExponent": -9,
        "extentM": {"minX": -1000, "maxX": 1000, "minY": -1000, "maxY": 1000},
    }


class UnderwaterTrackTest(unittest.TestCase):
    def setUp(self):
        self.directory = tempfile.TemporaryDirectory()
        self.addCleanup(self.directory.cleanup)
        self.root = Path(self.directory.name)
        self.track = self.root / "track.csv"

    def write_track(self, rows):
        self.track.write_text("time_s,x_m,y_m,depth_m\n" + rows, encoding="utf-8")

    def test_delayed_start_vertical_and_horizontal(self):
        self.write_track("0,0,0,10\n10,0,0,30\n20,100,0,30\n")
        self.assertEqual(
            prepare(self.track, metadata(), -9),
            "0.000000000 0.0 0.0 -10.0 5.000000000 0.0 0.0 -10.0 "
            "15.000000000 0.0 0.0 -30.0 25.000000000 100.0 0.0 -30.0\n",
        )

    def test_exact_tick_and_loader_preflight(self):
        settings = metadata()
        settings["startTime_s"] = "0"
        self.write_track("0,0,0,1\n0.000000001,0,0,1\n")
        with self.assertRaisesRegex(ValueError, "runtime resolution"):
            prepare(self.track, settings, -6)
        self.write_track("0,0,0,1\n100000000.000000000,0,0,1\n100000000.000000001,0,0,1\n")
        with self.assertRaisesRegex(ValueError, "loader changes or collapses"):
            prepare(self.track, settings, -9)
        self.write_track("0,0,0,1\n1000000.000000000,0,0,1\n1000000.000000001,1,0,1\n")
        with self.assertRaisesRegex(ValueError, "maximum speed underreports"):
            prepare(self.track, settings, -9)

    def test_bad_rows_and_tick_collapse(self):
        settings = metadata()
        for rows in ("1,0,0,1\n", "0,0,0,1\n0,0,0,2\n",
                     "0,0,0,-1\n", "0,nan,0,1\n", "0,2000,0,1\n",
                     "0,0,0,1\n0.0000000004,0,0,1\n"):
            with self.subTest(rows=rows), self.assertRaises(ValueError):
                self.write_track(rows)
                prepare(self.track, settings, -9)

    def test_bathymetry_checks_all_crossed_cells(self):
        grid = BathymetryGrid(sample_manifest(), ROWS)
        self.write_track("0,10,24,1\n1,14,24,1\n")
        with self.assertRaisesRegex(ValueError, "land"):
            prepare(self.track, metadata(), -9, grid)
        self.write_track("0,10,20,1\n1,14,20,1\n")
        self.assertIn("6.000000000 14.0 20.0 -1.0", prepare(self.track, metadata(), -9, grid))

    def test_failing_replacement_preserves_existing_file(self):
        settings = self.root / "metadata.json"
        settings.write_text(json.dumps(metadata()), encoding="utf-8")
        output = self.root / "track.trace"
        self.write_track("0,0,0,10\n1,0,0,12\n")
        args = ["--input", str(self.track), "--metadata", str(settings), "--output", str(output),
                "--runtime-scale-exponent", "-9"]
        main(args)
        previous = output.read_bytes()
        self.write_track("0,0,0,10\n1,0,0,-1\n")
        with self.assertRaises(SystemExit):
            main(args)
        self.assertEqual(output.read_bytes(), previous)


if __name__ == "__main__":
    unittest.main()
