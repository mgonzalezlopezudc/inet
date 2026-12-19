# SPDX-License-Identifier: LGPL-3.0-or-later
import math
import unittest

from atlas import atlas, ground_ecef_m, routes


class AtlasTest(unittest.TestCase):
    def test_occlusion_and_next_hop(self):
        station = ground_ecef_m(0, 0)
        sats = [tuple(x * 1.15 for x in ground_ecef_m(0, lng)) for lng in (0, 40, 180)]
        direct = routes(sats, [station], 10, False)
        routed = routes(sats, [station], 10)
        self.assertEqual(direct[0], routed[0])
        self.assertTrue(math.isinf(direct[1][0]))
        self.assertEqual(routed[1][1:], (0, 0))
        self.assertTrue(math.isinf(routed[2][0]))

    def test_matched_samples(self):
        direct = atlas(samples=3, grid=30, crosslinks=False)
        routed = atlas(samples=3, grid=30)
        for a, b in zip(direct["cells"], routed["cells"]):
            self.assertLessEqual(a["coverage"], b["coverage"])
            self.assertGreaterEqual(a["outage_s"], b["outage_s"])
            for c in (a, b):
                self.assertEqual(c["delay_ms"] is None, c["coverage"] == 0)
                self.assertLessEqual(c["outage_s"], 540)
