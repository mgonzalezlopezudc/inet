#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later

"""Convert pressure-domain levels to INET's acoustic reference convention."""

import argparse
import json
import math


REFERENCE_FACTOR = 1 / (1025 * 1500)
REFERENCE_PRESSURE_SQUARED = 1e-12


def equivalent_power(level_db, reference_factor=REFERENCE_FACTOR):
    """Convert dB re squared µPa, or dB re squared µPa/Hz, to W or W/Hz."""
    if not math.isfinite(level_db) or not math.isfinite(reference_factor) or reference_factor <= 0:
        raise ValueError("the level must be finite and the reference factor must be finite and positive")
    try:
        power = reference_factor * REFERENCE_PRESSURE_SQUARED * 10 ** (level_db / 10)
    except OverflowError as error:
        raise ValueError("the equivalent power is outside the representable range") from error
    if not math.isfinite(power) or power <= 0:
        raise ValueError("the equivalent power is outside the representable range")
    return power


def link_budget(source_level_db, loss_db, noise_level_db_per_hz, bandwidth_hz,
                reference_factor=REFERENCE_FACTOR):
    if not math.isfinite(loss_db) or loss_db < 0:
        raise ValueError("transmission loss must be finite and nonnegative")
    if not math.isfinite(bandwidth_hz) or bandwidth_hz <= 0:
        raise ValueError("bandwidth in Hz must be finite and positive")
    source = equivalent_power(source_level_db, reference_factor)
    received = equivalent_power(source_level_db - loss_db, reference_factor)
    noise_psd = equivalent_power(noise_level_db_per_hz, reference_factor)
    noise = noise_psd * bandwidth_hz
    if not math.isfinite(noise) or noise <= 0:
        raise ValueError("integrated noise is outside the representable range")
    return {
        "source_equivalent_w": source,
        "received_equivalent_w": received,
        "noise_w_per_hz": noise_psd,
        "integrated_noise_w": noise,
        "snr_db": 10 * (math.log10(received) - math.log10(noise)),
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source-db-re-upa-at-1m", required=True, type=float)
    parser.add_argument("--loss-db", required=True, type=float)
    parser.add_argument("--noise-db-re-upa2-per-hz", required=True, type=float)
    parser.add_argument("--bandwidth-hz", required=True, type=float)
    args = parser.parse_args()
    try:
        budget = link_budget(args.source_db_re_upa_at_1m, args.loss_db,
                             args.noise_db_re_upa2_per_hz, args.bandwidth_hz)
    except ValueError as error:
        parser.error(str(error))
    print(json.dumps(budget, indent=2))


if __name__ == "__main__":
    main()
