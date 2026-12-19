import importlib.util
import datetime
import math
import subprocess
import sys
import tempfile
import types
import unittest
from pathlib import Path
from unittest.mock import patch

SCRIPT = Path(__file__).with_name("generate_leo_pass.py")
spec = importlib.util.spec_from_file_location("leo", SCRIPT)
leo = importlib.util.module_from_spec(spec)
spec.loader.exec_module(leo)


class GeneratorTest(unittest.TestCase):
    def test_quality_trace_switches_satellites_and_rejects_gaps(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "quality.csv"
            path.write_text("satellite,minute_start_s,rate_bps\n0,0,10\n0,60,1\n1,0,2\n1,60,20\n")
            quality = leo.read_quality(path, 2, 120)
            positions = [lambda t: (2, 0, 0)] * 2
            self.assertEqual(leo.select_minutes([[(0, 120)]] * 2, positions, (1, 0, 0),
                                               120, "quality", [0, 0], [0, 0], quality),
                             [[(0, 60)], [(60, 120)]])
            self.assertEqual(leo.select_minutes([[(0, 120)]] * 2, positions, (1, 0, 0),
                                               120, "quality", [0, 0], [0, 0], [[0, 0], [0, 0]]),
                             [[], []])
            path.write_text("satellite,minute_start_s,rate_bps\n0,0,10\n")
            with self.assertRaisesRegex(ValueError, "cover"):
                leo.read_quality(path, 2, 120)

    @unittest.skipUnless(importlib.util.find_spec("sgp4"), "optional sgp4 package unavailable")
    def test_sgp4_at_reference_epoch(self):
        fixture = SCRIPT.parents[3] / "tests/module/SatelliteMobility_1.test"
        tle = fixture.read_text().split("%file: sat5.tle")[1].split("%file: test.ned")[0]
        start = datetime.datetime(2000, 1, 1, tzinfo=datetime.timezone.utc)
        epoch = start + datetime.timedelta(days=178.78495062)
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "reference.tle"
            path.write_text(tle, encoding="ascii")
            position = leo.tle_positions(path, epoch)[0](0)
        # A rotation about Z must preserve both radius and the vertical component.
        self.assertAlmostEqual(math.hypot(*position), math.hypot(7022465.29266, -1400082.96755, 39.95155), delta=0.01)
        self.assertAlmostEqual(position[2], 39.95155, delta=0.01)

    def test_policies_and_ties(self):
        passes = [[(0, 180)], [(0, 120)]]
        positions = [lambda t: (2, 0, 0), lambda t: (2, 0, 0)]
        gs = (1, 0, 0)
        def choose(policy, rates=(1, 2), delays=(2, 1)):
            return leo.select_minutes(passes, positions, gs, 120, policy, rates, delays)
        self.assertEqual(choose("elevation"), [[(0, 120)], []])
        self.assertEqual(choose("remaining"), [[(0, 120)], []])
        self.assertEqual(choose("delay"), [[], [(0, 120)]])
        self.assertEqual(choose("capacity"), [[(60, 120)], [(0, 60)]])

    def test_containment_and_overlap(self):
        positions = [lambda t: (2, 0, 0)] * 2
        result = leo.select_minutes([[(1, 180)], [(60, 120)]], positions, (1, 0, 0),
                                    180, "elevation", [0, 0], [0, 0])
        self.assertEqual(result, [[(60, 180)], []])
        self.assertEqual(leo.merge_windows([(60, 120), (0, 60), (30, 90)]), [(0, 120)])

    def test_horizon_and_no_pass(self):
        result = subprocess.run([sys.executable, str(SCRIPT), "--duration-s", "91",
                                 "--sample-step-s", "30", "--min-elevation-deg", "90"],
                                text=True, capture_output=True, check=True).stdout
        self.assertIn("time='91'", result)
        self.assertIn("<bulletins></bulletins>", result)
        self.assertIn('contacts = ""', result)

    def test_24_hour_and_independent_contacts(self):
        result = subprocess.run([sys.executable, str(SCRIPT), "--duration-s", "86400",
                                 "--ground-contacts", "0:1e-9,10:20,15:30,81234.001:81234.002"],
                                text=True, capture_output=True, check=True).stdout
        self.assertGreater(result.count("<board version="), 2)
        self.assertIn('contacts = "0 0 0.000000001 0 10 30 0 81234.001 81234.002"', result)
        self.assertIn("version='2'", result)

    def test_invalid_inputs(self):
        for options in (["--sample-step-s", "0"], ["--policy", "capacity"],
                        ["--ground-contacts", "10:9"], ["--ground-contacts", "0:1e-10"],
                        ["--ground-contacts", "0:na"], ["--tle-file", "missing"]):
            with self.subTest(options=options):
                result = subprocess.run([sys.executable, str(SCRIPT), *options], capture_output=True)
                self.assertEqual(result.returncode, 2)

    def test_tle_adapter_uses_utc_and_rotates_teme(self):
        class Satellite:
            @staticmethod
            def twoline2rv(first, second):
                self.assertEqual((first, second), ("1 test", "2 test"))
                return Satellite()

            def sgp4(self, jd, fraction):
                self_test.assertEqual((jd, fraction), (2451545.0, 0.0))
                return 0, (1.0, 0.0, 0.0), (0.0, 0.0, 0.0)

        self_test = self
        api = types.ModuleType("sgp4.api")
        api.Satrec = Satellite
        api.jday = lambda *args: (2451545.0, 0.0)
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "test.tle"
            path.write_text("example\n1 test\n2 test\n", encoding="ascii")
            with patch.dict(sys.modules, {"sgp4": types.ModuleType("sgp4"), "sgp4.api": api}):
                position = leo.tle_positions(path, datetime.datetime(2000, 1, 1, 12,
                                                                     tzinfo=datetime.timezone.utc))[0](0)
        self.assertAlmostEqual(sum(x*x for x in position), 1e6)
        self.assertGreater(position[1], 0)


if __name__ == "__main__":
    unittest.main()
