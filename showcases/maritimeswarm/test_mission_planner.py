import unittest

from mission_planner import plan


class MissionPlannerTest(unittest.TestCase):
    def test_drag_and_current(self):
        scenario = dict(power_w=0, load_w=1, charge_w=2, drag_w_per_mps3=0.125,
                        mules=[dict(id="a", depot=[0, 0], speed=2, energy=20, capacity=20)],
                        jobs=[dict(id="j", position=[3, 0], release=0, deadline=3)])
        along = plan(scenario | dict(current_mps=[1, 0]))[0]
        self.assertEqual((along["arrival"], along["returned"], along["energy_used"]), (1, 4, 8))
        cross = plan(scenario | dict(current_mps=[0, 1]))[0]
        self.assertAlmostEqual(cross["arrival"], 3 ** 0.5)
        self.assertIsNone(plan(scenario | dict(current_mps=[2, 0]))[0]["mule"])

    def test_invalid_inputs(self):
        mule = dict(id="a", depot=[0, 0], speed=1, energy=20, capacity=20)
        job = dict(id="a", position=[2, 0], release=0, deadline=3)
        scenario = dict(power_w=1, load_w=1, charge_w=2, mules=[mule], jobs=[job])
        for update in (dict(mules=[mule, mule]), dict(jobs=[job, job]),
                       dict(jobs=[dict(job, release=-1)]), dict(jobs=[dict(job, deadline=float("nan"))]),
                       dict(mules=[dict(mule, speed=0)]), dict(charge_w=float("inf")),
                       dict(jobs=[dict(job, position=[2, float("nan")])])):
            with self.subTest(update=update), self.assertRaises(ValueError):
                plan(scenario | update)

    def test_deadlines_ties_and_recharge(self):
        scenario = dict(power_w=1, load_w=1, charge_w=2,
                        mules=[dict(id="b", depot=[0, 0], speed=1, energy=20, capacity=20),
                               dict(id="a", depot=[0, 0], speed=1, energy=20, capacity=20)],
                        jobs=[dict(id="later", position=[2, 0], release=0, deadline=10),
                              dict(id="early", position=[2, 0], release=0, deadline=3),
                              dict(id="missed", position=[2, 0], release=0, deadline=3)])
        result = plan(scenario)
        self.assertEqual([(r["job"], r["mule"]) for r in result],
                         [("early", "a"), ("missed", "b"), ("later", "a")])
        self.assertEqual(result[0]["energy_used"], 8)
        self.assertEqual(result[2]["start"], 8)

    def test_insufficient_energy_and_deadline(self):
        scenario = dict(power_w=2, load_w=1, charge_w=1,
                        mules=[dict(id="a", depot=[0, 0], speed=1, energy=5, capacity=20)],
                        jobs=[dict(id="energy", position=[1, 0], release=0, deadline=2),
                              dict(id="deadline", position=[1, 0], release=0, deadline=0.5)])
        self.assertTrue(all(r["mule"] is None for r in plan(scenario)))


if __name__ == "__main__":
    unittest.main()
