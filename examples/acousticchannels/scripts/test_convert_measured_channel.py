#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later

import csv
import hashlib
import importlib.util
import math
import tempfile
import unittest
from pathlib import Path

from convert_measured_channel import FIELDS, NORMALIZATION, main


@unittest.skipUnless(importlib.util.find_spec("numpy") and importlib.util.find_spec("scipy"),
                     "NumPy and SciPy are optional offline dependencies")
class MeasuredDiagnosticTest(unittest.TestCase):
    def setUp(self):
        import numpy as np
        from scipy.io import savemat
        self.np = np
        self.savemat = savemat
        self.directory = tempfile.TemporaryDirectory()
        self.addCleanup(self.directory.cleanup)
        self.root = Path(self.directory.name)
        self.source = self.root / "input.mat"
        self.output = self.root / "diagnostic.csv"
        self.data = {"h": np.array([[1, 0, 3j], [2j, 0, -6]], complex),
                     "fc": 14000, "fs_t": 2, "fs_tau": 1000}

    def write(self):
        self.savemat(self.source, self.data)

    def run_conversion(self, threshold):
        main(["--input", str(self.source), "--output", str(self.output),
              "--threshold-db", str(threshold)])
        with self.output.open(newline="", encoding="utf-8") as source:
            reader = csv.DictReader(source)
            self.assertEqual(reader.fieldnames, list(FIELDS))
            return list(reader)

    def test_two_taps_and_time_series(self):
        self.write()
        rows = self.run_conversion(-20)
        self.assertEqual(len(rows), 2)
        for index, row in enumerate(rows):
            self.assertEqual(float(row["time_s"]), index / 2)
            self.assertEqual(float(row["frequency_hz"]), 14000)
            self.assertEqual(float(row["first_delay_s"]), 0)
            self.assertAlmostEqual(float(row["rms_delay_spread_s"]), .0006, places=14)
            self.assertEqual(int(row["retained_samples"]), 2)
            self.assertEqual(row["normalization"], NORMALIZATION)
            self.assertEqual(row["source_sha256"], hashlib.sha256(self.source.read_bytes()).hexdigest())
        # 0 dB includes each exact peak and excludes the weaker tap.
        rows = self.run_conversion(0)
        self.assertEqual([float(row["first_delay_s"]) for row in rows], [.002, .002])
        self.assertEqual([float(row["rms_delay_spread_s"]) for row in rows], [0, 0])

    def test_reject_invalid_without_replacing_output(self):
        self.write()
        self.output.write_text("existing\n", encoding="utf-8")
        for threshold in (1, math.nan, math.inf, -4000):
            with self.subTest(threshold=threshold), self.assertRaises(SystemExit):
                self.run_conversion(threshold)
            self.assertEqual(self.output.read_text(encoding="utf-8"), "existing\n")
        for field, value in (("h", self.np.zeros((2, 3))),
                             ("h", self.np.array([[self.np.nan]])),
                             ("fs_t", 0), ("fs_tau", math.inf), ("fc", -1)):
            data = self.data.copy()
            data[field] = value
            self.savemat(self.source, data)
            with self.subTest(field=field), self.assertRaises(SystemExit):
                self.run_conversion(-20)
            self.assertEqual(self.output.read_text(encoding="utf-8"), "existing\n")

    def test_never_overwrites_input(self):
        self.write()
        before = self.source.read_bytes()
        with self.assertRaises(SystemExit):
            main(["--input", str(self.source), "--output", str(self.source), "--threshold-db", "-20"])
        self.assertEqual(self.source.read_bytes(), before)

    def test_independent_validator_detects_changed_delay(self):
        from validate_measured_diagnostic import validate
        self.write()
        rows = self.run_conversion(-20)
        count, error = validate(self.source, self.output)
        self.assertEqual(count, 2)
        self.assertLess(error, 1e-12)
        rows[0]["first_delay_s"] = "0.1"
        with self.output.open("w", newline="", encoding="utf-8") as target:
            writer = csv.DictWriter(target, fieldnames=FIELDS, lineterminator="\n")
            writer.writeheader()
            writer.writerows(rows)
        with self.assertRaisesRegex(ValueError, "delay calculation mismatch"):
            validate(self.source, self.output)


if __name__ == "__main__":
    unittest.main()
