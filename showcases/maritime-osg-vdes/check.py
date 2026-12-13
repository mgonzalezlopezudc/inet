# SPDX-License-Identifier: LGPL-3.0-or-later
"""Compare the five harbor views with the same fleet without a visualizer."""

from collections import Counter
from pathlib import Path
import subprocess
import tempfile


def trace(config, directory):
    command = [
        "inet", "--release", "-u", "Cmdenv", "-c", config, "-r", "0",
        "--cmdenv-express-mode=false", "--cmdenv-event-banners=false",
        "--cmdenv-log-prefix=[%t|%d] ", "--result-dir=" + directory,
        # Exercise refreshDisplay without interpolating sub-picosecond steps.
        "--cmdenv-fake-gui=true", "--cmdenv-fake-gui-on-simtime-numsteps=1",
    ]
    run = subprocess.run(command, cwd=Path(__file__).parent, text=True,
                         stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    if run.returncode or "Simulation time limit reached" not in run.stdout:
        raise RuntimeError(f"{config} did not finish\n{run.stdout[-1800:]}")
    events = ("Transmission started:", "Received ASM Message", "Received VDE segment",
              "Submitted ASM request", "Submitted VDE request", "completed with result")
    return [line for line in run.stdout.splitlines() if any(event in line for event in events)]


def check():
    with tempfile.TemporaryDirectory() as directory:
        reference = trace("Reference", directory)
        counts = Counter(line.split(".transmitter]")[0].rsplit(".", 1)[-1]
                         for line in reference if "Transmission started:" in line)
        if counts != {"radio": 37, "asmRadio": 1, "terRadio": 93}:
            raise RuntimeError(f"Unexpected transmission counts: {counts}")
        for receiver in ("shore", "ship[0]", "ship[1]"):
            if sum(f".{receiver}.asmApp] Received ASM Message 2 from 244001003" in line for line in reference) != 1:
                raise RuntimeError(f"Expected one ASM broadcast at {receiver}")
        for delivery in ("shore.terApp] Received VDE segment from 244001001, 8000 bytes",
                         "ship[1].terApp] Received VDE segment from 244000001, 7400 bytes"):
            if sum(delivery in line for line in reference) != 1:
                raise RuntimeError(f"Expected one delivery matching {delivery}")
        if sum("completed with result 0" in line for line in reference) != 3:
            raise RuntimeError("Expected three successful local requests")
        print("Reference: 37 AIS, 1 ASM and 93 VDE-TER transmissions, 5 application deliveries")
        for config in ("General", "Positions", "Broadcast", "Duplex", "Bridge"):
            actual = trace(config, directory)
            if actual != reference:
                raise RuntimeError(f"{config} differs from Reference in event content, timing or order")
            print(f"{config}: matched {len(reference)} events")


if __name__ == "__main__":
    check()
