import json
from pathlib import Path
import unittest

from mission_control import simulate


class MissionControlTest(unittest.TestCase):
    def setUp(self):
        self.scenario = json.loads(Path(__file__).with_name("collection.json").read_text())

    def test_interruption_reassignment_and_commands(self):
        events = json.loads(Path(__file__).with_name("mission_events.json").read_text())
        result = simulate(self.scenario, events)
        kinds = [entry["event"] for entry in result["events"]]
        self.assertIn("interrupted", kinds)
        self.assertIn("acknowledged", kinds)
        self.assertIn("duplicate", kinds)
        self.assertIn("expired", kinds)
        collected = [e["job"] for e in result["events"] if e["event"] == "collected"]
        self.assertEqual(sorted(collected), ["eastSensor", "sensor"])
        self.assertEqual(result["pending"], [])

    def test_missing_vehicle_fails(self):
        with self.assertRaisesRegex(ValueError, "unknown mule"):
            simulate(self.scenario, [{"time": 0, "type": "failure", "mule": "missing"}])

    def test_heartbeat_timeout_interrupts_the_active_job(self):
        events = [{"time": 0, "type": "replan"},
                  {"time": 1, "type": "heartbeat", "mule": "dataMule"},
                  {"time": 2, "type": "heartbeatCheck", "mule": "dataMule", "timeout": 2},
                  {"time": 3, "type": "heartbeatCheck", "mule": "dataMule", "timeout": 2},
                  {"time": 25, "type": "repair", "mule": "dataMule"},
                  {"time": 40, "type": "replan"}]
        result = simulate(self.scenario, events)
        self.assertIn({"time": 3, "event": "heartbeatLost", "mule": "dataMule"}, result["events"])
        self.assertIn({"time": 3, "event": "interrupted", "job": "sensor", "mule": "dataMule"}, result["events"])
        self.assertNotIn("dataMule", result["disabled"])

    def test_expired_command_cannot_change_deadline(self):
        result = simulate(self.scenario, [{"time": 1, "type": "command", "id": "x",
                                          "expires": 1, "job": "sensor", "deadline": 100}])
        self.assertEqual(result["events"][0]["event"], "expired")


if __name__ == "__main__":
    unittest.main()
