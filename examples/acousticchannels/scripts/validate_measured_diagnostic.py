#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later

"""Independently check a Watermark diagnostic using scalar raw moments."""

import argparse
import csv
import hashlib
import math
from pathlib import Path


def validate(source, output):
    from scipy.io import loadmat

    data = loadmat(source, variable_names=("h", "fc", "fs_t", "fs_tau"))
    response = data["h"]
    frequency = float(data["fc"].item())
    slow_rate = float(data["fs_t"].item())
    delay_rate = float(data["fs_tau"].item())
    digest = hashlib.sha256(source.read_bytes()).hexdigest()
    with output.open(newline="", encoding="utf-8") as stream:
        rows = list(csv.DictReader(stream))
    if len(rows) != response.shape[0]:
        raise ValueError("CSV row count differs from source slow-time samples")
    max_error = 0.0
    threshold = None
    for index, row in enumerate(rows):
        threshold_here = float(row["relative_threshold_db"])
        if threshold is None:
            threshold = threshold_here
        if (not math.isfinite(threshold_here) or threshold_here > 0 or threshold_here != threshold
                or row["source_sha256"] != digest
                or row["normalization"] != "row-peak-relative-power;delay-relative-to-response-origin"
                or float(row["frequency_hz"]) != frequency
                or float(row["slow_time_rate_hz"]) != slow_rate
                or float(row["delay_sample_rate_hz"]) != delay_rate
                or not math.isclose(float(row["time_s"]), index / slow_rate, rel_tol=0, abs_tol=1e-12)):
            raise ValueError(f"metadata mismatch at row {index}")
        powers = [abs(complex(value)) ** 2 for value in response[index]]
        factor = 10 ** (threshold / 10)
        if factor == 0:
            raise ValueError("relative power threshold is too small to represent")
        cutoff = max(powers) * factor
        selected = [(sample / delay_rate, power) for sample, power in enumerate(powers) if power >= cutoff]
        total = math.fsum(power for _, power in selected)
        if not math.isfinite(total) or total <= 0:
            raise ValueError(f"invalid relative power at row {index}")
        mean = math.fsum(delay * power for delay, power in selected) / total
        second = math.fsum(delay * delay * power for delay, power in selected) / total
        spread = math.sqrt(max(0.0, second - mean * mean))
        error = abs(float(row["rms_delay_spread_s"]) - spread)
        first_delay = float(row["first_delay_s"])
        if (int(row["retained_samples"]) != len(selected)
                or not math.isfinite(first_delay) or abs(first_delay - selected[0][0]) > 1e-12
                or not math.isfinite(error) or error > 1e-12):
            raise ValueError(f"delay calculation mismatch at row {index}")
        max_error = max(max_error, error)
    return len(rows), max_error


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--input", type=Path, required=True)
    parser.add_argument("--diagnostic", type=Path, required=True)
    args = parser.parse_args(argv)
    try:
        count, error = validate(args.input, args.diagnostic)
    except (OSError, ValueError, KeyError, TypeError, ImportError) as error:
        parser.exit(2, f"validate_measured_diagnostic: {error}\n")
    print(f"Validated {count} slow-time rows; maximum RMS difference {error:.3g} s")


if __name__ == "__main__":
    main()
