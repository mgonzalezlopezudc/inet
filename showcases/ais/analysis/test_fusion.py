import unittest

from fusion import fuse
from measurements import Admission, Delivery, Reception, Run, Station, Transmission


def fixture():
    return Run("fusion", 0, 0, 20, "ship", "*", False, {
        "STATION": [Station(1, "ship", 123, "classA", 1, 0),
                    Station(2, "coast", 234, "scripted", 0, 1),
                    Station(3, "satellite", 345, "scripted", 0, 1)],
        "ADMISSION": [Admission(1, 123, 1, 161975000, 1)],
        "TX": [Transmission(4, 1, 10, 161975000, 1, 2)],
        "RX": [Reception(4, 2, 20, 2, 3, 1, 1), Reception(4, 3, 30, 4, 5, 1, 1)],
        "DELIVERY": [Delivery(station, 123, 1, 161975000, t, t + 1, t + 1, 0, 600000, 0, 0)
                     for station, t in [(3, 4), (2, 2)]],
    })


class FusionTests(unittest.TestCase):
    def test_delayed_and_missing_feeds(self):
        run = fixture()
        result = fuse(run, feed_delays_s={"coast": 5})
        self.assertEqual(result["reports"][0]["first_tick"], 5)
        self.assertEqual(result["reports"][0]["feeds"], ["satellite", "coast"])
        self.assertEqual(fuse(run, dropped_feeds=["coast"])["duplicates"], 0)
        self.assertEqual(fuse(run, dropped_copies=[("coast", 4)])["reports"][0]["feeds"], ["satellite"])
        with self.assertRaisesRegex(ValueError, "unknown feed or transmission"):
            fuse(run, dropped_copies=[("coast", 999)])
        self.assertEqual(fuse(run, dropped_feeds=["coast", "satellite"])["unique"], 0)
        self.assertEqual(fuse(run, feed_delays_s={"coast": 100}, dropped_feeds=["satellite"])["unique"], 0)
        for delays in ({"coast": -1}, {"unknown": 1}, {"coast": 0.5}):
            with self.assertRaises(ValueError):
                fuse(run, feed_delays_s=delays)

    def test_older_report_arriving_late_does_not_replace_newer(self):
        run = fixture()
        run.records["ADMISSION"].append(Admission(1, 123, 1, 161975000, 6))
        run.records["TX"].append(Transmission(5, 1, 10, 161975000, 6, 7))
        run.records["RX"].append(Reception(5, 2, 20, 8, 9, 1, 1))
        run.records["DELIVERY"].append(Delivery(2, 123, 1, 161975000, 8, 9, 9, 600000, 600000, 0, 0))
        result = fuse(run, feed_delays_s={"satellite": 10},
                      dropped_copies=[("coast", 4)])
        self.assertEqual([r["first_tick"] for r in result["reports"]], [15, 9])
        self.assertEqual(result["final_tracks"][123]["latitude_deg"], 1)
        self.assertEqual(result["final_tracks"][123]["age_s"], 14)

    def test_duplicates_keep_first_arrival_and_original_age(self):
        result = fuse(fixture(), freshness_s=5, initial_error_m=2, speed_bound_mps=3)
        self.assertEqual((result["unique"], result["duplicates"]), (1, 1))
        self.assertEqual(result["reports"][0]["feeds"], ["coast", "satellite"])
        self.assertEqual(result["final_tracks"][123]["error_bound_m"], 59)
        self.assertAlmostEqual(result["fresh_fraction"], 3 / 20)
        self.assertAlmostEqual(result["mean_age_s"], 10.5)

    def test_conflicting_copies(self):
        run = fixture()
        deliveries = run.records["DELIVERY"]
        deliveries[1] = deliveries[1]._replace(longitude=0)
        with self.assertRaisesRegex(ValueError, "conflicting"):
            fuse(run)

    def test_invalid_fixes_and_unheard_sources_are_not_fresh(self):
        run = fixture()
        run.records["DELIVERY"] = [d._replace(latitude=54600000) for d in run.records["DELIVERY"]]
        result = fuse(run)
        self.assertIsNone(result["mean_age_s"])
        self.assertEqual((result["offered"], result["unique"], result["fresh_fraction"]), (1, 0, 0))

    def test_prior_receipts_and_bad_bounds(self):
        result = fuse(fixture(), start_s=10)
        self.assertEqual(result["offered"], 0)
        self.assertEqual(result["fresh_fraction"], 1)
        self.assertAlmostEqual(result["mean_age_s"], 14)
        for value in (float("nan"), -1, float("inf")):
            with self.assertRaises(ValueError):
                fuse(fixture(), initial_error_m=value)


if __name__ == "__main__":
    unittest.main()
