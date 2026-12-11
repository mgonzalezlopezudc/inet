#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later

"""Regenerate the non-empirical fixed-endpoint comparison dataset."""

import csv
import hashlib
import json
import math
from pathlib import Path

DATA = Path(__file__).resolve().parent / "data/synthetic"
ENDPOINTS = {"buoy": [150, 150, 0], "sensor": [250, 250, -20],
             "survey": [50, 50, -20]}


def sha256(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    with (DATA / "links.csv").open("w", newline="", encoding="utf-8") as target:
        writer = csv.writer(target, lineterminator="\n")
        writer.writerow(("tx_id", "rx_id", "time_s", "frequency_hz", "power_gain", "delay_s", "delay_spread_s"))
        for tx, origin in ENDPOINTS.items():
            for rx, destination in ENDPOINTS.items():
                if tx != rx:
                    delay = f"{math.dist(origin, destination) / 1500:.9f}"
                    for frequency in (9440, 13600):
                        writer.writerow((tx, rx, 0, frequency, "0.0003", delay, 0))
    manifest = {
        "schemaVersion": 1,
        "datasetId": "synthetic-charted-gateway-v1",
        "sources": [{"name": "source.txt", "sha256": sha256(DATA / "source.txt"),
                     "license": "LGPL-3.0-or-later"}],
        "coordinateFrame": {"type": "scene-local-m", "frameId": "synthetic-east-south-up",
                            "axes": ["east", "south", "up"], "units": "m", "surfaceZ": 0},
        "validTimeS": ["0", "35"],
        "endpoints": [{"id": name, "positionM": position} for name, position in ENDPOINTS.items()],
        "positionToleranceM": 0.001,
        "linksSha256": sha256(DATA / "links.csv"),
        "timeReference": "simulation-seconds", "simulationTimeScaleExponent": -9,
        "referenceDistanceM": 1, "gainConvention": "power-ratio-relative-to-1m-source-level",
        "pathAggregation": "effective-incoherent-power", "antennaGainConvention": "environment-only-unity-transducers",
        "frequencyInterpolation": "linear-power", "frequencyRangeHz": [9440, 13600],
        "referenceFrequencyHz": 11520, "timeSelection": "hold-last", "missingLinkPolicy": "error",
        "maxDelayS": "0.188561808",
    }
    (DATA / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
