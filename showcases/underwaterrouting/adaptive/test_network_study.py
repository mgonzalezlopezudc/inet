import unittest

from network_study import (Neighbors, choose_relay, cooperative_example, estimate_clock,
                           estimate_remote_rate, forward, run, timestamp_exchange,
                           range_from_exchange, position_from_ranges)


class StudyTest(unittest.TestCase):
    def test_clock(self):
        offset, rate = estimate_clock([(0, 2), (10, 12.1), (20, 22.2)])
        self.assertAlmostEqual(offset, 2)
        self.assertAlmostEqual(rate, 1.01)
        with self.assertRaises(ValueError):
            estimate_clock([(1, 2), (1, 3)])

    def test_routing(self):
        neighbors = [dict(id="a", depth=10, uncertainty=6, energy=1, cost=.1, probability=1),
                     dict(id="b", depth=30, uncertainty=1, energy=1, cost=.1, probability=1)]
        self.assertEqual(choose_relay(neighbors, 5)["id"], "b")
        self.assertIsNone(choose_relay(neighbors, 0))

    def test_two_way_ranging_and_position(self):
        anchors = [(0, 0), (100, 0), (0, 100), (100, 100)]
        from math import hypot
        ranges = []
        for x, y in anchors:
            distance = hypot(30-x, 40-y)
            exchange = timestamp_exchange(1, distance, 1500, 2, 1.01, .1)
            estimated = range_from_exchange(exchange, 1.01, 1500)
            self.assertAlmostEqual(estimated, distance)
            ranges.append((x, y, estimated))
        x, y = position_from_ranges(ranges)
        self.assertAlmostEqual(x, 30)
        self.assertAlmostEqual(y, 40)
        with self.assertRaises(ValueError):
            position_from_ranges([(0, 0, 1), (1, 0, 1), (2, 0, 1)])

    def test_clock_rate_from_exchanged_durations(self):
        samples = [timestamp_exchange(i, 100, 1500, 7, 1.01, delay)
                   for i, delay in enumerate((.05, .1, .2))]
        self.assertAlmostEqual(estimate_remote_rate(samples), 1.01)
        with self.assertRaises(ValueError):
            estimate_remote_rate([samples[0], samples[0]])

    def test_discovery_expiry_and_refresh(self):
        table = Neighbors(5)
        table.beacon("east", 0)
        table.beacon("west", 0)
        table.beacon("west", 4)
        self.assertEqual(table.available(4), ["east", "west"])
        self.assertEqual(table.available(5), ["west"])
        self.assertEqual(table.available(9), [])
        with self.assertRaises(ValueError):
            table.beacon("west", 3)

    def test_cooperative_forwarding_and_energy(self):
        table = Neighbors(5)
        table.beacon("a", 0)
        table.beacon("b", 0)
        relays = [dict(id="a", depth=10, uncertainty=1, energy=1.3, cost=1, probability=1),
                  dict(id="b", depth=20, uncertainty=1, energy=1.3, cost=1, probability=1)]
        delivered = set()
        events = forward((42, 0), 1, table, relays, {"a": False, "b": True}, delivered, True)
        self.assertEqual([(e["relay"], e["success"]) for e in events], [("a", False), ("b", True)])
        self.assertEqual(delivered, {(42, 0)})
        self.assertEqual([r["energy"] for r in relays], [0, 0])
        self.assertEqual(forward((42, 0), 1, table, relays, {"a": True, "b": True}, delivered, True), [])
        self.assertEqual(forward((42, 1), 1, table, relays, {"a": True, "b": True}, delivered, True), [])
        relays[0]["energy"] = 1.1
        self.assertEqual(forward((42, 1), 1, table, relays, {"a": True, "b": True}, delivered, True), [])

    def test_distributed_position(self):
        result = cooperative_example()
        self.assertEqual(result["first_fix"], [0, 100])
        self.assertAlmostEqual(result["peer_fix"][0], 30)
        self.assertAlmostEqual(result["peer_fix"][1], 40)

    def test_reproducibility_and_controls(self):
        adaptive = run(0)
        fixed = run(0, False)
        self.assertEqual(run(0), adaptive)
        self.assertEqual(adaptive["offered"], fixed["offered"])
        self.assertTrue(any(event["mode"] == "reserved" for event in adaptive["events"]))
        self.assertTrue(all(event["mode"] == "aloha" for event in fixed["events"]))
        self.assertTrue(all(abs(event.get("clock_error_s", 0)) < 1e-10 for event in adaptive["events"]))
        self.assertTrue(all(event.get("relay") != "east" for event in adaptive["events"]
                            if 50 <= event["time"] < 90))
        with self.assertRaises(ValueError):
            run(1, count=0)


if __name__ == "__main__":
    unittest.main()
