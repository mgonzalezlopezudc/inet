#!/usr/bin/env python3
"""Convert prepared receiver-referred noise to an INET acoustic multiplier."""
# SPDX-License-Identifier: LGPL-3.0-or-later
import argparse
import csv
import math
from pathlib import Path


def schedule(path, reference_w):
    if not math.isfinite(reference_w) or reference_w <= 0:
        raise ValueError("reference power must be positive and finite")
    values = []
    with path.open(newline="") as stream:
        rows = csv.DictReader(stream)
        if rows.fieldnames != ["time_s", "noise_power_w"]:
            raise ValueError("unexpected noise CSV columns")
        for row in rows:
            time, power = float(row["time_s"]), float(row["noise_power_w"])
            if not math.isfinite(time) or not math.isfinite(power) or time < 0 or power < 0:
                raise ValueError("time and power must be finite and nonnegative")
            if (not values and time != 0) or (values and time <= values[-1][0]):
                raise ValueError("times must start at zero and increase")
            scale = power / reference_w
            if not math.isfinite(scale):
                raise ValueError("noise multiplier exceeds the finite range")
            values.append((time, scale))
    if not values or len(values) > 1024:
        raise ValueError("one to 1024 samples are required")
    return " ".join(f"{time:.17g} {scale:.17g}" for time, scale in values)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("noise", type=Path)
    parser.add_argument("--reference-w", type=float, required=True,
                        help="integrated analytical background power in the receiver band")
    args = parser.parse_args()
    try:
        print('*.acousticMedium.backgroundNoise.typename = "AcousticBackgroundNoise"')
        print('*.acousticMedium.backgroundNoise.scaleSchedule = "' +
              schedule(args.noise, args.reference_w) + '"')
    except (ValueError, OSError) as exc:
        parser.exit(2, f"noise schedule: {exc}\n")


if __name__ == "__main__":
    main()
