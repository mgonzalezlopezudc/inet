# SPDX-License-Identifier: LGPL-3.0-or-later
"""Check EmergencyBrakeApp repetition through a live ITS-G5 and CAN path."""

from pathlib import Path
import subprocess
import re
import tempfile
import unittest
from unittest.mock import patch
import xml.etree.ElementTree as ET

from check import HERE


def check_warning_transmissions(folder):
    """Match every submitted warning to the sender radio event and airtime."""
    log = (folder / "trial.log").read_text()
    submitted = re.findall(r"front\.denm\|Submitted DENM treeId=(\d+) action=10/0 ", log)
    if len(submitted) != 3 or len(set(submitted)) != 3:
        raise AssertionError("Expected three distinct submitted warnings")
    eventlog = (folder / "trial.elog").read_text()
    scalar_run = (folder / "Study-#0.sca").read_text().splitlines()[1].removeprefix("run ")
    if not eventlog.splitlines()[0].endswith(" rid " + scalar_run) or f"Assigned runID={scalar_run}\n" not in log:
        raise AssertionError("Event log, scalar file and log must come from the same run")
    # The radio module is a child of front.wlan. Its event must carry the
    # submitted packet's tree ID, and must call transmitPacket on the medium.
    parents = {int(i): (int(parent), name) for i, parent, name in
               re.findall(r"^MC id (\d+) .*? pid (\d+) n (\S+)", eventlog, re.M)}
    def path(module):
        names = []
        while module in parents:
            module, name = parents[module]
            names.append(name)
        return ".".join(reversed(names))
    radios = [module for module in parents if path(module) == "front.wlan.radio"]
    if len(radios) != 1:
        raise AssertionError("Sender radio missing from event log")
    radio = radios[0]
    media = [module for module in parents if path(module) == "radioMedium"]
    if len(media) != 1:
        raise AssertionError("Radio medium missing from event log")
    medium = media[0]
    vectors = (folder / "Study-#0.vec").read_text().splitlines()
    if vectors[1] != "run " + scalar_run:
        raise AssertionError("Transmission vector belongs to a different run")
    headers = [line.split()[1] for line in vectors if line.startswith("vector ") and
               "AdaptiveBraking.front.wlan.radio transmissionState:vector ETV" in line]
    if len(headers) != 1:
        raise AssertionError("Expected one sender transmission-state vector")
    states = [(float(f[2]), int(float(f[3]))) for line in vectors
              if (f := line.split()) and f[0] == headers[0]]
    spans = [(start, stop) for (start, state), (stop, _) in zip(states, states[1:]) if state == 2]
    found = {tree: [] for tree in submitted}
    for block in re.split(r"(?=^E # )", eventlog, flags=re.M):
        event = re.match(r"E # \d+ t ([\d.]+) m (\d+) .*? msg (\d+)\n", block)
        if not event or int(event[2]) != radio or f"CMB sm {radio} tm {medium} m transmitPacket\n" not in block:
            continue
        for tree in set(re.findall(rf"^CL id \d+ tid (\d+) .*? m {radio} .*? cid {event[3]}$", block, re.M)):
            if tree in found:
                found[tree].append(float(event[1]))
    for tree, starts in found.items():
        if len(starts) != 1 or not any(abs(start - starts[0]) < 1e-12 and
                                       abs(stop - start - .000248) < 1e-12 for start, stop in spans):
            raise AssertionError(f"Warning {tree} lacks its own 248 us sender transmission")


