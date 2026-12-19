#!/usr/bin/env python3
"""Verify calibrated and uncalibrated ranging with two clock-rate choices."""
import argparse
import math
from pathlib import Path
import subprocess


HERE = Path(__file__).resolve().parent


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    parser.add_argument("--mode", choices=("release", "debug"), default="release")
    args = parser.parse_args()
    args.directory.mkdir(parents=True, exist_ok=False)
    cases = [("ClockCalibrationControl", 0, None), ("ClockCalibrated", 2, 1.0),
             ("ClockDriftControl", 0, None), ("ClockDriftCalibrated", 2, 1.01),
             ("ClockCalibrationNoConsent", 0, None)]
    for config, delivered, rate in cases:
        target = args.directory / config
        log = args.directory / (config + ".log")
        command = ["inet", "--" + args.mode, "-u", "Cmdenv", "-f", "omnetpp.ini",
                   "-c", config, "-r", "0", f"--result-dir={target}"]
        with log.open("w") as stream:
            subprocess.run(command, cwd=HERE, stdout=stream, stderr=subprocess.STDOUT, check=True)
        lines = (target / (config + "-#0.sca")).read_text().splitlines()
        for module, metric, value in [("source.app[0]", "sourceSubmitted", 4),
                                      ("sink.app[0]", "sinkUnique", delivered)]:
            expected = f"scalar RuntimeRouting.{module} {metric} {value}"
            if expected not in lines:
                raise ValueError(f"{config} missing {expected}")
        if config == "ClockCalibrationNoConsent" and (
                "scalar RuntimeRouting.relay.endpoint calibrationSuccesses 0" not in lines):
            raise ValueError("Nonparticipating anchors must not yield calibration estimates")
        if rate is not None:
            vectors = (target / (config + "-#0.vec")).read_text().splitlines()
            declaration = next(line for line in vectors if line.startswith(
                "vector ") and "RuntimeRouting.relay.endpoint clockRateEstimate:vector" in line)
            vector_id = declaration.split()[1]
            samples = [float(line.split()[3]) for line in vectors if line.startswith(vector_id + "\t")]
            if len(samples) < 4 or any(not math.isclose(value, rate, abs_tol=1e-6) for value in samples):
                raise ValueError(f"{config} invalid rate estimates {samples}")
        print(config, delivered, rate, flush=True)


if __name__ == "__main__":
    main()
