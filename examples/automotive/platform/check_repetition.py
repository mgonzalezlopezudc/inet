# SPDX-License-Identifier: LGPL-3.0-or-later
"""Check EmergencyBrakeApp repetition through a live ITS-G5 and CAN path."""

from pathlib import Path
import subprocess
import tempfile
import unittest
import xml.etree.ElementTree as ET

from check import HERE


class EmergencyRepetition(unittest.TestCase):
    def simulate(self, invalid=None, fast_steps=False, **parameters):
        with tempfile.TemporaryDirectory() as tmp:
            args = ["inet", "--release", "-u", "Cmdenv", "-c", "Distributed", "-r", "0",
                    "--sim-time-limit=2s", f"--result-dir={Path(tmp)}"]
            args.extend(f"--*.front.brake.{key}={value}" for key, value in parameters.items())
            if fast_steps:
                # Get a live position before the first 100 ms channel measurement.
                source = HERE.parent / "connected" / "cars.sumocfg"
                config = ET.parse(source)
                for entry in config.findall("input/*"):
                    entry.set("value", str((source.parent / entry.get("value")).resolve()))
                config.find("time/step-length").set("value", "0.01")
                path = Path(tmp) / "cars.sumocfg"
                config.write(path)
                args.append(f'--*.sumoManager.sumoConfiguration="{path}"')
            result = subprocess.run(args, cwd=HERE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        if invalid:
            self.assertNotEqual(result.returncode, 0)
            self.assertIn(invalid, result.stdout)
            return
        self.assertEqual(result.returncode, 0, result.stdout[-800:])
        self.assertIn("Simulation time limit reached", result.stdout)
        return result.stdout

    def check_submissions(self, expected, **parameters):
        log = self.simulate(**parameters)
        submissions = [line for line in log.splitlines() if "|Submitted DENM" in line]
        self.assertEqual([round(float(line.split("|")[0]) * 1000) for line in submissions], expected)
        self.assertTrue(all("action=10/0 " in line for line in submissions))
        self.assertEqual(log.count("disposition=apply"), 1)
        return log

    def test_default(self):
        self.check_submissions([810])

    def test_exclusive_end_and_duplicate_filter(self):
        log = self.check_submissions([810, 840, 870], repetitionInterval="30ms", repetitionDuration="90ms")
        self.assertEqual(log.count("|BrakeCommand "), 1)
        self.assertEqual(log.count("reason=expiry"), 1)

    def test_expiry_limits_repetition(self):
        self.check_submissions([810, 1310], repetitionInterval="500ms", repetitionDuration="2s")

    def test_cancellation_stops_repetitions(self):
        log = self.check_submissions([810, 840, 855], repetitionInterval="30ms", repetitionDuration="90ms",
                                     cancelAfter="45ms")
        self.assertEqual(sum("|Submitted DENM" in line and ", cancellation," in line
                             for line in log.splitlines()), 1)
        self.assertEqual(log.count("reason=cancel"), 1)

    def test_negative_times(self):
        for key in ("repetitionInterval", "repetitionDuration", "congestedRepetitionInterval"):
            with self.subTest(key=key):
                self.simulate(invalid="Brake warning repetition times must be nonnegative", **{key: "-1ms"})

    def test_threshold_equality(self):
        log = self.check_submissions([810, 855], congestionSourceModule='"^.wlan.dcc"', congestionThreshold=0,
                                     repetitionInterval="30ms", repetitionDuration="90ms",
                                     congestedRepetitionInterval="45ms", **{"cmdenv-log-level": "info"})
        self.assertIn("Brake warning CBR=0 interval=0.045", log)

    def test_before_first_measurement(self):
        self.check_submissions([50, 80, 110], fast_steps=True, brakeTime="50ms", congestionThreshold=0,
                               congestionSourceModule='"^.wlan.dcc"', repetitionInterval="30ms",
                               repetitionDuration="90ms", congestedRepetitionInterval="45ms")

    def test_invalid_threshold(self):
        for threshold in (-0.01, 1.01):
            with self.subTest(threshold=threshold):
                self.simulate(invalid="congestion threshold must be in [0, 1]", congestionThreshold=threshold)


if __name__ == "__main__":
    unittest.main()
