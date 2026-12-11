#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later

"""Summarize Watermark 1.0 MAT responses as relative-delay diagnostics.

This output is not an imported-channel dataset and has no absolute gain or
transmit-time reference. NumPy and SciPy are optional offline dependencies.
"""

import argparse
import csv
import hashlib
import io
import math
import os
import tempfile
from pathlib import Path


FIELDS = ("time_s", "frequency_hz", "first_delay_s", "rms_delay_spread_s",
          "normalization", "relative_threshold_db", "retained_samples",
          "slow_time_rate_hz", "delay_sample_rate_hz", "source_sha256")
NORMALIZATION = "row-peak-relative-power;delay-relative-to-response-origin"


def scalar(data, name):
    import numpy as np

    value = np.asarray(data[name])
    if value.size != 1 or not np.issubdtype(value.dtype, np.number) or np.iscomplexobj(value):
        raise ValueError(f"{name} must be a real numeric scalar")
    result = float(value.item())
    if not math.isfinite(result) or result <= 0:
        raise ValueError(f"{name} must be finite and positive")
    return result


def summarize(data, threshold_db, source_hash):
    import numpy as np

    if not math.isfinite(threshold_db) or threshold_db > 0:
        raise ValueError("relative power threshold must be finite and at most 0 dB")
    cutoff = 10.0 ** (threshold_db / 10.0)
    if cutoff == 0:
        raise ValueError("relative power threshold is too small to represent")
    frequency, slow_rate, delay_rate = (scalar(data, name) for name in ("fc", "fs_t", "fs_tau"))
    response = np.asarray(data["h"])
    if (response.ndim != 2 or not response.shape[0] or not response.shape[1]
            or not np.issubdtype(response.dtype, np.number) or not np.all(np.isfinite(response))):
        raise ValueError("h must be a nonempty finite numeric slow-time by delay matrix")
    result = []
    for index, row in enumerate(response):
        amplitude = np.abs(row)
        peak = float(np.max(amplitude))
        if not math.isfinite(peak) or peak <= 0:
            raise ValueError(f"response row {index} has no finite nonzero peak")
        # Normalize before squaring to avoid overflow and preserve ratios.
        power = np.square(amplitude / peak)
        selected = np.flatnonzero(power >= cutoff)
        weights = power[selected]
        delay = selected.astype(float) / delay_rate
        weight_sum = float(np.sum(weights))
        mean = float(np.dot(weights, delay) / weight_sum)
        spread = math.sqrt(float(np.dot(weights, np.square(delay - mean)) / weight_sum))
        if not all(map(math.isfinite, (index / slow_rate, float(delay[0]), spread))):
            raise ValueError(f"response row {index} has unrepresentable sample times")
        result.append((index / slow_rate, frequency, float(delay[0]), spread,
                       NORMALIZATION, threshold_db, len(selected), slow_rate,
                       delay_rate, source_hash))
    return result


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--input", type=Path, required=True, help="user-supplied Watermark 1.0 MAT file")
    parser.add_argument("--output", type=Path, required=True, help="diagnostic CSV")
    parser.add_argument("--threshold-db", type=float, required=True,
                        help="inclusive power threshold in dB relative to each response row's peak")
    args = parser.parse_args(argv)
    try:
        if args.input.resolve() == args.output.resolve():
            raise ValueError("input and output paths must differ")
        from scipy.io import loadmat

        source_bytes = args.input.read_bytes()
        digest = hashlib.sha256(source_bytes).hexdigest()
        data = loadmat(io.BytesIO(source_bytes), variable_names=("h", "fc", "fs_t", "fs_tau"))
        rows = summarize(data, args.threshold_db, digest)
        args.output.parent.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=args.output.parent) as directory:
            staged = Path(directory) / "diagnostic.csv"
            with staged.open("w", newline="", encoding="utf-8") as target:
                writer = csv.writer(target, lineterminator="\n")
                writer.writerow(FIELDS)
                writer.writerows(rows)
            os.replace(staged, args.output)
    except (OSError, ValueError, KeyError, TypeError, ImportError) as error:
        parser.exit(2, f"convert_measured_channel: {error}\n")


if __name__ == "__main__":
    main()
