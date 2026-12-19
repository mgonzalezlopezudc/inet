# SPDX-License-Identifier: LGPL-3.0-or-later
import copy
import json
from pathlib import Path
import unittest

from link_study import evaluate


class LinkStudyTest(unittest.TestCase):
    def setUp(self):
        self.data = json.loads(Path(__file__).with_name("example.json").read_text())

    def test_motion_and_forecast(self):
        data = copy.deepcopy(self.data)
        data["samples"][1]["b"]["position"][0] += 5
        rows = evaluate(data, 10, 1500, 1, 1, 5)
        self.assertAlmostEqual(rows[0]["radialSpeedMps"], 1)
        self.assertAlmostEqual(rows[0]["dopplerHz"], -1)
        self.assertTrue(rows[0]["opticalAvailable"])
        self.assertFalse(rows[0]["opticalForecastAvailable"])
        self.assertEqual(rows[0]["preferredBearer"], "acoustic")

    def test_noise_and_reflections(self):
        data = copy.deepcopy(self.data)
        data["ocean"]["reflectionPower"] = [0, 0]
        rows = evaluate(data, 100, 1500, 1, 1, 5)
        self.assertAlmostEqual(rows[0]["delaySpreadS"], 0, places=15)
        self.assertAlmostEqual(rows[0]["propagationDelayS"], 20 / 1500)
        data["samples"][0]["noiseSourcesW"] = [1e10]
        self.assertFalse(evaluate(data, 100, 1500, 1, 1, 5)[0]["acousticFeasible"])

    def test_invalid_inputs(self):
        for change in ("noise", "negative", "stale", "zero", "position"):
            data = copy.deepcopy(self.data)
            if change == "noise":
                data["samples"][0]["noiseSourcesW"] = []
            if change == "negative":
                data["samples"][0]["noiseSourcesW"] = [-1, 2]
            if change == "stale":
                data["samples"][1]["timeS"] = 6
            if change == "zero":
                data["samples"][0]["b"]["position"] = data["samples"][0]["a"]["position"]
            if change == "position":
                data["samples"][1]["b"]["position"][0] = float("nan")
            with self.subTest(change=change), self.assertRaises(ValueError):
                evaluate(data, 10, 1500, 1, 1, 5)

    def test_changing_profile(self):
        data = copy.deepcopy(self.data)
        data["samples"][1]["ocean"] = copy.deepcopy(data["ocean"])
        data["samples"][1]["ocean"]["layers"][0]["soundSpeedMps"] = 1000
        rows = evaluate(data, 10, 1500, 1, 1, 5)
        self.assertAlmostEqual(rows[1]["propagationDelayS"], 20 / 1000)


if __name__ == "__main__":
    unittest.main()
