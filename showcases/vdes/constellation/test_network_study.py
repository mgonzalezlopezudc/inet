# SPDX-License-Identifier: LGPL-3.0-or-later
import json
from pathlib import Path
import unittest

from network_study import available, earth_clear, position, received_power_dbm, simulate
from fleet_study import scenario


class NetworkStudyTest(unittest.TestCase):
    def setUp(self):
        self.config = json.loads(Path(__file__).with_name("network-study.json").read_text())

    def test_scheduled_paths_and_priorities(self):
        result = simulate(self.config)
        self.assertEqual(result["delivered"], {"ais": 1, "asm": 2, "wifi-data": 5, "cell-data": 5, "sat-record": 7})
        sends = [e for e in result["events"] if e["event"] == "transmitted"]
        self.assertEqual([e["technology"] for e in sends if e["packet"] == "sat-record"],
                         ["VDE-SAT", "inter-satellite", "satellite-ground", "broadband"])

    def test_missing_contact_and_terrain(self):
        self.config["links"][2]["windows"] = []
        self.config["links"][4]["terrain_loss_db"] = 200
        result = simulate(self.config)
        self.assertEqual(result["delivered"], {"wifi-data": 5, "cell-data": 5})
        self.assertEqual(result["discarded"], {"ais": "expired", "asm": "expired"})
        self.assertIn("sat-record", result["retained"])

    def test_shared_beam_and_overflow(self):
        self.config["nodes"]["vessel"]["queue_packets"] = 1
        result = simulate(self.config)
        self.assertEqual(result["discarded"]["ais"], "queue_full")
        self.assertEqual(result["discarded"]["asm"], "queue_full")
        transmissions = [e for e in result["events"] if e["event"] == "transmitted"]
        self.assertEqual(len([e for e in transmissions if e["time_s"] == 2]), 1)

    def test_loss_budget_and_bad_route(self):
        self.assertAlmostEqual(received_power_dbm(1000, 162e6, 30) -
                               received_power_dbm(1000, 162e6, 30, loss_db=20), 20)
        self.config["packets"][0]["route"] = ["vessel", "ground"]
        with self.assertRaisesRegex(ValueError, "matching link"):
            simulate(self.config)

    def test_invalid_budget_and_duplicate_resource(self):
        self.config["links"][0]["frequency_hz"] = float("nan")
        with self.assertRaisesRegex(ValueError, "link budget"):
            simulate(self.config)
        self.config["links"][0]["frequency_hz"] = 157e6
        self.config["links"][0]["resources"] = ["beam0", "beam0"]
        with self.assertRaisesRegex(ValueError, "repeats"):
            simulate(self.config)

    def test_intersatellite_earth_occlusion(self):
        self.assertTrue(earth_clear((7e6, 0, 0), (7e6, 1e5, 0)))
        self.assertFalse(earth_clear((7e6, 0, 0), (-7e6, 0, 0)))

    def test_forecast_chooses_alternate_when_coast_is_blocked(self):
        packet = {"id": "choice", "class": "observation", "created_s": 0, "deadline_s": 12,
                  "bytes": 64, "routes": [["vessel", "shore"], ["vessel", "wifi", "shore"]]}
        self.config["packets"] = [packet]
        result = simulate(self.config)
        self.assertEqual(result["delivered"]["choice"], 1)
        self.config["links"][4]["terrain_loss_db"] = 200
        result = simulate(self.config)
        self.assertEqual(result["delivered"]["choice"], 5)
        event = result["events"][0]
        self.assertEqual(event["route"], ["vessel", "wifi", "shore"])

    def test_population_study(self):
        counts = {}
        for satellites in (2, 4):
            for stations in (1, 2):
                result = simulate(scenario(satellites, stations))
                self.assertEqual(result["offered"], 12)
                counts[satellites, stations] = len(result["delivered"])
        self.assertGreater(counts[4, 2], counts[2, 1])
        with self.assertRaises(ValueError):
            scenario(0, 1)

    def test_beam_footprint_and_same_channel_interference(self):
        beam = dict(latitude_deg=0, longitude_deg=0, half_angle_deg=10,
                    interference_radius_deg=5, channel="A")
        base = self.config["links"][2].copy()
        base.update(windows=[[0, 12]], resources=[], beam=beam, min_elevation_deg=-90)
        nodes = self.config["nodes"]
        nodes["ground2"] = dict(type="ground", latitude_deg=0, longitude_deg=1)
        pos = {name: position(node, 0) for name, node in nodes.items()}
        self.assertTrue(available(base, nodes, 0, pos))
        outside = dict(base, beam=dict(beam, longitude_deg=40))
        self.assertFalse(available(outside, nodes, 0, pos))
        second = dict(base, to="ground2", beam=dict(beam, longitude_deg=1))
        self.config["links"] = [base, second]
        self.config["packets"] = [
            dict(id="a", **{"class": "AIS"}, created_s=0, deadline_s=2, bytes=64, route=["sat1", "ground"]),
            dict(id="b", **{"class": "ASM"}, created_s=0, deadline_s=2, bytes=64, route=["sat1", "ground2"])]
        result = simulate(self.config)
        self.assertEqual(len([e for e in result["events"] if e["event"] == "interference"]), 4)
        self.assertEqual(result["delivered"], {})
        second["beam"] = dict(second["beam"], channel="B")
        self.assertEqual(len(simulate(self.config)["delivered"]), 2)


if __name__ == "__main__":
    unittest.main()
