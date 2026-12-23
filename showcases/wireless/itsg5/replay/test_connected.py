# SPDX-License-Identifier: LGPL-3.0-or-later
"""Focused checks for joining Cmdenv observations in the connected vehicle replay."""

from pathlib import Path
from tempfile import TemporaryDirectory
import unittest

from connected import fault_history, parse


WARNING = """\
0.81|VehiclePlatform.front.denm|Submitted DENM treeId=771 action=10/0 referenceTime=810 ms, active
0.810248|VehiclePlatform.rear.denm|Accepted DENM treeId=771 action=10/0 referenceTime=810 ms, active
0.810248|VehiclePlatform.source|BrakeCommand action=10/0 serial=1 generationMs=810 expiresMs=1810 cancel=0 deceleration=4.5
0.8105|VehiclePlatform.gateway|Gateway event=ingress canId=256 serial=1 payload=010000032a03e82d
"""
FORWARD = """\
0.8105|VehiclePlatform.ecu|ECU event=release job=1 kind=foreground data=010000032a03e82d
0.8105|VehiclePlatform.ecu|ECU event=start job=1 kind=foreground data=010000032a03e82d
0.811|VehiclePlatform.ecu|ECU event=finish job=1 kind=foreground data=010000032a03e82d
0.811|VehiclePlatform.gateway|Gateway event=forward canId=256 serial=1 payload=010000032a03e82d slot=3 channels=A ethernet=1
0.8111|VehiclePlatform.monitor|Ethernet monitor serial=1 payload=010000032a03e82d
0.812|VehiclePlatform.rear.mobility|SUMO requested speed rear 14.55 owner=VehiclePlatform.sink
0.812|VehiclePlatform.sink|BrakeActuation serial=1 generationMs=810 disposition=apply path=FlexRay channel=A slot=3
0.9|VehiclePlatform.sumoManager|SUMO set speed rear 14.55
"""
OUTAGE = "0.8105|VehiclePlatform.gateway|Gateway event=outage canId=256 serial=1 payload=010000032a03e82d\n"


def example(name, events, speed=15):
    return f"""\
Preparing for running configuration {name}, run #0...
0.8|VehiclePlatform.sumoManager|SUMO sample rear 20 10 90 15 0
0.8|VehiclePlatform.sumoManager|SUMO sample middle 50 10 90 15 0
0.8|VehiclePlatform.sumoManager|SUMO sample front 80 10 90 15 0
0.802|VehiclePlatform.front.cam|Generated CAM treeId=12 stationId=10
0.803|VehiclePlatform.rear.cam|Received CAM treeId=12 stationId=10
{events}0.9|VehiclePlatform.sumoManager|SUMO sample rear 21.5 10 90 15 0
1|VehiclePlatform.sumoManager|SUMO sample rear 22.95 10 90 {speed} 0
<!> Simulation time limit reached -- at t=1s, event #34
"""


