# SPDX-License-Identifier: LGPL-3.0-or-later
"""Check EmergencyBrakeApp repetition through a live ITS-G5 and CAN path."""

from pathlib import Path
import subprocess
import tempfile
import unittest

from check import HERE


class EmergencyRepetition(unittest.TestCase):
    def simulate(self, invalid=False, **parameters):
        with tempfile.TemporaryDirectory() as tmp:
            args = ["inet", "--release", "-u", "Cmdenv", "-c", "Distributed", "-r", "0",
                    "--sim-time-limit=2s", f"--result-dir={Path(tmp)}"]
            args.extend(f"--*.front.brake.{key}={value}" for key, value in parameters.items())
            result = subprocess.run(args, cwd=HERE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        if invalid:
            self.assertNotEqual(result.returncode, 0)
            self.assertIn("Brake warning repetition times must be nonnegative", result.stdout)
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
        for key in ("repetitionInterval", "repetitionDuration"):
            with self.subTest(key=key):
                self.simulate(invalid=True, **{key: "-1ms"})


if __name__ == "__main__":
    unittest.main()
