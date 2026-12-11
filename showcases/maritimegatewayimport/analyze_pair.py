#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later

"""Check and report the matched direct-path and imported-channel runs."""

import argparse
import csv
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "maritimegateway"))
import analyze_gateway


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("result_dir", type=Path)
    parser.add_argument("--plot", type=Path)
    args = parser.parse_args()
    analyze_gateway.EXPECTED_RECORDS["ImportedChannel"] = 8
    analyze_gateway.EXPECTED_RECORDS["PairedDirect"] = 8
    cases = ("PairedDirect", "ImportedChannel")
    rows = [analyze_gateway.measure(args.result_dir / f"{case}-#{seed}.sca")
            for case in cases for seed in range(5)]
    writer = csv.DictWriter(sys.stdout, fieldnames=rows[0].keys())
    writer.writeheader()
    writer.writerows(rows)
    if args.plot:
        import matplotlib
        matplotlib.use("Agg")
        import matplotlib.pyplot as plt
        fig, (delivery, delay) = plt.subplots(1, 2, figsize=(7, 3.4), layout="constrained")
        for axis, key, label in ((delivery, "unique_delivered", "Unique records delivered"),
                                 (delay, "mean_end_to_end_s", "Mean end-to-end delay (s)")):
            axis.bar((0, 1), [sum(row[key] for row in rows if row["config"] == case) / 5
                              for case in cases], color=("#127080", "#df9a36"))
            axis.set_xticks((0, 1), ("Direct path", "Synthetic import"))
            axis.set_ylabel(label)
            axis.spines[["top", "right"]].set_visible(False)
        fig.savefig(args.plot, dpi=180)
        plt.close(fig)


if __name__ == "__main__":
    main()
