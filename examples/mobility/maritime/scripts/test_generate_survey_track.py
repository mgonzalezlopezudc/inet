# SPDX-License-Identifier: LGPL-3.0-or-later

import contextlib
import csv
import io
import json
import tempfile
import unittest
from decimal import Decimal
from pathlib import Path

from generate_survey_track import main, survey_knots
from test_prepare_bathymetry import sample_manifest


class GenerateSurveyTrackTest(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.root = Path(directory.name)
        self.output = self.root / "survey.trace"
        self.metadata = {"frameId": "survey-tank", "simulationTimeScaleExponent": -9,
                         "extentM": {"minX": -5, "maxX": 25, "minY": -5, "maxY": 15}}
        self.grid = sample_manifest()
        self.grid.update(frameId="survey-tank", originX=0, originY=0, dx=10, dy=10, nx=3, ny=2)
        self.rows = [[11] * 3 for _ in range(2)]

    def run_survey(self, waypoints, speed="2", repeats="1"):
        (self.root / "grid.json").write_text(json.dumps(self.grid))
        (self.root / "track.json").write_text(json.dumps(self.metadata))
        with (self.root / "grid.csv").open("w", newline="") as stream:
            csv.writer(stream).writerows(self.rows)
        with (self.root / "waypoints.csv").open("w", newline="") as stream:
            writer = csv.writer(stream)
            writer.writerow(("x_m", "y_m", "depth_m", "dwell_s"))
            writer.writerows(waypoints)
        report = io.StringIO()
        with contextlib.redirect_stdout(report):
            main(["--waypoints", str(self.root / "waypoints.csv"), "--metadata",
                  str(self.root / "track.json"), "--bathymetry-manifest", str(self.root / "grid.json"),
                  "--bathymetry-csv", str(self.root / "grid.csv"), "--clearance", "1",
                  "--runtime-scale-exponent", "-9", "--speed-mps", speed, "--repeats", repeats,
                  "--output", str(self.output)])
        return json.loads(report.getvalue())

    def test_reference_survey(self):
        report = self.run_survey([(0, 0, 10, 0), (20, 0, 10, 3), (20, 10, 10, 0)])
        self.assertEqual(report["frameId"], "survey-tank")
        self.assertEqual([x["effectiveSpeedMps"] for x in report["segments"]], [2, 0, 2])
        fixture = Path(__file__).resolve().parents[4] / "tests/module/UnderwaterSurveyTrack_1.test"
        expected = fixture.read_text().split("%file: survey.trace\n", 1)[1].split("\n\n", 1)[0]
        self.assertEqual(self.output.read_text().strip(), expected)

    def test_vertical_repeated_pattern_and_nonzero_surface(self):
        self.metadata["surfaceZ"] = self.grid["surfaceZ"] = 2
        self.run_survey([(0, 0, 10, 0), (0, 0, 10, 0), (0, 0, 0, 1)], repeats="2")
        fields = self.output.read_text().split()
        self.assertEqual([float(t) for t in fields[::4]], [0, 5, 6, 11, 16, 17])
        self.assertEqual([float(z) for z in fields[3::4]], [-8, 2, 2, -8, 2, 2])

    def test_exact_3d_leg(self):
        self.run_survey([(0, 0, 10, 0), (0, 3, 6, 0)], speed="1")
        self.assertEqual(float(self.output.read_text().split()[4]), 5)

    def test_round_absolute_knots(self):
        zero = Decimal(0)
        positions = [((Decimal(x), zero, zero), zero) for x in ("0", "2.5", "5")]
        self.assertEqual([tick for tick, _ in survey_knots(positions, Decimal(2), 1, -9)],
                         [0, 1250000000, 2500000000])
        self.assertEqual([tick for tick, _ in survey_knots(positions, Decimal(10**9), 1, -9)],
                         [0, 2, 5])

    def test_exact_delayed_start(self):
        self.metadata["startTime_s"] = "2"
        report = self.run_survey([(0, 0, 10, 0), (0, 2, 10, 0)])
        self.assertEqual(report["segments"], [
            {"endTick": 2000000000, "effectiveSpeedMps": 0},
            {"endTick": 3000000000, "effectiveSpeedMps": 2},
        ])
        self.metadata["startTime_s"] = "0.0000000005"
        with contextlib.redirect_stderr(io.StringIO()) as stderr:
            with self.assertRaises(SystemExit):
                self.run_survey([(0, 0, 10, 0)])
        self.assertIn("exact track tick", stderr.getvalue())

    def test_nonzero_leg_requires_distinct_playback_coordinates(self):
        with contextlib.redirect_stderr(io.StringIO()) as stderr:
            with self.assertRaises(SystemExit):
                self.run_survey([(1, 0, 10, 0), ("1.00000000000000001", 0, 10, 0)],
                                speed="0.00000000000000001")
        self.assertIn("collapses in playback coordinates", stderr.getvalue())

    def test_failed_track_preserves_output(self):
        self.output.write_text("prior output")
        self.rows[0][1] = "land"
        cases = [
            ([(0, 0, 10, 0), (20, 0, 10, 0)], "2", "1", "land"),
            ([(0, 0, 10, 0), (20, 0, 10, 0)], "0", "1", "positive speed"),
            ([(0, 0, -1, 0)], "2", "1", "nonnegative"),
            ([(0, 0, 10, "0.0000000005")], "2", "1", "collapses"),
            ([(0, 0, 10, 0)], "2", "10001", "waypoint visits"),
            ([(0, 0, 10, "16777216"), (0, 0, 10, "0.000000001")],
             "2", "1", "loader changes or collapses"),
            ([(0, 0, 10, "10000000000")], "2", "1", "timestamp range"),
        ]
        for points, speed, repeats, expected in cases:
            with self.subTest(expected=expected), contextlib.redirect_stderr(io.StringIO()) as stderr:
                with self.assertRaises(SystemExit) as caught:
                    self.run_survey(points, speed, repeats)
                self.assertEqual(caught.exception.code, 2)
                self.assertIn(expected, stderr.getvalue())
                self.assertEqual(self.output.read_text(), "prior output")