class ReplayTest(unittest.TestCase):
    def read(self, text):
        with TemporaryDirectory() as directory:
            log = Path(directory) / "platform.log"
            log.write_text(text)
            return parse(log)

    def test_control_path_and_parallel_monitor(self):
        run = self.read(example("Domain", WARNING + FORWARD, 14.55))
        trace, = run["warnings"]
        self.assertEqual((trace["applied"], trace["submitted"]), (812, 900))
        self.assertEqual(trace["events"][-1]["t"], 1000)
        self.assertIn("14.55", trace["events"][-1]["label"])
        self.assertEqual([e["stage"] for e in trace["events"] if e["monitor"]], ["Ethernet"])
        self.assertEqual(run["observations"]["front"], [[803, 802, 80]])

    def test_outage_and_missing_evidence(self):
        dropped, = self.read(example("DomainOutage", WARNING + OUTAGE))["warnings"]
        self.assertEqual(dropped["status"], "Dropped · outage")
        self.assertNotIn("submitted", dropped)
        missing, = self.read(example("Domain", WARNING))["warnings"]
        self.assertEqual(missing["status"], "No actuator observation")
        self.assertEqual(self.read(example("NoWarning", ""))["warnings"], [])

    def test_only_accepted_copies_join_their_submission(self):
        events = WARNING.splitlines()[0] + "\n" + """\
0.8101|VehiclePlatform.front.denm|Submitted DENM treeId=772 action=10/0
0.8102|VehiclePlatform.middle.denm|Accepted DENM treeId=771 action=10/0
0.8103|VehiclePlatform.rear.denm|Ignoring DENM treeId=771 action=10/0
""" + WARNING.split("\n", 1)[1].replace("treeId=771", "treeId=772").replace("0.810248", "0.8104")
        first, retry = self.read(example("Domain", events))["warnings"]
        self.assertEqual(first["deliveries"], [[810.2, "middle"]])
        self.assertEqual([e["label"] for e in first["events"][1:]], ["Accepted by middle", "Ignored by rear"])
        self.assertNotIn("received", first)
        self.assertEqual(retry["deliveries"], [[810.4, "rear"]])
        self.assertEqual(retry["received"], 810.4)
        with self.assertRaisesRegex(ValueError, "inconsistent action"):
            self.read(example("Domain", events.replace("treeId=771 action=10/0", "treeId=771 action=11/0", 1)))

    def test_serial_wrap_does_not_match_old_copy(self):
        later = WARNING.replace("771", "772").replace("10/0", "11/0").replace("0.81", "0.82")
        later = later.replace("generationMs=810", "generationMs=820").replace("32a", "334")
        old = "0.84|VehiclePlatform.monitor|Ethernet monitor serial=1 payload=010000032a03e82d\n"
        new = "0.83|VehiclePlatform.monitor|Ethernet monitor serial=1 payload=010000033403e82d\n"
        early, late = self.read(example("Domain", WARNING + later + new + old))["warnings"]
        self.assertEqual([e["t"] for e in early["events"] if e["monitor"]], [840])
        self.assertEqual([e["t"] for e in late["events"] if e["monitor"]], [830])

    def test_unrelated_owner(self):
        events = WARNING + FORWARD.replace("owner=VehiclePlatform.sink", "owner=VehiclePlatform.driver")
        trace, = self.read(example("Domain", events))["warnings"]
        self.assertNotIn("submitted", trace)

    def test_submissions_share_traffic_step(self):
        queued = "0.822|VehiclePlatform.rear.mobility|SUMO requested speed rear 14.1 owner=VehiclePlatform.sink\n"
        submit = "0.9|VehiclePlatform.sumoManager|SUMO set speed rear 14.1\n"
        batch = FORWARD.replace("0.9|", queued + "0.9|") + submit
        trace, = self.read(example("Domain", WARNING + batch, 14.1))["warnings"]
        event, = (e for e in trace["events"] if e["stage"] == "SUMO")
        self.assertIn("2 targets · 14.55 m/s → 14.1 m/s", event["label"])
        with self.assertRaises(ValueError):
            self.read(example("Domain", WARNING + batch.replace("set speed rear 14.1", "set speed rear 10")))

    def test_incomplete_or_concatenated_runs(self):
        sample = example("Domain", WARNING + OUTAGE)
        for text in (sample.split("<!>")[0], sample + sample):
            with self.assertRaises(ValueError):
                self.read(text)

    def test_fault_annotations_need_matching_run_id(self):
        with TemporaryDirectory() as directory:
            path = Path(directory) / "Domain-#0.vec"
            path.write_text("version 3\nrun Domain-0-123\nattr seedset 0\nconfig *.sumoManager.sumoSeed 42\n"
                            "vector 694 VehiclePlatform.onboard.starA branchStateChanged:vector ETV\n"
                            "694\t316804\t0.805\t4\n694\t317000\t0.910\t5\n")
            self.assertEqual(fault_history(path, "Domain-0-123"),
                             [[805, "onboard.starA · branch 2 isolated"], [910, "onboard.starA · branch 2 enabled"]])
            with self.assertRaises(ValueError):
                fault_history(path, "Domain-0-456")


if __name__ == "__main__":
    unittest.main()
