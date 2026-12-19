#!/usr/bin/env python3
"""Verify the synthetic JANUS decoder windows in an isolated results directory."""

import argparse
import math
from pathlib import Path
import subprocess
import tempfile


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--mode", choices=("debug", "release"), default="release")
    args = parser.parse_args()
    # Each tuple gives the expected marker, miss, false alarm, announcement,
    # delivery and decoder awake duration in seconds.
    cases = {
        "WakeExchange": (1, 0, 0, 1, 1, 7),
        "MissedWake": (0, 1, 0, 0, 0, 0),
        "FalseWake": (0, 1, 1, 1, 1, 7),
        "ShortWake": (1, 0, 0, 1, 0, 4),
        "OverlappingWake": (1, 0, 1, 1, 1, 8.6),
    }
    with tempfile.TemporaryDirectory() as output:
        for config, (detected, missed, spurious, announcements, deliveries, awake) in cases.items():
            subprocess.run(
                ["inet", "--" + args.mode, "-u", "Cmdenv", "-c", config, "-r", "0",
                 "--check-signals=true", "--result-dir=" + output],
                cwd=Path(__file__).resolve().parent, check=True, stdout=subprocess.DEVNULL,
            )
            scalars = {}
            for line in (Path(output) / f"{config}-#0.sca").read_text().splitlines():
                if line.startswith("scalar JanusNetwork.node[1]."):
                    _, module, key, value = line.split(maxsplit=3)
                    if module.endswith((".mac", ".app")):
                        scalars[key] = float(value)
            expected = {
                "detectedMarkers": detected, "missedMarkers": missed, "falseWakes": spurious,
                "experimentAnnouncement:count": announcements, "experimentDelivery:count": deliveries,
                "decoderAwakeTime": awake, "sleepingDrops": 2 - announcements - deliveries,
                "experimentReceiverEnergy": 0.1 * awake + 0.001 * (12 - awake),
            }
            for name, value in expected.items():
                if not math.isclose(scalars[name], value, rel_tol=1e-12):
                    raise ValueError(f"{config} {name} expected {value}, observed {scalars[name]}")
            print(f"{config} delivered {deliveries}, awake {awake} s, "
                  f"receiver used {scalars['experimentReceiverEnergy']:.4f} J")


if __name__ == "__main__":
    main()
