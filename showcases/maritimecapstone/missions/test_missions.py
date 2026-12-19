"""Exercise workload, sampling, noise and offline replay boundaries."""
# SPDX-License-Identifier: LGPL-3.0-or-later
import json
from pathlib import Path
import struct
import tempfile
import unittest

from run import HEADER, compare, export, noise_levels


class MissionTest(unittest.TestCase):
    def test_equal_totals_different_payload(self):
        with self.assertRaisesRegex(ValueError, "changed the source workload"):
            compare("Port", [{}, {}], [[("42", "64", "ab")], [("42", "64", "ac")]])

    def test_reef_peak(self):
        def sample(i, t, value):
            data = bytes(HEADER.size) + struct.pack(">BBQd", 1, 1, i, value)
            return "42", str(t), data.hex()
        fixed = [sample(i, t, v) for i, (t, v) in enumerate([(64, 11.8), (65, 11.9), (68, 15.2),
                                                           (69, 16.3), (70, 16.5), (73, 12), (74, 11.8)])]
        pair = [{}, {}]
        compare("Reef", pair, [fixed, [fixed[i] for i in (0, 2, 3, 5)]])
        self.assertEqual([s["sample"] for s in pair[1]["temperature"]], [0, 2, 3, 5])
        with self.assertRaisesRegex(ValueError, "sample mismatch"):
            compare("Reef", pair, [fixed, [fixed[i] for i in (0, 2, 4, 5)]])

    def test_noise_power_change(self):
        params = {"shippingActivity": "0.5", "windSpeed": "0mps",
                  "scaleSchedule": json.dumps(json.dumps("0 1 70 1e9 72 1"))}
        points = noise_levels({"acousticMedium.backgroundNoise."+k: v for k, v in params.items()})
        self.assertEqual([t for t, _ in points], [0, 70, 72])
        self.assertAlmostEqual(points[1][1] - points[0][1], 90)
        self.assertEqual(points[0][1], points[2][1])

    def test_safe_example(self):
        with tempfile.TemporaryDirectory() as output:
            location = Path(output)
            example = [{"config": "</script><script>unexpected()"}]
            export(example, location)
            self.assertEqual(json.loads((location/"missions.json").read_text()), example)
            self.assertNotIn("</script><script>unexpected()", (location/"compare.html").read_text())
