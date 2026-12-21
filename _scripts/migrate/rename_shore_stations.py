#!/usr/bin/env python3
"""Rename AIS and VDES shore node types in explicitly selected text files."""

import argparse
from pathlib import Path
import re


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("files", nargs="+", type=Path, help="model files to edit in place")
    args = parser.parse_args()
    pattern = re.compile(rb"\b(Ais|Vdes)BaseStation\b")
    for path in args.files:
        original = path.read_bytes()
        updated = pattern.sub(rb"\1ShoreStation", original)
        if original != updated:
            path.write_bytes(updated)
            print(path)


if __name__ == "__main__":
    main()
