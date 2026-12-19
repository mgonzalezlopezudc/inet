#!/usr/bin/env python3
"""Run native online access and two fixed-interface controls."""
import argparse
from pathlib import Path
import subprocess


HERE = Path(__file__).resolve().parent


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    parser.add_argument("--mode", choices=("release", "debug"), default="release")
    args = parser.parse_args()
    args.directory.mkdir(parents=True, exist_ok=False)
    for config, delivered, changes in (("OnlineAccess", 4, 4), ("FixedPrimary", 0, 0),
                                       ("FixedSecondary", 8, 0), ("OnlineHoldDown", 6, 2),
                                       ("OnlineRecovery", 6, 3)):
        target = args.directory / config
        command = ["inet", "--" + args.mode, "-u", "Cmdenv", "-f", "online.ini",
                   "-c", config, "-r", "0", f"--result-dir={target}"]
        log = args.directory / (config + ".log")
        with log.open("w") as stream:
            subprocess.run(command, cwd=HERE, stdout=stream, stderr=subprocess.STDOUT, check=True)
        lines = (target / (config + "-#0.sca")).read_text().splitlines()
        for module, name, value in [("source.app[0]", "generated", 8),
                                    ("gateway.app[0]", "accepted", delivered)]:
            expected = f"scalar AdaptiveAccess.{module} {name} {value}"
            if expected not in lines:
                raise ValueError(f"{config} missing {expected}")
        if config in ("OnlineAccess", "OnlineHoldDown", "OnlineRecovery"):
            expected = f"scalar AdaptiveAccess.controller modeChanges {changes}"
            if expected not in lines:
                raise ValueError(f"{config} missing {expected}")
        print(config, delivered, flush=True)

    # A positive duration rounded to zero must never schedule an infinite
    # sequence of same-time decisions.
    invalid = ["inet", "--" + args.mode, "-u", "Cmdenv", "-f", "online.ini", "-r", "0",
               "-c", "OnlineAccess", f"--result-dir={args.directory / 'invalid'}", "--*.controller.epoch=0.1ps"]
    result = subprocess.run(invalid, cwd=HERE, capture_output=True, text=True, timeout=30)
    if result.returncode != 1 or "Invalid acoustic access controller configuration" not in result.stdout + result.stderr:
        raise ValueError("Expected a clean rejection of a sub-tick observation epoch")


if __name__ == "__main__":
    main()
