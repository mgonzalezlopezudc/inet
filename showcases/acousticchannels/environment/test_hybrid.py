# SPDX-License-Identifier: LGPL-3.0-or-later
import unittest
from hybrid import induction, negotiate


class HybridTest(unittest.TestCase):
    def test_setup_and_fallback(self):
        samples = [dict(timeS=i, opticalAvailable=ready, acousticFeasible=acoustic)
                   for i, ready, acoustic in [(0, True, True), (1, True, True),
                                              (2, True, True), (3, False, True),
                                              (4, True, False), (6, True, False)]]
        result = negotiate(samples, 2)
        self.assertEqual([r["bearer"] for r in result],
                         ["acoustic", "acoustic", "optical", "acoustic", "none", "optical"])
        self.assertEqual(result[4]["opticalState"], "negotiating")

    def test_induction_scaling(self):
        base = induction(1, .01, 2, 1, 1, 1000, 1, 10)
        double_current = induction(1, .01, 2, 1, 1, 1000, 2, 10)
        self.assertAlmostEqual(double_current["idealLoadPowerW"] / base["idealLoadPowerW"], 4)
        with self.assertRaises(ValueError):
            induction(1, 1, 2, 1, 1, 1000, 1, 10)


if __name__ == "__main__":
    unittest.main()
