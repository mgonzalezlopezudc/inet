# SPDX-License-Identifier: LGPL-3.0-or-later

"""Generate one of the static laboratory range traces before running replay."""

import argparse
import csv
import math
import random
from pathlib import Path

from lab_fixture import FIXTURE_FRAME, FIXTURE_GEOMETRY
from range_trace import HEADER


def generate(path: Path, seed: int | None):
    # These are generated fixtures. Replay never imports this truth position.
    truth = (1, 1, 1)
    rng = random.Random(seed) if seed is not None else None
    with path.open("x", encoding="utf-8", newline="") as stream:
        writer = csv.writer(stream, lineterminator="\n")
        writer.writerow(HEADER)
        for time_ns in (0, 5):
            for name, position in FIXTURE_GEOMETRY:
                error = 0 if rng is None else 0.02 + 0.01 * (2 * rng.random() - 1)
                distance = math.dist(position, truth) + error
                writer.writerow((FIXTURE_FRAME, name, time_ns, format(distance, ".17g"), 1))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path, help="path for the new CSV")
    parser.add_argument("--seed", type=int, help="enable seeded positive measurement error")
    args = parser.parse_args()
    generate(args.output, args.seed)


if __name__ == "__main__":
    main()
