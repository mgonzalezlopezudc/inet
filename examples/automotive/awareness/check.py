#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Exercise the ITS-G5 traffic awareness example with a freshly built INET library."""

import argparse
import re
from pathlib import Path
import subprocess
import tempfile


HERE = Path(__file__).resolve().parent


def run(config, result_dir, debug):
    output = Path(result_dir) / f"{config}.sca"
    command = ["inet"] + (["--debug"] if debug else [])
    command.extend(["-u", "Cmdenv", "-f", "omnetpp.ini", "-c", config, "-r", "0",
                    f"--result-dir={result_dir}", f"--output-scalar-file={output}",
                    "--vector-recording=false", "--cmdenv-express-mode=false",
                    "--cmdenv-event-banners=false", "--cmdenv-log-prefix=%t|%M|",
                    "--*.roadside.cam.cmdenv-log-level=info",
                    "--**.reportAge.result-recording-modes=min,max"])
    run = subprocess.run(command, cwd=HERE, check=True, text=True, stdout=subprocess.PIPE)
    values = {}
    for line in output.read_text().splitlines():
        if line.startswith("scalar TrafficAwareness."):
            fields = line.split()
            if len(fields) == 4:
                values[fields[1].removeprefix("TrafficAwareness."), fields[2]] = float(fields[3])
    values["roadside.cam", "senders"] = {int(station) for station in re.findall(
        r"\|TrafficAwareness\.roadside\.cam\|Received CAM .*?stationId=(\d+)", run.stdout)}
    return values


def check(config, values, objects, peak, alerts):
    expected = {
        ("pedestrian.vam", "reportSubmitted:count"): 12,
        ("receiver.vam", "reportReceived:count"): 12,
        ("receiver.vam", "reportedObjects:sum"): 12,
        ("receiver.vam", "objectSpeed:min"): 1.5,
        ("receiver.vam", "objectSpeed:max"): 1.5,
        ("receiver.vam", "objectX:min"): 25.15,
        ("receiver.vam", "objectX:max"): 33.4,
        ("roadside.cpm", "reportSubmitted:count"): 12,
        ("receiver.cpm", "reportReceived:count"): 12,
        ("receiver.cpm", "reportedObjects:sum"): objects,
        ("receiver.cpm", "reportedObjects:max"): peak,
        ("roadside.denm", "denmSubmitted:count"): alerts,
        ("receiver.denm", "denmReceived:count"): alerts,
    }
    if config in ("Queue", "Separate"):
        expected["roadside.detector", "nearbyStoppedVehicles:max"] = 2 if config == "Queue" else 1
    for key, target in expected.items():
        if values.get(key) != target:
            raise AssertionError(f"{config} {key} expected {target}, got {values.get(key)}")
    if values["roadside.cam", "camReceived:count"] < 4:
        raise AssertionError(f"{config} lacks sufficient CAMs for a meaningful stop test")
    expected_senders = {103, 104} if config in ("Queue", "Separate") else {103}
    if values["roadside.cam", "senders"] != expected_senders:
        raise AssertionError(f"{config} unexpected CAM senders: {values['roadside.cam', 'senders']}")
    for service in ("receiver.vam", "receiver.cpm"):
        if not 0 < values[service, "reportAge:min"] <= values[service, "reportAge:max"] < 1:
            raise AssertionError(f"{config} {service} report age outside packet lifetime")
    print(f"{config} passed with {objects} CPM observations and {alerts} warnings", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--debug", action="store_true", help="use the debug runner and library")
    args = parser.parse_args()
    # 12 CPM samples at 0.3, 0.8, ..., 5.8 s. The pedestrian enters at
    # 3.333... s, contributing five observations. A moving car leaves at 1 s.
    cases = {"Stopped": (17, 2, 1), "Moving": (7, 1, 0), "NoContinuity": (0, 0, 0),
             "Queue": (17, 2, 2), "Separate": (17, 2, 0)}
    with tempfile.TemporaryDirectory() as work:
        for config, expected in cases.items():
            check(config, run(config, work, args.debug), *expected)


if __name__ == "__main__":
    main()
