#!/usr/bin/env python3
"""Fit and evaluate a screened packet-error profile on independent groups."""
# SPDX-License-Identifier: LGPL-3.0-or-later
import argparse
import bisect
import csv
import hashlib
import io
import json
import math
from pathlib import Path

from qualify import screen


def evaluate(design_bytes, inventory_bytes, outcomes_bytes):
    support = screen(design_bytes, inventory_bytes)
    if not support["feasible"]:
        raise ValueError("pre-decode support is insufficient")
    design = json.loads(design_bytes)
    inventory = list(csv.DictReader(io.StringIO(inventory_bytes.decode())))
    rows = csv.DictReader(io.StringIO(outcomes_bytes.decode()))
    if rows.fieldnames != ["group", "source", "receiver", "offer", "decoded"]:
        raise ValueError("unexpected outcome columns")
    outcomes = {}
    for row in rows:
        key = tuple(row[k] for k in ("group", "source", "receiver", "offer"))
        if key in outcomes or row["decoded"] not in ("0", "1"):
            raise ValueError("duplicate or invalid outcome")
        outcomes[key] = int(row["decoded"])
    expected = {tuple(row[k] for k in ("group", "source", "receiver", "offer"))
                for row in inventory if row["eligible"] == "yes"}
    if outcomes.keys() != expected:
        raise ValueError("outcomes must match every eligible receiver attempt")
    edges = design["edgesDb"]
    knots = support["knotsDb"]
    bins = [[] for _ in knots]
    holdout = []
    for row in inventory:
        if row["eligible"] != "yes":
            continue
        key = tuple(row[k] for k in ("group", "source", "receiver", "offer"))
        db = 10 * math.log10(float(row["linearSnir"]))
        if support["splits"][row["group"]] == "calibration" and edges[0] <= db <= edges[-1]:
            bins[min(bisect.bisect_right(edges, db) - 1, len(knots) - 1)].append(1 - outcomes[key])
        elif support["splits"][row["group"]] == "holdout" and knots[0] <= db <= knots[-1]:
            holdout.append((db, 1 - outcomes[key]))
    estimates = [sum(b) / len(b) for b in bins]
    def prediction(db):
        i = min(bisect.bisect_right(knots, db) - 1, len(knots) - 2)
        weight = (db - knots[i]) / (knots[i + 1] - knots[i])
        return estimates[i] * (1 - weight) + estimates[i + 1] * weight
    squared = [(prediction(db) - observed)**2 for db, observed in holdout]
    return {"stage": "held-out evaluation", "kind": design["kind"],
            "inventorySha256": support["inventorySha256"], "designSha256": support["designSha256"],
            "splitSha256": support["splitSha256"],
            "outcomesSha256": hashlib.sha256(outcomes_bytes).hexdigest(),
            "knotsDb": knots, "calibrationPacketError": estimates,
            "calibrationAttempts": [len(b) for b in bins], "holdoutAttempts": len(holdout),
            "holdoutGroups": len({row["group"] for row in inventory if row["eligible"] == "yes"
                                  and support["splits"][row["group"]] == "holdout"
                                  and knots[0] <= 10 * math.log10(float(row["linearSnir"])) <= knots[-1]}),
            "holdoutBrier": sum(squared) / len(squared)}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("design", type=Path)
    parser.add_argument("inventory", type=Path)
    parser.add_argument("outcomes", type=Path)
    args = parser.parse_args()
    try:
        result = evaluate(args.design.read_bytes(), args.inventory.read_bytes(), args.outcomes.read_bytes())
        print(json.dumps(result, indent=2, allow_nan=False))
    except (OSError, ValueError, UnicodeError, csv.Error) as exc:
        parser.exit(2, f"evaluate: {exc}\n")


if __name__ == "__main__":
    main()
