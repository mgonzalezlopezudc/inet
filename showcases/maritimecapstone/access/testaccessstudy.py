import unittest

from accessstudy import NS, choose_access, clearance, propagate


class AccessTest(unittest.TestCase):
    def test_quality_boundary(self):
        self.assertEqual(choose_access(10, 9, 0.9), "Probe")
        self.assertEqual(choose_access(10, 8, 0.9), "Reserved")
        for args in [(0, 0, 0.9), (3, 4, 0.9), (3, 2, float("nan"))]:
            with self.assertRaises(ValueError):
                choose_access(*args)

    def test_receiver_overlap(self):
        # The emissions are disjoint, but the more distant sender starts first.
        first, second = (0, 20_000_000), (30_000_000, 50_000_000)
        receiver = (0, 0, 0)
        self.assertEqual(clearance(first, second), 10_000_000)
        far = propagate(first, (0, 0, -60), receiver, 1500)
        near = propagate(second, (0, 15, 0), receiver, 1500)
        self.assertEqual(clearance(far, near), -20_000_000)
        self.assertEqual(clearance((0, NS), (NS, 2 * NS)), 0)


if __name__ == "__main__":
    unittest.main()
