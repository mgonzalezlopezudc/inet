# SPDX-License-Identifier: LGPL-3.0-or-later
import unittest
from types import SimpleNamespace

from encounters import closest, history, relative
from measurements import Track


class EncounterTest(unittest.TestCase):
    def test_lead_bounds(self):
        self.assertEqual(closest((20, 1), (10, 1), 10, 30), (10, 1))
        self.assertEqual(closest((20, 0), (10, 0), 10, 5), (5, 5))
        self.assertEqual(closest((10, 0), (20, 0), 10, 30), (0, 20))
        self.assertEqual(closest((0, 1), (0, 1), 10, 30), (0, 1))

    def test_history(self):
        def sample(t, source, longitude, status=1):
            return Track(1, source, t, status, 1, 0, longitude, 0, longitude)
        first = sample(0, 2, 179.999)
        second = sample(0, 3, -179.999)
        self.assertAlmostEqual(relative(first, second)[0], 222.39, places=2)
        samples = [first, second, sample(10, 2, 179.999), sample(10, 3, -180)]
        run = SimpleNamespace(scale=0, records={"TRACK": samples})
        row, = history(run)
        self.assertAlmostEqual(row["lead_s"], 10)
        self.assertAlmostEqual(row["upper_at_lead_m"], 33)
        samples[-1] = samples[-1]._replace(status=2)
        self.assertEqual(list(history(run)), [])
