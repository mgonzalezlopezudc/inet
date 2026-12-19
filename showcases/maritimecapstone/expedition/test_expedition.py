import hashlib
import json
import math
from pathlib import Path
import tempfile
import unittest

from evidence import audit, calibrate
from missions import PROFILES, encounter, simulate
from ocean import Water, coverage, fit_loss, link
from relay import Relay, decode, encode


class Delivery(unittest.TestCase):
    def test_fragment_loss(self):
        for data in (b"", b"x", b"maritime", bytes(range(255))):
            for lost in range(3):
                parts = {k: v for k, v in enumerate(encode(data)) if k != lost}
                self.assertEqual(decode(parts, len(data)), data)
        with self.assertRaises(ValueError):
            decode({1: b"a"}, 2)

    def test_restart_expiry(self):
        with tempfile.TemporaryDirectory() as work:
            path = str(Path(work) / "relay.db")
            relay = Relay(path)
            relay.add(2, "alarm", 0, b"x")
            relay.db.close()
            relay = Relay(path)
            self.addCleanup(relay.db.close)
            self.assertEqual(relay.advance(19, {"a": (1, 10, False)}), 1)
            self.assertEqual(relay.advance(20, {}), 0)
            self.assertEqual(relay.events, [(20, 1, "expired", "")])

    def test_reverse_path(self):
        for available in (True, False):
            relay = Relay()
            self.addCleanup(relay.db.close)
            relay.add(1, "telemetry", 0, b"x")
            for t in range(6):
                relay.advance(t, {"a": (1, 1, False)}, available)
            self.assertEqual(len(relay.delivered), 1)
            self.assertEqual(sum(e[2] == "sent" for e in relay.events), 1 if available else 2)

    def test_priority_and_capacity(self):
        relay = Relay()
        self.addCleanup(relay.db.close)
        relay.add(1, "bulk", 0, b"aa")
        key = relay.add(2, "alarm", 1, b"aa")
        relay.advance(1, {"a": (1, 2, True), "b": (2, 2, False)})
        self.assertEqual([e[1] for e in relay.events[-2:]], [key, key])
        relay.advance(3, {})
        self.assertEqual(relay.delivered, {key: 3})


class Environment(unittest.TestCase):
    def test_campaign_split(self):
        with tempfile.TemporaryDirectory() as work:
            path = Path(work) / "measurements.csv"
            header = "range_m,loss_db,campaign,split\n"
            train = "1,12,A,train\n10,32,A,train\n100,52,A,train\n"
            path.write_text(header + train + "1000,73,A,test\n")
            with self.assertRaisesRegex(ValueError, "distinct"):
                calibrate(path)
            path.write_text(header + train + "1000,73,B,test\n")
            metadata = dict(instrument="fixture", source="synthetic", license="test",
                            version="1", channel="acoustic", sha256=hashlib.sha256(path.read_bytes()).hexdigest())
            path.with_suffix(".json").write_text(json.dumps(metadata))
            self.assertAlmostEqual(calibrate(path)["test_rmse_db"], 1)
            path.write_text(header + train)
            with self.assertRaisesRegex(ValueError, "digest"):
                calibrate(path)

    def test_timeline(self):
        run = simulate("Ocean Digital Twin", 0, duration=5)
        self.assertEqual(audit(run)["ticks"], 5)
        run["events"].insert(0, (0, 1, "ack", "synthetic"))
        with self.assertRaises(ValueError):
            audit(run)

    def test_constant_speed(self):
        water = Water(gradient=-0.004)
        _, depth, time = water.ray(60, 0, 1000)[-1]
        self.assertAlmostEqual(time, 1000 / water.speed(60))
        self.assertAlmostEqual(depth, 60)
        self.assertEqual(sum(map(sum, coverage(water)["cells"])), 31 * 201)
        with self.assertRaises(ValueError):
            Water(salinity=50).speed(20)

    def test_interference(self):
        water = Water()
        self.assertEqual(link(water, 0, 10, 0, [1, 2, 3]), link(water, 0, 10, 0, [6]))
        self.assertEqual(link(water, 0, 10, 0, [1e9])["state"], "acquisition")
        for offset, state in ((0, "lock"), (3, "tracking"), (6, "synchronization")):
            self.assertEqual(link(water, 0, 10, 0, offset=offset)["state"], state)

    def test_fit(self):
        result = fit_loss([(r, 12 + 20 * math.log10(r)) for r in (1, 2, 10, 100)])
        self.assertAlmostEqual(result["exponent"], 2)
        self.assertAlmostEqual(result["intercept_db"], 12)
        self.assertAlmostEqual(result["rmse_db"], 0)

    def test_encounter(self):
        self.assertEqual(encounter((10, 2, -1, 0), (0, 0, 0, 0)), (10, 2))
        self.assertEqual(encounter((3, 4, 1, 0), (0, 0, 1, 0)), (0, 5))

    def test_missions(self):
        self.assertEqual(len(PROFILES), 10)
        for name in PROFILES:
            for adaptive in (False, True):
                run = simulate(name, 0, adaptive)
                self.assertEqual(run, simulate(name, 0, adaptive))
                self.assertLessEqual(run["delivered"], run["offered"])
                for t, row in enumerate(run["history"]):
                    self.assertEqual(t, row["time"])
                    self.assertLessEqual(sum(v["mode"] == "dock" for v in row["vehicles"]), 1)
                    for v in row["vehicles"]:
                        self.assertTrue(0 <= v["energy"] <= PROFILES[name].get("battery", 600))


if __name__ == "__main__":
    unittest.main()
