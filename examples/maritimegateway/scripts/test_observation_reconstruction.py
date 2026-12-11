# SPDX-License-Identifier: LGPL-3.0-or-later

import io
import struct
import unittest
from fractions import Fraction

from observation_reconstruction import read_samples, reconstruct
from test_observation_freshness import capture, sink


class ObservationReconstructionTest(unittest.TestCase):
    def setUp(self):
        self.samples = list(read_samples(io.StringIO(
            "timeNs,valueC\n1000000000,10\n2000000000,10.4\n3000000000,11\n"
            "4000000000,11\n5000000000,10.5\n6000000000,12\n")))

    def test_latest_value_at_each_sample_tick(self):
        events = [sink(0, 1, 2, payload=struct.pack("!BBQd", 1, 1, 0, 10)),
                  sink(1, 3, 4, payload=struct.pack("!BBQd", 1, 1, 2, 11)),
                  sink(2, 6, 6, payload=struct.pack("!BBQd", 1, 1, 5, 12))]
        events.append(sink(0, 1, 5, payload=struct.pack("!BBQd", 1, 1, 0, 10)))
        result = reconstruct(capture(events, {42: None}, 4), 42, self.samples)
        self.assertEqual(result["coverage"], Fraction(5, 6))
        self.assertEqual(result["definedSamples"], 5)
        self.assertAlmostEqual(result["maeC"], 0.38)

    def test_empty_undelivered_and_incomplete_cohorts(self):
        for samples, received, coverage in [([], 0, None), (self.samples, 0, 0), (self.samples, 1, None)]:
            result = reconstruct(capture([], {42: None}, received), 42, samples)
            self.assertEqual(result["coverage"], coverage)
            self.assertIsNone(result["maeC"])


if __name__ == "__main__":
    unittest.main()
