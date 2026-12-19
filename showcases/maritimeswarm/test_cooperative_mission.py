import unittest

from cooperative_mission import PROFILES, auction, avoid, charge, closest_approach, merge_samples, propulsion


class CooperativeMissionTest(unittest.TestCase):
    def test_six_profiles_and_water_speed(self):
        self.assertEqual(len(PROFILES), 6)
        p = PROFILES["auv"]
        self.assertEqual(propulsion(p, [1, 0], [1, 0]), 2)
        self.assertEqual(propulsion(p, [3, 0], [1, 0]), 3)
        with self.assertRaises(ValueError):
            propulsion(p, [4, 0], [1, 0])

    def test_charge_ramp_and_cap(self):
        self.assertEqual(charge(10, 100, 4, 0, 4, 1), 22)
        self.assertEqual(charge(95, 100, 4, 0, 4, 1), 100)

    def test_delayed_and_lost_bids(self):
        bids = [dict(vehicle="a", job="x", cost=1), dict(vehicle="b", job="x", cost=2),
                dict(vehicle="a", job="y", cost=3)]
        self.assertEqual(auction(bids, 0, 0, 1), [])
        self.assertEqual(auction(bids, 1, 2, 1), [])
        self.assertEqual(auction(bids, 1, 1, 1), [bids[0]])

    def test_closest_approach_and_communication(self):
        self.assertEqual(closest_approach([0, 0], [1, 0], [5, -5], [0, 1], 10), (5, 0))
        denied = avoid([0, 0], [1, 0], [5, -5], [0, 1], 10, 2, False)
        accepted = avoid([0, 0], [1, 0], [5, -5], [0, 1], 10, 2, True)
        self.assertFalse(denied["safe"])
        self.assertTrue(accepted["safe"])
        self.assertEqual(accepted["action"], "stop")

    def test_map_identity_conflict(self):
        samples = [dict(vehicle="a", sequence=0, cell="x", value=4),
                   dict(vehicle="b", sequence=0, cell="x", value=6)]
        self.assertEqual(merge_samples(samples + samples), {"x": 5})
        with self.assertRaises(ValueError):
            merge_samples(samples + [dict(samples[0], value=10)])


if __name__ == "__main__":
    unittest.main()
