# SPDX-License-Identifier: LGPL-3.0-or-later

"""Compare exact and biased traces after estimation in the static lab fixture."""

import argparse
import csv
import math
import sys
from pathlib import Path

from estimate_static_position import replay_estimates
from lab_fixture import FIXTURE_FRAME, FIXTURE_GEOMETRY
from range_trace import load_trace


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("exact", type=Path, help="reference CSV generated without a seed")
    parser.add_argument("biased", type=Path, help="comparison CSV generated with a recorded seed")
    args = parser.parse_args()

    reference_ids = tuple(reference for reference, _ in FIXTURE_GEOMETRY)
    comparisons = []
    try:
        for label, path in (("exact", args.exact), ("biased", args.biased)):
            observations = load_trace(path, FIXTURE_FRAME, reference_ids)
            comparisons.append((label, tuple(replay_estimates(observations, end_ns=16, max_age_ns=10))))
    except (OSError, ValueError) as error:
        parser.exit(1, f"{error}\n")

    # The independent fixture truth is used only after both estimates are available.
    truth = (1, 1, 1)
    writer = csv.writer(sys.stdout, lineterminator="\n")
    writer.writerow(("fixture", "evaluationTimeNs", "observationTimeNs", "status", "residualM", "errorM"))
    for label, estimates in comparisons:
        for tick, estimate in estimates:
            error = math.dist(estimate.position_m, truth) if estimate.position_m is not None else None
            writer.writerow(
                (label, tick, estimate.observation_time_ns, estimate.status.value, estimate.residual_m, error)
            )


if __name__ == "__main__":
    main()