class EmergencyRepetition(unittest.TestCase):
    def simulate(self, invalid=None, fast_steps=False, observe_duplicates=False, **parameters):
        with tempfile.TemporaryDirectory() as tmp:
            args = ["inet", "--release", "-u", "Cmdenv", "-c", "Distributed", "-r", "0",
                    "--sim-time-limit=2s", f"--result-dir={Path(tmp)}"]
            args.extend(f"--*.front.brake.{key}={value}" for key, value in parameters.items())
            if observe_duplicates:
                args.append("--*.rear.denm.cmdenv-log-level=detail")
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

    def test_submission_budget(self):
        for limit, times in [(1, [810]), (3, [810, 825, 840]), (10, list(range(810, 900, 15)))]:
            with self.subTest(limit=limit):
                self.check_submissions(times, repetitionInterval="15ms", repetitionDuration="90ms",
                                       maxSubmissions=limit)
        self.simulate(invalid="submission limit", maxSubmissions=-1)

    def test_exclusive_end_and_duplicate_filter(self):
        log = self.check_submissions([810, 840, 870], repetitionInterval="30ms", repetitionDuration="90ms",
                                     observe_duplicates=True)
        identity = r" DENM treeId=(\d+) action=10/0 referenceTime=(\d+) ms detectionTime=(\d+) ms, (\w+),"
        submitted = re.findall(r"front\.denm\|Submitted" + identity, log)
        accepted = re.findall(r"rear\.denm\|Accepted" + identity, log)
        ignored = re.findall(r"rear\.denm\|Ignoring" + identity, log)
        self.assertEqual(len(submitted), 3)
        self.assertEqual(len({entry[1:] for entry in submitted}), 1)
        self.assertEqual(submitted[0][-1], "active")
        self.assertEqual(len({entry[0] for entry in submitted}), 3)
        self.assertEqual(accepted, submitted[:1])
        self.assertEqual(ignored, submitted[1:])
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

    def check_risk(self, interval, **overrides):
        parameters = dict(fast_steps=True, brakeTime="1500ms", riskCamModule='"^.cam"', leaderId=11, followerId=12,
                          congestionSourceModule='"^.wlan.dcc"', congestionThreshold=0, repetitionInterval="15ms",
                          repetitionDuration="90ms", relaxedRepetitionInterval="30ms", congestedRepetitionInterval="45ms")
        parameters["cmdenv-log-level"] = "info"
        parameters.update(overrides)
        if "invalid" in parameters:
            return self.simulate(**parameters)
        return self.check_submissions(list(range(1500, 1590, interval)), **parameters)

    def test_urgency_overrides_busy_channel(self):
        self.assertIn("urgent=1 interval=0.015", self.check_risk(15, urgentTime="10s"))

    def test_relaxed_intervals(self):
        self.assertIn("urgent=0 interval=0.045", self.check_risk(45))
        self.assertIn("urgent=0 interval=0.03", self.check_risk(30, congestionThreshold=1))

    def test_deadline_tables(self):
        tables = dict(deadlineIntervals='"30ms 15ms"', congestedDeadlineIntervals='"15ms 45ms"')
        self.assertIn("index=1", self.check_risk(45, **tables))
        self.assertIn("index=1", self.check_risk(15, congestionThreshold=1, **tables))
        self.assertIn("index=0", self.check_risk(15, processingAllowance="10s", **tables))
        self.assertIn("risk unavailable", self.check_risk(45, maxCamAge="1ms", **tables))
        self.check_risk(15, invalid="Invalid brake deadline", deadlineIntervals='"15ms"')
        self.check_risk(15, invalid="Invalid brake deadline", deadlineStep="0s", **tables)
        self.check_risk(15, invalid="intervals must be positive", deadlineIntervals='"0ms"')

    def test_unusable_pair_falls_back_to_congestion(self):
        for options in (dict(maxCamAge="1ms"), dict(followerId=88), dict(leaderId=12, followerId=11)):
            with self.subTest(options=options):
                self.assertIn("Brake risk unavailable interval=0.045", self.check_risk(45, **options))

    def test_local_deadline_selection(self):
        config = dict(useLocalBusyRatioForDeadline="true", deadlineIntervals='"30ms"',
                      congestedDeadlineIntervals='"15ms"')
        self.assertRegex(self.check_risk(15, **config), r"Brake deadline localCBR=\S+ busy=1")
        self.assertRegex(self.check_risk(30, congestionThreshold=1, **config), r"Brake deadline localCBR=\S+ busy=0")
        self.assertIn("risk unavailable", self.check_risk(45, maxCamAge="1ms", **config))
        self.check_risk(15, invalid="requires interval tables", useLocalBusyRatioForDeadline="true")
        self.check_risk(15, invalid="requires interval tables", congestionSourceModule='""', **config)

    def test_local_busy_before_global_update(self):
        import localbusy

        trial = localbusy.scenario(5900, "early")
        calibration = localbusy.deadline.calibrate()
        with tempfile.TemporaryDirectory() as tmp:
            for policy, expected in (("measured", 30), ("local", 15)):
                folder = Path(tmp) / policy
                original = localbusy.base.simulate
                def traced(*args, **kwargs):
                    # Enable event logging only for the sender radio. Keep the
                    # specific option ahead of the general OMNeT++ wildcard.
                    kwargs["extra"] = kwargs.get("extra", "") + (
                        f'\nrecord-eventlog = true\neventlog-file = "{folder / "trial.elog"}"\n'
                        '*.front.wlan.radio.module-eventlog-recording = true\n'
                        '**.module-eventlog-recording = false\n')
                    return original(*args, **kwargs)
                with patch.object(localbusy.base, "simulate", side_effect=traced):
                    localbusy.simulate(folder, trial, policy, calibration)
                check_warning_transmissions(folder)
                row = localbusy.measure(folder, trial, policy, calibration)
                self.assertLess(row["effective_cbr"], .2)
                self.assertGreaterEqual(row["local_cbr"], .2)
                self.assertEqual(row["interval_ms"], expected)

    def test_invalid_pair_settings(self):
        for message, options in (("distinct station IDs", dict(followerId=11)),
                                 ("Invalid brake warning timing", dict(maxCamAge="2s")),
                                 ("Invalid brake warning parameter", dict(assumedFollowerDeceleration="0mps2"))):
            with self.subTest(options=options):
                self.check_risk(15, invalid=message, **options)


if __name__ == "__main__":
    unittest.main()
