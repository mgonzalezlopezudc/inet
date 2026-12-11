#!/usr/bin/env python3
#
# SPDX-License-Identifier: LGPL-3.0-or-later
#

import csv
import json
import tempfile
import unittest
from pathlib import Path

from generate_drift_track import generate, main
from test_prepare_underwater_track import metadata


class DriftTrackTest(unittest.TestCase):
    def setUp(self):
        self.directory = tempfile.TemporaryDirectory()
        self.addCleanup(self.directory.cleanup)
        self.root = Path(self.directory.name)
        self.current = self.root / "current.csv"

    def write_current(self, values):
        self.current.write_text("time_s,vx_mps,vy_mps,vz_mps\n" + values, encoding="utf-8")

    def test_constant_and_zero_current(self):
        self.write_current("0,0.2,0,0\n50,0,0,0\n")
        self.assertEqual(generate(self.current, (0, 0, 10))[-1], ("50", 10, 0, 10))
        self.write_current("0,0,0,0\n50,0,0,0\n")
        self.assertEqual(generate(self.current, (1, 2, 10))[-1], ("50", 1, 2, 10))

    def test_piecewise_and_vertical_current(self):
        self.write_current("0,1,-1,-0.5\n2,0.5,1,1\n4,0,0,0\n")
        self.assertEqual(generate(self.current, (0, 0, 10)),
                         [("0", 0, 0, 10), ("2", 2, -2, 11), ("4", 3, 0, 9)])

    def test_invalid_times_and_surface_crossing(self):
        for rows in ("1,0,0,0\n2,0,0,0\n", "0,0,0,0\n0,0,0,0\n",
                     "0,nan,0,0\n1,0,0,0\n", "0,0,0,2\n2,0,0,0\n"):
            self.write_current(rows)
            with self.subTest(rows=rows), self.assertRaises(ValueError):
                generate(self.current, (0, 0, 1))

    def test_publication_is_preflighted(self):
        settings = self.root / "metadata.json"
        settings.write_text(json.dumps(metadata()), encoding="utf-8")
        output = self.root / "drift.csv"
        args = ["--currents", str(self.current), "--metadata", str(settings), "--output", str(output),
                "--initial", "0", "0", "10", "--runtime-scale-exponent", "-9"]
        self.write_current("0,0.2,0,0\n50,0,0,0\n")
        main(args)
        original = output.read_bytes()
        with output.open(newline="", encoding="utf-8") as source:
            self.assertEqual(list(csv.reader(source))[-1], ["50", "10.0", "0.0", "10.0"])
        self.write_current("0,0,0,2\n50,0,0,0\n")
        with self.assertRaises(SystemExit):
            main(args)
        self.assertEqual(original, output.read_bytes())


if __name__ == "__main__":
    unittest.main()
