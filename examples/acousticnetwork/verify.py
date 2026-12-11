#!/usr/bin/env python3
"""Run both acoustic profiles and verify the two-hop IPv4 relay trace."""

import re
import subprocess
import tempfile
from pathlib import Path


def main():
    with tempfile.TemporaryDirectory(prefix="inet-acoustic-network-") as directory:
        for config in ("PointToPoint", "SharedChannel", "StaticRelay"):
            for run in (0, 1):
                result = subprocess.run(
                    ["inet", "--debug", "-u", "Cmdenv", "-f", "omnetpp.ini",
                     "-c", config, "-r", str(run), "--cmdenv-express-mode=false",
                     "--result-dir=" + directory,
                     "--output-scalar-file=${resultdir}/${configname}-${runnumber}.sca"],
                    check=True, text=True, capture_output=True,
                )
                scalar_file = Path(directory) / f"{config}-{run}.sca"
                expected = 0 if config == "SharedChannel" and run == 0 else 6 if config == "SharedChannel" else 1
                sink = f"scalar {config}.sink.app[0] packetReceived:count {expected}"
                if sink not in scalar_file.read_text().splitlines():
                    raise AssertionError(f"{config} run {run} did not record {expected} deliveries")
                if config == "StaticRelay":
                    transmissions = re.findall(r"Transmission started: .*relay-observation-0", result.stdout)
                    delivery = re.findall(r"Received packet: .*relay-observation-0 .*TTL=7\b", result.stdout)
                    if len(transmissions) != 2 or len(delivery) != 1:
                        raise AssertionError(f"relay run {run} did not forward one TTL-7 record over two radio transmissions")
                print(f"{config} run {run} passed")


if __name__ == "__main__":
    main()
