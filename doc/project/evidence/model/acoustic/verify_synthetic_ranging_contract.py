# SPDX-License-Identifier: LGPL-3.0-or-later

"""Check arithmetic and handoff vectors for the static synthetic tank."""

import unittest
from fractions import Fraction
from math import dist
from pathlib import Path
import sys
from xml.etree import ElementTree as ET

sys.path.insert(0, str(Path(__file__).resolve().parents[5] / "examples" / "syntheticacousticranging"))

from estimate_static_position import Status, evaluate_snapshot
from lab_fixture import FIXTURE_FRAME, FIXTURE_GEOMETRY
from range_trace import MAX_TIME_NS, RangeObservation


def two_leg_interval(initiator_elapsed_ns, responder_elapsed_ns, initiator_rate, responder_rate):
    if initiator_elapsed_ns <= 0 or responder_elapsed_ns < 0 or initiator_rate <= 0 or responder_rate <= 0:
        raise ValueError("elapsed intervals and clock rates are outside the contract")
    elapsed = Fraction(initiator_elapsed_ns, initiator_rate)
    turnaround = Fraction(responder_elapsed_ns, responder_rate)
    if elapsed <= turnaround:
        raise ValueError("nonpositive interval after turnaround correction")
    return elapsed - turnaround


def matches_reply(pending, received, deadline_ns, complete_ns, clock_continuous, decoded):
    return pending is not None and pending == received and complete_ns < deadline_ns and clock_continuous and decoded


def depth_row(estimate, frame, surface_z_m, oldest_ns, now_ns, max_age_ns):
    if estimate.frame_id != frame:
        raise ValueError("estimator and relay frames must match")
    if estimate.status is not Status.VALID:
        return ET.Element("withdraw", {"timeNs": str(now_ns)})
    if not (0 <= oldest_ns <= estimate.observation_time_ns <= now_ns <= MAX_TIME_NS and max_age_ns > 0):
        raise ValueError("invalid timestamps in a valid estimate")
    expiry_ns = oldest_ns + max_age_ns + 1
    if not now_ns < expiry_ns <= MAX_TIME_NS:
        raise ValueError("estimate has no representable future validity tick")
    z_m = Fraction(str(estimate.position_m[2]))
    depth_mm = 1000 * (surface_z_m - z_m)
    if not 0 <= depth_mm <= (1 << 32) - 1:
        raise ValueError("depth outside the DBR positive-down domain")
    rounded_depth_mm = int(depth_mm + Fraction(1, 2))
    return ET.Element(
        "estimate",
        {"timeNs": str(now_ns), "depthMm": str(rounded_depth_mm), "validUntilNs": str(expiry_ns)},
    )


class SyntheticRangingContractTests(unittest.TestCase):
    def test_scales_both_endpoints_independently(self):
        vectors = (
            (100_000_000, 60_000_000, 1, 1),
            (70_000_000, 60_000_000, 1, 2),
            (200_000_000, 60_000_000, 2, 1),
            (140_000_000, 60_000_000, 2, 2),
        )
        for vector in vectors:
            with self.subTest(vector=vector):
                self.assertEqual(two_leg_interval(*vector), 40_000_000)

    def test_equal_rate_ratio_cannot_establish_absolute_time_scale(self):
        intervals = (100_000_000, 60_000_000)
        self.assertEqual(two_leg_interval(*intervals, 1, 1), 40_000_000)
        self.assertEqual(two_leg_interval(*intervals, 2, 2), 20_000_000)

    def test_late_radio_commit_changes_the_reconstructed_interval(self):
        self.assertEqual(two_leg_interval(110_000_000, 60_000_000, 1, 1), 50_000_000)
        self.assertEqual(two_leg_interval(110_000_000, 70_000_000, 1, 1), 40_000_000)
        with self.assertRaises(ValueError):
            two_leg_interval(60_000_000, 60_000_000, 1, 1)

    def test_reply_identity_after_restart_and_exclusive_deadline(self):
        request = (7, 42)  # configured peer and instance-lifetime sequence
        self.assertTrue(matches_reply(request, request, 480, 479, True, True))
        invalid = (
            (None, request, 480, 479, True, True),
            (request, (7, 41), 480, 479, True, True),
            (request, (8, 42), 480, 479, True, True),
            (request, request, 480, 480, True, True),
            (request, request, 480, 479, False, True),
            (request, request, 480, 479, True, False),
        )
        for vector in invalid:
            with self.subTest(vector=vector):
                self.assertFalse(matches_reply(*vector))

    def test_dbr_expiry_uses_oldest_contributor_and_excludes_stale_estimate(self):
        # Truth appears only in stimulus generation.
        sensor = (1, 1, 1)
        observations = tuple(
            RangeObservation(FIXTURE_FRAME, name, 0 if name == "origin" else 5, dist(sensor, position), True)
            for name, position in FIXTURE_GEOMETRY
        )
        estimate = evaluate_snapshot(observations, 5, 10)
        self.assertEqual(estimate.observation_time_ns, 5)
        row = depth_row(estimate, FIXTURE_FRAME, Fraction(5), 0, 5, 10)
        self.assertEqual(row.tag, "estimate")
        self.assertEqual(row.attrib, {"timeNs": "5", "depthMm": "4000", "validUntilNs": "11"})
        self.assertIs(evaluate_snapshot(observations, 10, 10).status, Status.VALID)
        self.assertIs(evaluate_snapshot(observations, 11, 10).status, Status.INSUFFICIENT)
        stale = depth_row(evaluate_snapshot(observations, 11, 10), FIXTURE_FRAME, Fraction(5), 0, 11, 10)
        self.assertEqual((stale.tag, stale.attrib), ("withdraw", {"timeNs": "11"}))
        with self.assertRaises(ValueError):
            depth_row(estimate, "different-frame", Fraction(5), 0, 5, 10)
        with self.assertRaises(ValueError):
            depth_row(estimate, FIXTURE_FRAME, Fraction(0), 0, 5, 10)
        with self.assertRaises(ValueError):
            depth_row(estimate, FIXTURE_FRAME, Fraction(5), 0, 5, MAX_TIME_NS)


if __name__ == "__main__":
    unittest.main()
