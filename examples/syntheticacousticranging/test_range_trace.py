# SPDX-License-Identifier: LGPL-3.0-or-later

import math
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

from generate_range_fixture import generate
from range_trace import RangeObservation, load_trace, replay_ticks


class RangeTraceTest(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.directory = Path(directory.name)
        self.path = self.directory / "fixture.csv"

    def load(self):
        return load_trace(self.path, "static-lab", ("origin", "east", "south", "up"))

    def write_rows(self, rows):
        self.path.write_text("frameId,referenceId,timeNs,valueM,valid\n" + rows, encoding="utf-8")

    def test_exact_distances_and_deterministic_replay(self):
        generate(self.path, None)
        observations = self.load()
        with patch("random.Random", side_effect=AssertionError("replay drew a random value")):
            groups = tuple(replay_ticks(observations))
            self.assertEqual(groups, tuple(replay_ticks(observations)))
        self.assertEqual([tick for tick, _ in groups], [0, 5])
        for _, group in groups:
            self.assertEqual([row.reference_id for row in group], ["east", "origin", "south", "up"])
            for row in group:
                self.assertTrue(row.valid)
                self.assertAlmostEqual(row.value_m, math.sqrt(3 if row.reference_id == "origin" else 11))

    def test_biased_trace_and_seed_reproducibility(self):
        generate(self.path, 7)
        same = self.directory / "same.csv"
        generate(same, 7)
        self.assertEqual(same.read_bytes(), self.path.read_bytes())
        different = self.directory / "different.csv"
        generate(different, 8)
        self.assertNotEqual(different.read_bytes(), self.path.read_bytes())
        for row in self.load():
            error = row.value_m - math.sqrt(3 if row.reference_id == "origin" else 11)
            self.assertGreaterEqual(error, 0.01)
            self.assertLessEqual(error, 0.03)

    def test_unavailable_missing_and_same_tick_order(self):
        east = "static-lab,east,0,3.3,1\n"
        origin = "static-lab,origin,0,1.7,1\n"
        unavailable = "static-lab,east,1,0,0\n"
        self.write_rows(east + origin + unavailable)
        first = self.load()
        self.write_rows(origin + east + unavailable)
        self.assertEqual(first, self.load())
        groups = dict(replay_ticks(first))
        self.assertEqual(groups[1], (RangeObservation("static-lab", "east", 1, 0.0, False),))
        self.assertEqual(set(row.reference_id for row in first), {"east", "origin"})
        self.write_rows("")
        self.assertEqual(self.load(), ())

    def test_reject_malformed_input_before_replay(self):
        valid = "static-lab,origin,1,1.7,1\n"
        for bad in (
            "other,east,2,0,1\n",
            "static-lab,unknown,2,0,1\n",
            "static-lab,origin,1,1.7,1\n",
            "static-lab,origin,0,1.7,1\n",
            "static-lab,east,-1,0,1\n",
            "static-lab,east,9223372036854775808,0,1\n",
            "static-lab,east,2,0,2\n",
            "static-lab,east,2,1.7,0\n",
            "static-lab,east,2,NaN,1\n",
            "static-lab,east,2,1e999,1\n",
            "static-lab,east,2,-1e-999,0\n",
            "static-lab,east,2,-1,1\n",
            "static-lab,east,2,0,1,extra\n",
            "static-lab,east,2,\"0,1\n",
            "\n",
        ):
            with self.subTest(bad=bad):
                self.write_rows(valid + bad)
                with self.assertRaises(ValueError):
                    self.load()

    def test_reject_invalid_utf8_and_limits(self):
        self.path.write_bytes(b"\xff")
        with self.assertRaisesRegex(ValueError, "UTF-8"):
            self.load()
        self.write_rows("static-lab,east,0,3.3,1\n")
        with patch("range_trace.MAX_TRACE_BYTES", 10):
            with self.assertRaisesRegex(ValueError, "size limit"):
                self.load()
        with patch("range_trace.MAX_TRACE_ROWS", 0):
            with self.assertRaisesRegex(ValueError, "row limit"):
                self.load()

    def test_native_availability_must_follow_representable_observation(self):
        header = "frameId,referenceId,timeNs,valueM,valid,availableNs\n"
        for delivery in ("-1", "9", "9223372036854775808", "invalid"):
            with self.subTest(delivery=delivery):
                self.path.write_text(header + f"static-lab,origin,10,1.7,1,{delivery}\n")
                with self.assertRaises(ValueError):
                    self.load()
        self.path.write_text(header + "static-lab,origin,10,1.7,1,11\n")
        self.assertEqual(self.load()[0].available_ns, 11)
