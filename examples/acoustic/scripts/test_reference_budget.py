# SPDX-License-Identifier: LGPL-3.0-or-later

import json
from pathlib import Path
import subprocess
import sys
import unittest

from reference_budget import REFERENCE_FACTOR, equivalent_power, link_budget


class ReferenceBudgetTest(unittest.TestCase):
    def test_matched_band(self):
        budget = link_budget(160, 60, 50, 1000)
        self.assertAlmostEqual(budget["source_equivalent_w"], 0.00650406504065, places=14)
        self.assertAlmostEqual(budget["received_equivalent_w"], 6.50406504065e-9, places=20)
        self.assertAlmostEqual(budget["integrated_noise_w"], 6.50406504065e-11, places=22)
        self.assertAlmostEqual(budget["snr_db"], 20)

    def test_common_scale(self):
        reference = link_budget(160, 60, 50, 1000)
        scaled = link_budget(160, 60, 50, 1000, REFERENCE_FACTOR * 10)
        for field in ("source_equivalent_w", "received_equivalent_w",
                      "noise_w_per_hz", "integrated_noise_w"):
            self.assertAlmostEqual(scaled[field] / reference[field], 10)
        self.assertAlmostEqual(scaled["snr_db"], reference["snr_db"])

    def test_invalid_values(self):
        for level in (float("nan"), float("inf"), -4000, 4000):
            with self.subTest(level=level), self.assertRaises(ValueError):
                equivalent_power(level)
        for loss, width, factor in ((-1, 1000, 1), (60, 0, 1), (60, 1000, 0)):
            with self.subTest(loss=loss, width=width, factor=factor), self.assertRaises(ValueError):
                link_budget(160, loss, 50, width, factor)

    def test_cli_names_units(self):
        script = Path(__file__).with_name("reference_budget.py")
        arguments = [sys.executable, str(script), "--source-db-re-upa-at-1m", "160",
                     "--loss-db", "60", "--noise-db-re-upa2-per-hz", "50",
                     "--bandwidth-hz", "1000"]
        result = subprocess.run(arguments, check=True, capture_output=True, text=True)
        self.assertAlmostEqual(json.loads(result.stdout)["snr_db"], 20)
        arguments[-1] = "1kHz"
        result = subprocess.run(arguments, capture_output=True, text=True)
        self.assertEqual(result.returncode, 2)


if __name__ == "__main__":
    unittest.main()
