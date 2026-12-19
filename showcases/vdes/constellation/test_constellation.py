"""Exercise the showcase configurations with an already built release library."""

import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import unittest


HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]


class ConstellationIntegrationTest(unittest.TestCase):
    def check_two_pass_delivery(self, result_dir, scalar, expected):
        self.assertEqual(scalar("ship[0].satMac", "satelliteHandovers:last"), 2)
        self.assertEqual(scalar("gateway.app[0]", "satSuccess"), 2)
        self.assertEqual(scalar("sat[1].satApp", "groundHandoffs"), 1)
        for index in range(2):
            self.assertEqual(scalar(f"groundIngress.app[{index}]", "submitted"), 1)
        self.assertEqual(scalar("groundRelay.agent", "udpSubmitted"), expected)
        self.assertEqual(scalar("shore.app[1]", "duplicates"), 0)

        # Verify the serving satellite sequence and the contact used by each delivery.
        vectors = next(result_dir.glob("*.vec")).read_text()

        def samples(module, name):
            match = re.search(rf"^vector (\d+) VdesConstellationDtn\.{re.escape(module)} {name}:vector ETV$",
                              vectors, re.M)
            self.assertIsNotNone(match, (module, name))
            return [(float(time), float(value)) for time, value in
                    re.findall(rf"^{match.group(1)}\s+\d+\s+(\S+)\s+(\S+)$", vectors, re.M)]

        active = samples("ship[0].satMac", "activeSatelliteId")
        self.assertEqual([identifier for _, identifier in active if identifier], [1, 2])
        for instant, satellite in ((64, 1), (150, 0), (184, 2)):
            current = next((identifier for time, identifier in reversed(active) if time <= instant), None)
            self.assertEqual(current, satellite, f"Satellite at {instant} s")
        deliveries = samples("shore.app[1]", "observationDelay")
        self.assertEqual(len(deliveries), expected)
        for (arrival, delay), (generated, start, end) in zip(deliveries, [(64, 110, 160), (184, 230, 240)]):
            self.assertAlmostEqual(arrival - delay, generated)
            self.assertLessEqual(start, arrival)
            self.assertLess(arrival, end)

    def test_delivery_controls_and_visualizer_parity(self):
        runner = shutil.which("opp_run")
        library = ROOT / "src/libINET.so"
        if not runner or not library.exists():
            self.skipTest("activate OMNeT++ and build the INET release library")
        cases = {
            # Number of observations generated and number expected at shore.
            "ConstellationObservation": (1, 1),
            "ConstellationObservation3d": (1, 1),
            "ConstellationObservationMissedContact": (1, 0),
            "ConstellationObservationExpired": (1, 0),
            "ConstellationTwoPassDelivery": (2, 2),
            "ConstellationTwoPassMissedContact": (2, 1),
        }
        with tempfile.TemporaryDirectory() as output:
            for config, (generated, expected) in cases.items():
                with self.subTest(config=config):
                    result_dir = Path(output) / config
                    subprocess.run([runner, "-u", "Cmdenv", "-l", str(ROOT / "src/INET"),
                                    "-n", f"{ROOT / 'src'}:{HERE}", "-c", config,
                                    f"--result-dir={result_dir}", "omnetpp.ini"],
                                   cwd=HERE, check=True, stdout=subprocess.DEVNULL,
                                   stderr=subprocess.PIPE, env=os.environ.copy())
                    scalars = next(result_dir.glob("*.sca")).read_text()
                    def scalar(module, name):
                        match = re.search(rf"^scalar VdesConstellationDtn\.{re.escape(module)} {re.escape(name)} (\d+)$", scalars, re.M)
                        self.assertIsNotNone(match, (module, name))
                        return int(match.group(1))
                    self.assertEqual(scalar("source.app[0]", "generated"), generated)
                    self.assertEqual(scalar("sat[0].satApp", "groundHandoffs"), 1)
                    self.assertEqual(scalar("groundRelay.app[1]", "dtnAdmitted"), generated)
                    self.assertEqual(scalar("shore.app[1]", "unique"), expected)
                    if generated == 2:
                        self.check_two_pass_delivery(result_dir, scalar, expected)
                    if not expected:
                        self.assertEqual(scalar("groundRelay.agent", "expired"), 1)

            for config in ("ConstellationHandover", "Constellation3d"):
                with self.subTest(config=config):
                    result_dir = Path(output) / config
                    subprocess.run([runner, "-u", "Cmdenv", "-l", str(ROOT / "src/INET"),
                                    "-n", f"{ROOT / 'src'}:{HERE}", "-c", config,
                                    f"--result-dir={result_dir}", "omnetpp.ini"],
                                   cwd=HERE, check=True, stdout=subprocess.DEVNULL,
                                   stderr=subprocess.PIPE, env=os.environ.copy())
                    scalars = next(result_dir.glob("*.sca")).read_text()
                    for ship in range(2):
                        self.assertIn(f"scalar VdesConstellationDtn.ship[{ship}].satMac satelliteHandovers:last 2", scalars)

            for empty, expected in ((False, 1), (True, 0)):
                with self.subTest(generated_empty_contact=empty):
                    args = [sys.executable, str(HERE / "generate_leo_pass.py"),
                            "--num-sats", "4", "--duration-s", "3600"]
                    if empty:
                        args += ["--ground-contacts", ""]
                    generated = subprocess.check_output(args, text=True)
                    config = Path(output) / ("empty.ini" if empty else "passes.ini")
                    config.write_text(f'include {HERE / "omnetpp.ini"}\n\n'
                                      '[Config GeneratedPasses]\nextends = ConstellationObservation\n' + generated)
                    result_dir = Path(output) / config.stem
                    subprocess.run([runner, "-u", "Cmdenv", "-l", str(ROOT / "src/INET"),
                                    "-n", f"{ROOT / 'src'}:{HERE}", "-c", "GeneratedPasses",
                                    f"--result-dir={result_dir}", str(config)], cwd=HERE,
                                   check=True, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
                    scalars = next(result_dir.glob("*.sca")).read_text()
                    self.assertIn("scalar VdesConstellationDtn.sat[0].satApp groundHandoffs 1", scalars)
                    self.assertIn("scalar VdesConstellationDtn.groundRelay.app[1] dtnAdmitted 1", scalars)
                    self.assertIn(f"scalar VdesConstellationDtn.shore.app[1] unique {expected}", scalars)

            generated = subprocess.check_output(
                [sys.executable, str(HERE / "generate_leo_pass.py"), "--num-sats", "4",
                 "--duration-s", "3600", "--lat-deg", "90", "--inclination-deg", "0"], text=True)
            self.assertIn('*.groundRelay.app[0].contacts = ""', generated)
            config = Path(output) / "no-passes.ini"
            config.write_text(f'include {HERE / "omnetpp.ini"}\n\n'
                              '[Config GeneratedPasses]\nextends = ConstellationObservation\n' + generated)
            result_dir = Path(output) / "no-passes"
            subprocess.run([runner, "-u", "Cmdenv", "-l", str(ROOT / "src/INET"),
                            "-n", f"{ROOT / 'src'}:{HERE}", "-c", "GeneratedPasses",
                            f"--result-dir={result_dir}", str(config)], cwd=HERE,
                           check=True, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
            scalars = next(result_dir.glob("*.sca")).read_text()
            self.assertIn("scalar VdesConstellationDtn.sat[0].satApp groundHandoffs 0", scalars)
            self.assertIn("scalar VdesConstellationDtn.shore.app[1] unique 0", scalars)


if __name__ == "__main__":
    unittest.main()
