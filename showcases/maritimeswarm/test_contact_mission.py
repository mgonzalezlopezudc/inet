import unittest

from contact_mission import Dock, choose_path, example


class ContactMissionTest(unittest.TestCase):
    def test_deadline_energy_and_completion(self):
        data = example()
        self.assertEqual(data["base"]["selected"], "long-early")
        self.assertEqual(data["limited_energy"]["selected"], "short-late")
        self.assertEqual(data["dock_remaining_j"], 40)

    def test_head_current_and_contact_boundaries(self):
        path = [dict(id="p", points=[[0, 0], [8, 0]], offload_s=1, contacts=[[5, 6]])]
        params = dict(start=0, deadline=6, energy=100, reserve=0, propulsion_w=1, hotel_w=0,
                      drag_w_per_mps3=0, through_water_speed=2)
        result = choose_path(path, **params, current=[0, 0])
        self.assertEqual(result["selected"], "p")
        self.assertEqual(result["paths"][0]["completion"], 6)
        self.assertIsNone(choose_path(path, **params, current=[-1, 0])["selected"])
        self.assertIsNone(choose_path(path, **params, current=[0, 2])["selected"])

    def test_dock_timeout_and_full_capacity(self):
        d = Dock(10, 4)
        d.request(0, 2)
        with self.assertRaisesRegex(ValueError, "no live request"):
            d.grant(2)
        self.assertEqual(d.state, "timed_out")
        d.request(3, 5)
        d.grant(4)
        d.arrive(5)
        self.assertEqual(d.undock(9, 3), 10)
        self.assertEqual(d.state, "idle")
        with self.assertRaises(ValueError):
            d.advance(8)


if __name__ == "__main__":
    unittest.main()
