"""Check startup, depletion and the union of overlapping JANUS decoder windows."""
# SPDX-License-Identifier: LGPL-3.0-or-later
import argparse
import math
from pathlib import Path
import subprocess
import tempfile

CASES = {
    # seconds starting, seconds awake (including startup), initial joules, announcements, deliveries
    "Battery": (0.5, 7, 1, 1, 1),
    "BatteryLate": (2.3, 7, 1, 0, 0),
    "BatteryEmpty": (0.5, 7, 0.45, 1, 0),
    "BatteryOverlap": (0.5, 8.6, 1, 1, 1),
    "BatteryInstant": (0, 7, 1, 1, 1),
}


def run(mode):
    with tempfile.TemporaryDirectory() as output:
        for name, (start, awake, capacity, announcements, delivered) in CASES.items():
            command = ["inet", "--"+mode, "-u", "Cmdenv", "-r", "0", "-c", name,
                       "--result-dir="+output, "--check-signals=true"]
            subprocess.run(command, cwd=Path(__file__).parent, check=True, stdout=subprocess.DEVNULL)
            scalars = {}
            for line in (Path(output) / (name + "-#0.sca")).read_text().splitlines():
                if line.startswith(("scalar JanusBattery.node[1].mac ", "scalar JanusBattery.node[1].app ")):
                    _, _, key, value = line.split(maxsplit=3)
                    scalars[key] = value
            detector = 0.003 if name == "BatteryInstant" else 0.001
            demand = start*0.2 + (awake-start)*0.1 + (12-awake)*detector
            expected = {"decoderStartupTime": start, "experimentReceiverEnergy": demand,
                        "decoderResidualEnergy": max(0, capacity-demand),
                        "experimentAnnouncement:count": announcements, "experimentDelivery:count": delivered}
            for key, value in expected.items():
                if not math.isclose(float(scalars[key]), value, abs_tol=1e-9):
                    raise ValueError(f"{name} expected {key} {value}, observed {scalars[key]}")
            print(name, "deliveries", delivered, "remaining J", scalars["decoderResidualEnergy"])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--mode", choices=("release", "debug"), default="release")
    run(parser.parse_args().mode)
