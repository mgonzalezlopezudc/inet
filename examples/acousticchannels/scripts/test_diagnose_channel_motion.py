# SPDX-License-Identifier: LGPL-3.0-or-later

from decimal import Decimal
from pathlib import Path
import unittest

from diagnose_channel_motion import delay_spread, frequency_shift
from validate_channel_dataset import DatasetError, reduce_taps


class ChannelMotionTest(unittest.TestCase):
    def test_equal_power_two_tap_oracle(self):
        self.assertEqual(reduce_taps([(".100", ".25"), (".104", ".25")]),
                         (Decimal(".100"), Decimal(".5"), Decimal(".002")))

    def test_qualified_bellhop_exports(self):
        data = Path(__file__).resolve().parents[1] / "data/bellhop"
        self.assertEqual(delay_spread(data / "direct.arr", 0, 0, 0)[2], 0)
        first, _, rms = delay_spread(data / "surface.arr", 0, 0, 0)
        self.assertEqual(first, Decimal(".100000001"))
        self.assertAlmostEqual(float(rms), .000442466, places=7)
        with self.assertRaises(DatasetError):
            delay_spread(data / "surface.arr", 0, 0, 1)

    def test_positive_negative_and_stationary_shift(self):
        def shift(start_delay, end_delay):
            return frequency_shift(Decimal("12000"), Decimal(0), Decimal(1),
                                   Decimal(start_delay), Decimal(end_delay))

        # A 12,000-cycle departure interval takes 1.001 or .999 s at arrival.
        self.assertEqual(shift(".100", ".101"), Decimal("-12") / Decimal("1.001"))
        self.assertEqual(shift(".100", ".099"), Decimal("12") / Decimal(".999"))
        self.assertEqual(shift(".100", ".100"), 0)

    def test_invalid_arrival_mapping(self):
        for values in [("12000", "0", "1", "1.1", ".1"),
                       ("12000", "1", "1", ".1", ".1"),
                       ("NaN", "0", "1", ".1", ".1")]:
            with self.subTest(values=values), self.assertRaises(DatasetError):
                frequency_shift(*map(Decimal, values))
