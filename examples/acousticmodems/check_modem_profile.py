#!/usr/bin/env python3
#
# SPDX-License-Identifier: LGPL-3.0-or-later
#

"""Check the offline WHOI FSK Rate 0 timing descriptor."""

import argparse
import hashlib
import json
import re
from fractions import Fraction
from pathlib import Path


FIXED_FIELDS = {
    "version": 1,
    "modeId": "whoi-micromodem2-fsk-rate0",
    "serviceBits": 256,
    "bandwidthHz": 4000,
    "packetDurationSeconds": "3.9",
    "ciIncluded": False,
    "sourceUrl": "https://acomms.whoi.edu/micro-modem/installation-testing-troubleshooting/",
}
PROVENANCE_FIELDS = {"sourceRevisionOrRetrievedDate", "sourceSha256", "licenceOrAccessTerms"}


def reject_duplicate_keys(pairs):
    fields = {}
    for key, value in pairs:
        if key in fields:
            raise ValueError(f"duplicate descriptor field {key!r}")
        fields[key] = value
    return fields


def reject_nonfinite(value):
    raise ValueError(f"nonfinite JSON value {value}")


def check_descriptor(descriptor_path, source_path, time_scale_exponent, service_bits):
    """Validate the descriptor and return its exact duration in simulation ticks."""
    descriptor = json.loads(descriptor_path.read_text(encoding="utf-8"),
                            object_pairs_hook=reject_duplicate_keys,
                            parse_constant=reject_nonfinite)
    if not isinstance(descriptor, dict) or set(descriptor) != FIXED_FIELDS.keys() | PROVENANCE_FIELDS:
        raise ValueError("unexpected descriptor fields")
    for key, expected in FIXED_FIELDS.items():
        value = descriptor[key]
        if type(value) is not type(expected) or value != expected:
            raise ValueError(f"invalid descriptor field {key!r}")
    for key in PROVENANCE_FIELDS:
        if not isinstance(descriptor[key], str) or not descriptor[key].strip():
            raise ValueError(f"invalid provenance field {key!r}")
    if not re.fullmatch(r"[0-9a-f]{64}", descriptor["sourceSha256"]):
        raise ValueError("sourceSha256 must contain 64 lowercase hexadecimal digits")
    with source_path.open("rb") as source:
        digest = hashlib.sha256()
        for data in iter(lambda: source.read(65536), b""):
            digest.update(data)
    if digest.hexdigest() != descriptor["sourceSha256"]:
        raise ValueError("source artifact digest mismatch")
    if type(service_bits) is not int or service_bits != descriptor["serviceBits"]:
        raise ValueError("unsupported service unit length")
    if type(time_scale_exponent) is not int or not -18 <= time_scale_exponent <= 0:
        raise ValueError("time scale exponent must be an integer from -18 to 0")
    ticks = Fraction(descriptor["packetDurationSeconds"]) * 10 ** -time_scale_exponent
    if ticks.denominator != 1 or ticks > 2**63 - 1:
        raise ValueError("packet duration is outside the runtime tick representation")
    return ticks.numerator


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("descriptor", type=Path)
    parser.add_argument("--source", type=Path, required=True, help="retained WHOI HTML response")
    parser.add_argument("--time-scale-exponent", type=int, default=-9)
    parser.add_argument("--service-bits", type=int, default=256)
    args = parser.parse_args()
    try:
        ticks = check_descriptor(args.descriptor, args.source, args.time_scale_exponent, args.service_bits)
    except (OSError, ValueError) as error:
        parser.exit(1, f"{error}\n")
    print(f"{ticks} ticks at 10^{args.time_scale_exponent} s per tick")


if __name__ == "__main__":
    main()
