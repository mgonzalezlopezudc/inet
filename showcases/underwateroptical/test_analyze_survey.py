#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later

import unittest
from decimal import Decimal as D

from analyze_survey import measure


class ContactGoodputTest(unittest.TestCase):
    def setUp(self):
        self.offers = {0: (D(1), 30), 1: (D(2), 30), 2: (D(3), 30)}
        self.receipts = [(0, D(2), 30), (0, D(4), 30), (1, D(5), 30), (2, D(10), 30)]

    def test_merge_and_boundaries(self):
        stats = measure(self.offers, self.receipts, [(D(2), D(4)), (D(3), D(5))], D(10))
        self.assertEqual(stats["delivered"], 2)
        self.assertEqual(stats["contact_duration_s"], 3)
        self.assertEqual(stats["contact_fraction"], D("0.3"))
        self.assertEqual(stats["survey_goodput_Bps"], 6)
        self.assertEqual(stats["contact_goodput_Bps"], 10)
        self.assertEqual(stats["mean_delay_s"], 2)

    def test_empty_contacts_and_no_receipts(self):
        stats = measure(self.offers, self.receipts, [], D(10))
        self.assertIsNone(stats["contact_goodput_Bps"])
        self.assertEqual(stats["survey_goodput_Bps"], 6)
        stats = measure(self.offers, [], [(D(-1), D(20))], D(10))
        self.assertEqual(stats["contact_fraction"], 1)
        self.assertEqual(stats["contact_goodput_Bps"], 0)
        self.assertIsNone(stats["mean_delay_s"])

    def test_identity_validation(self):
        with self.assertRaisesRegex(ValueError, "unknown sequence"):
            measure(self.offers, [(3, D(2), 30)], [], D(10))
        with self.assertRaisesRegex(ValueError, "conflicts"):
            measure(self.offers, [(0, D(2), 29)], [], D(10))


if __name__ == "__main__":
    unittest.main()
