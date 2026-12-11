#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later

"""Compute offline delay spread and a single-path motion diagnostic."""

import argparse
from decimal import Decimal
from pathlib import Path

from convert_bellhop import parse_arrivals
from validate_channel_dataset import DatasetError, reduce_taps


def delay_spread(path, source_index, receiver_index, range_index):
    with path.open("rb") as stream:
        content = stream.read(4 * 1024 * 1024 + 1)
    if len(content) > 4 * 1024 * 1024:
        raise DatasetError("arrival export exceeds 4 MiB")
    export = parse_arrivals(content)
    indices = source_index, receiver_index, range_index
    if indices not in export.taps:
        raise DatasetError("arrival grid indices are out of range")
    return reduce_taps(export.taps[indices])


def frequency_shift(carrier_hz, start_s, end_s, start_delay_s, end_delay_s):
    """Return received minus transmitted frequency for a linear arrival-time map.

    Both delays must be measured from departure for the same path. The result
    is the exact frequency change in the affine model over this interval.
    """
    values = carrier_hz, start_s, end_s, start_delay_s, end_delay_s
    if any(not value.is_finite() for value in values):
        raise DatasetError("carrier, departure times and delays must be finite")
    if carrier_hz <= 0 or start_s < 0 or end_s <= start_s or min(start_delay_s, end_delay_s) < 0:
        raise DatasetError("expected a positive carrier, increasing departures and nonnegative delays")
    elapsed = end_s - start_s
    delay_change = end_delay_s - start_delay_s
    arrival_elapsed = elapsed + delay_change
    if arrival_elapsed <= 0:
        raise DatasetError("the path must have increasing arrival times")
    return -carrier_hz * delay_change / arrival_elapsed


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)
    spread = commands.add_parser("spread", help="reduce one checked BELLHOP arrival grid cell")
    spread.add_argument("arrivals", type=Path)
    for field in ("source-index", "receiver-index", "range-index"):
        spread.add_argument(f"--{field}", type=int, required=True, help="zero-based grid index")
    motion = commands.add_parser("shift", help="compare two departure-referenced delays of one identified path")
    for field in ("carrier-hz", "start-s", "end-s", "start-delay-s", "end-delay-s"):
        motion.add_argument(f"--{field}", type=Decimal, required=True)
    args = parser.parse_args()
    try:
        if args.command == "spread":
            first, gain, rms = delay_spread(args.arrivals, args.source_index, args.receiver_index, args.range_index)
            print(f"first_delay_s={first}\npower_gain={gain}\nrms_delay_spread_s={rms}")
        else:
            shift = frequency_shift(args.carrier_hz, args.start_s, args.end_s, args.start_delay_s, args.end_delay_s)
            print(f"frequency_shift_hz={shift}")
    except (OSError, ValueError, ArithmeticError) as error:
        parser.error(str(error))


if __name__ == "__main__":
    main()
