#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later

"""Generate bounded inputs for the synthetic BELLHOP profile."""

import argparse

from bellhopgeneration import write_inputs
from validate_channel_dataset import DatasetError


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("request")
    parser.add_argument("output")
    args = parser.parse_args()
    try:
        write_inputs(args.request, args.output)
    except (DatasetError, OSError) as error:
        parser.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()
