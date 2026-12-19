#!/usr/bin/env python3
"""Analyze the dashboard-generated CustomOcean NED and INI run."""
import argparse
import json
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
from observatory import read_results

NETWORK = "inet.showcases.maritimecapstone.missions.DashboardOceanNetwork"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path, help="directory containing CustomOcean result files")
    parser.add_argument("--output", type=Path, required=True, help="new dashboard JSON file")
    args = parser.parse_args()
    run = read_results(args.directory, "CustomOcean", reconstruct_positions=True, network=NETWORK)
    with args.output.open("x", encoding="utf-8") as file:
        json.dump([run], file, allow_nan=False)
    print(f"Validated {run['counts'][2]} unique shore receipts from {run['counts'][0]} observations")


if __name__ == "__main__":
    main()
