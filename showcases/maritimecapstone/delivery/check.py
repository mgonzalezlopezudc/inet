#!/usr/bin/env python3
"""Compare delivery-report policies in the Smart Ocean Observatory."""
# SPDX-License-Identifier: LGPL-3.0-or-later

import argparse
import csv
from pathlib import Path
import subprocess

HERE = Path(__file__).resolve().parent
CASES = {
    # Data submissions, reports submitted, delivered, duplicate, retired.
    "DeliveryBaseline": (11, 0, 6, 5, None),
    "DeliveryFeedback": (6, 5, 6, 0, 5),
    "DeliveryFeedbackLost": (11, 0, 6, 5, 0),
    "DeliveryFeedbackLate": (11, 6, 6, 5, 6),
    "DeliveryFeedbackPartial": (9, 2, 6, 3, 2),
    "SourceFeedback": (6, 5, 6, 0, 5),
    "SourceFeedbackExpired": (6, 5, 6, 0, 5),
    "SourceFeedbackMissing": (11, 0, 6, 5, 0),
}


def scalars(path):
    results = {}
    for line in path.read_text().splitlines():
        if line.startswith(("scalar SmartOceanObservatory.", "scalar FeedbackObservatory.")):
            _, module, key, value = line.split(maxsplit=3)
            try:
                results[(module.partition(".")[2], key)] = float(value)
            except ValueError:
                continue
    return results


def check(output, mode):
    output.mkdir(parents=True, exist_ok=False)
    workload = None
    for config, expected in CASES.items():
        directory = output / config
        directory.mkdir()
        command = ["inet", "--" + mode, "-u", "Cmdenv", "-f", "feedback.ini",
                   "-c", config, "-r", "0", f"--result-dir={directory}"]
        with (directory / "simulation.log").open("w") as stream:
            subprocess.run(command, cwd=HERE, stdout=stream, stderr=subprocess.STDOUT, check=True)
        values = scalars(directory / f"{config}-#0.sca")
        observed = (
            values["groundRelay.app[0]", "submitted"],
            values["shore.app[0]", "submitted"],
            values["shore.app[1]", "unique"],
            values["shore.agent", "duplicates"],
            values.get(("groundRelay.agent", "retiredDeliveredBundles")),
        )
        if observed != expected:
            raise ValueError(f"{config}: expected {expected}, found {observed}")
        if config.startswith("SourceFeedback"):
            expected_feedback = {
                "SourceFeedback": (5, 5, 2, 3, 0),
                "SourceFeedbackExpired": (0, 0, 0, 0, 5),
                "SourceFeedbackMissing": (0, 0, 0, 0, 0),
            }[config]
            actual_feedback = tuple(values[module, metric] for module, metric in [
                ("reportSource", "accepted"), ("reportBuoy", "accepted"),
                ("reportSensor", "accepted"), ("reportAuv", "accepted"), ("reportSource", "expired")])
            if actual_feedback != expected_feedback:
                raise ValueError(f"{config}: expected feedback {expected_feedback}, found {actual_feedback}")
        with (directory / f"{config}-0.csv").open(newline="") as stream:
            rows = list(csv.DictReader(stream))
        sent = [r["recordHex"] for r in rows if r["kind"] == "sent"]
        received = [r["recordHex"] for r in rows if r["kind"] == "received"]
        if len(sent) != 6 or sorted(sent) != sorted(received):
            raise ValueError(f"{config}: observation bytes do not match")
        if workload is not None and sent != workload:
            raise ValueError(f"{config}: different offered observations")
        workload = sent
        print(config, observed, flush=True)
    invalid = output / "DeliveryFeedbackInvalid"
    invalid.mkdir()
    result = subprocess.run(["inet", "--" + mode, "-u", "Cmdenv", "-f", "feedback.ini",
                             "-c", "DeliveryFeedbackInvalid", "-r", "0", f"--result-dir={invalid}"],
                            cwd=HERE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    (invalid / "simulation.log").write_text(result.stdout)
    if result.returncode == 0 or "Retiring delivered bundles requires delivery reports" not in result.stdout:
        raise ValueError("Invalid report configuration was not rejected")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("--mode", choices=("release", "debug"), default="release")
    args = parser.parse_args()
    check(args.output.resolve(), args.mode)
