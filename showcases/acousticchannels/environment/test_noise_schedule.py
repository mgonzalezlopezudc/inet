# SPDX-License-Identifier: LGPL-3.0-or-later
from pathlib import Path
import tempfile
import unittest

from noise_schedule import schedule


class NoiseScheduleTest(unittest.TestCase):
    def test_scales_and_boundaries(self):
        with tempfile.TemporaryDirectory() as root:
            path = Path(root) / "noise.csv"
            path.write_text("time_s,noise_power_w\n0,2\n5,6\n")
            self.assertEqual(schedule(path, 2), "0 1 5 3")
            for content, reference in [
                    ("time_s,noise_power_w\n0,-1\n", 2),
                    ("time_s,noise_power_w\n1,2\n", 2),
                    ("time_s,noise_power_w\n0,2\n0,1\n", 2),
                    ("time_s,noise_power_w\n0,1e300\n", 1e-300),
                    ("time_s,noise_power_w\n0,2\n", 0)]:
                path.write_text(content)
                with self.assertRaises(ValueError):
                    schedule(path, reference)


if __name__ == "__main__":
    unittest.main()
