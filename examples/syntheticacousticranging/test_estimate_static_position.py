# SPDX-License-Identifier: LGPL-3.0-or-later

import csv
import io
import math
import subprocess
import sys
import tempfile
import unittest
from dataclasses import replace
from pathlib import Path
from unittest.mock import patch

from estimate_static_position import Status, evaluate_snapshot, replay_estimates
from generate_range_fixture import generate
from range_trace import MAX_TIME_NS, RangeObservation


def exact_rows():
    return tuple(
        RangeObservation("static-lab", reference, tick, math.sqrt(squared_range), True)
        for reference, tick, squared_range in (
            ("origin", 0, 3), ("east", 5, 11), ("south", 5, 11), ("up", 5, 11)
        )
    )


class StaticPositionTest(unittest.TestCase):
    def test_exact_solution_and_expiry_without_new_rows(self):
        rows = exact_rows()
        estimates = dict(replay_estimates(rows, 16, 10))
        self.assertEqual(list(estimates), [0, 5, 11, 16])
        self.assertEqual(estimates[5].position_m, (1, 1, 1))
        self.assertEqual(estimates[5].observation_time_ns, 5)
        self.assertEqual(estimates[5].oldest_observation_time_ns, 0)
        self.assertEqual(estimates[5].residual_m, 0)
        self.assertEqual(evaluate_snapshot(rows, 10, 10).status, Status.VALID)
        for tick, latest in ((11, 5), (16, None)):
            self.assertEqual(estimates[tick].status, Status.INSUFFICIENT)
            self.assertEqual(estimates[tick].observation_time_ns, latest)
            self.assertIsNone(estimates[tick].position_m)

    def test_simultaneous_replacement_precedes_expiry(self):
        rows = exact_rows()
        estimates = list(replay_estimates(rows + (replace(rows[0], time_ns=11),), 16, 10))
        self.assertEqual([(tick, item.status) for tick, item in estimates], [
            (0, Status.INSUFFICIENT), (5, Status.VALID),
            (11, Status.VALID), (16, Status.INSUFFICIENT),
        ])
        self.assertEqual(estimates[2][1].observation_time_ns, 11)
        self.assertEqual(estimates[2][1].oldest_observation_time_ns, 5)

    def test_unavailable_row_hides_the_prior_reading_until_restored(self):
        rows = exact_rows()
        unavailable = replace(rows[0], time_ns=6, value_m=0, valid=False)
        restored = replace(rows[0], time_ns=8)
        estimates = dict(replay_estimates(rows + (unavailable, restored), 10, 10))
        self.assertEqual(estimates[6].status, Status.INSUFFICIENT)
        self.assertEqual(estimates[8].status, Status.VALID)
        self.assertNotIn(10, estimates)

    def test_invalid_input_precedes_insufficient(self):
        origin = exact_rows()[0]
        for rows in (
            (origin, origin),
            (replace(origin, frame_id="other"),),
            (replace(origin, time_ns=6),),
            (replace(origin, value_m=math.nan),),
            (replace(origin, reference_id="other"),),
        ):
            with self.subTest(rows=rows):
                result = evaluate_snapshot(rows, 5, 10)
                self.assertEqual(result.status, Status.INVALID_INPUT)
                self.assertIsNone(result.position_m)

    def test_degenerate_geometry_and_inconsistent_ranges(self):
        rows = exact_rows()
        collinear = tuple((row.reference_id, (index, 0, 0)) for index, row in enumerate(rows))
        self.assertEqual(evaluate_snapshot(rows, 5, 10, collinear).status, Status.DEGENERATE)
        inconsistent = tuple(replace(row, value_m=1) for row in rows[:2]) + rows[2:]
        result = evaluate_snapshot(inconsistent, 5, 10)
        self.assertEqual(result.status, Status.INCONSISTENT)
        self.assertGreaterEqual(result.residual_m, math.sqrt(0.5))
        self.assertIsNone(result.position_m)

    def test_seeded_error_fixture_and_solver_failure(self):
        rows = exact_rows()
        biased = tuple(replace(row, value_m=row.value_m + 0.02) for row in rows)
        result = evaluate_snapshot(biased, 5, 10)
        self.assertEqual(result.status, Status.VALID)
        self.assertLess(math.dist(result.position_m, (1, 1, 1)), 0.02)
        for patch_arguments in ({"side_effect": ArithmeticError()}, {"return_value": (0, math.inf, 0)}):
            with patch("estimate_static_position._solve", **patch_arguments):
                result = evaluate_snapshot(rows, 5, 10)
                self.assertEqual(result.status, Status.SOLVER_FAILURE)
                self.assertIsNone(result.position_m)

    def test_expiry_outside_the_representable_horizon(self):
        row = replace(exact_rows()[0], time_ns=MAX_TIME_NS)
        self.assertEqual(
            [tick for tick, _ in replay_estimates((row,), MAX_TIME_NS, 10)],
            [0, MAX_TIME_NS],
        )

    def test_comparison_reports_errors_only_for_valid_estimates(self):
        script = Path(__file__).with_name("compare_range_fixtures.py")
        with tempfile.TemporaryDirectory() as directory:
            exact = Path(directory) / "exact.csv"
            biased = Path(directory) / "biased.csv"
            generate(exact, None)
            generate(biased, 7)
            report = subprocess.run(
                [sys.executable, "-B", str(script), str(exact), str(biased)],
                check=True, capture_output=True, text=True,
            ).stdout
        rows = list(csv.DictReader(io.StringIO(report)))
        self.assertEqual([(row["fixture"], int(row["evaluationTimeNs"])) for row in rows],
                         [(label, tick) for label in ("exact", "biased") for tick in (0, 5, 16)])
        for row in rows:
            if row["evaluationTimeNs"] == "16":
                self.assertEqual((row["status"], row["observationTimeNs"], row["residualM"], row["errorM"]),
                                 ("insufficient", "", "", ""))
            else:
                self.assertEqual(row["status"], "valid")
                residual, error = (float(row[field]) for field in ("residualM", "errorM"))
                if row["fixture"] == "exact":
                    self.assertEqual((residual, error), (0, 0))
                else:
                    self.assertGreater(residual, 0)
                    self.assertGreater(error, 0)
