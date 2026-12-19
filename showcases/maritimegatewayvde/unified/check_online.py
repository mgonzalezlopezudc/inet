"""Compare live gateway estimates against controls and independently recorded receipts."""
# SPDX-License-Identifier: LGPL-3.0-or-later
import argparse
from pathlib import Path
import math
import subprocess
import tempfile

from check import read_events

HERE = Path(__file__).resolve().parent
CASES = {
    "FixedPrior": (["dtn"]*5, None),
    "Online": (["dtn"] + ["udp"]*4, 4),
    "Patient": (["dtn"]*5, 5),
    "OnlineEnergy": (["dtn", "sat"] + ["udp"]*3, 3),
}


def verify(directory, name):
    records = read_events(directory / (name + ".csv"))
    bundles = read_events(directory / (name + "-dtn.csv"))
    selected = [r for r in records if r["event"] == "handoff"]
    received = [r for r in records + bundles if r["event"] == "receipt"]
    paths, timely = CASES[name]
    if [r["bearer"] for r in selected] != paths or sorted(r["wire_hex"] for r in received) != sorted(
            r["wire_hex"] for r in selected):
        raise ValueError(f"{name} changed path or receipt identity")
    print(name, paths, "first receipt", min(int(r["time_ticks"]) * 10**int(r["scale_exp"]) for r in received))
    if timely is None:
        return
    scalars = {}
    for line in (directory / (name + ".sca")).read_text().splitlines():
        if line.startswith("scalar UnifiedObservation.gateway.app[0] "):
            _, _, key, value = line.split(maxsplit=3)
            scalars[key] = value
    expected = {"timelyReceipts": timely, "confirmationTimeouts": 5 - timely,
                "bearer5Probability": 1 if name == "Patient" else 0.25, "ambiguousHandoffs": 0}
    if name == "Online":
        expected.update(bearer5Energy=1.525, bearer2Delay=0.25**4 + (1 - 0.25**4) * 0.00000701)
    for key, value in expected.items():
        if not math.isclose(float(scalars[key]), value, abs_tol=1e-10):
            raise ValueError(f"{key} expected {value} observed {scalars[key]}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--mode", choices=("release", "debug"), default="release")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as output:
        for name in CASES:
            command = ["inet", "--"+args.mode, "-u", "Cmdenv", "-f", "online.ini", "-r", "0",
                       "--check-signals=true", "--result-dir="+output, "-c", name]
            subprocess.run(command, cwd=HERE, check=True, stdout=subprocess.DEVNULL)
            verify(Path(output), name)
        for setting, reason in [("feedbackWeight=1", "Online feedback requires"),
                                ('feedbackSinks="^.^.shore"', "Expected a simple observation sink"),
                                ("feedbackCapacity=1", "feedback history exhausted")]:
            result = subprocess.run(command + ["--*.gateway.app[0]."+setting], cwd=HERE,
                                    text=True, capture_output=True)
            if result.returncode == 0 or reason not in result.stdout + result.stderr:
                raise ValueError(f"Expected {reason} for {setting}")
