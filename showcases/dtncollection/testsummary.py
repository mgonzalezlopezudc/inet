# SPDX-License-Identifier: LGPL-3.0-or-later

from decimal import Decimal
import unittest

from summarize import age_statistics, stored_byte_seconds


class CollectionSummaryTest(unittest.TestCase):
    def test_delivery(self):
        covered, mean = age_statistics(Decimal(1), Decimal(25), Decimal(45))
        self.assertEqual(covered / 45, Decimal(20) / 45)
        self.assertEqual(mean, 34)
        self.assertEqual(age_statistics(1, None, 45), (0, None))
        for arrival in (0, 45):
            with self.assertRaises(ValueError):
                age_statistics(1, arrival, 45)

    def test_storage(self):
        self.assertEqual(stored_byte_seconds(59, 10, 2000000010), 118)
        self.assertIsNone(stored_byte_seconds(59, 10, None))
        with self.assertRaises(ValueError):
            stored_byte_seconds(59, 12, 11)
