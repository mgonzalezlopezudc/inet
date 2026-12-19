#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later

"""Check pre-decode support for a 64-bit JANUS acoustic reception study."""

import argparse
import bisect
import csv
import hashlib
import io
import json
import math
from collections import Counter
from pathlib import Path


ALPHA = 0.05
TOLERANCE = 0.10
COLUMNS = "group,source,receiver,offer,profile,eligible,linearSnir,reason".split(",")
SPLITS = ("calibration", "holdout")


def digest(data):
    return hashlib.sha256(data).hexdigest()


def half_width(bins, effective_groups):
    return math.sqrt(math.log(2 * bins / ALPHA) / (2 * effective_groups))


def upper_bound(groups, bins):
    """Best possible case, with every group equally represented in every bin."""
    if groups < 1 or bins < 3:
        raise ValueError("need a positive group count and at least three bins")
    calibration = groups * 3 // 5
    holdout = groups - calibration
    width = half_width(bins, holdout)
    return dict(calibrationGroups=calibration, holdoutGroups=holdout, bins=bins,
                minimumEffectiveGroupsPerBin=math.ceil(math.log(2 * bins / ALPHA) / (2 * TOLERANCE**2)),
                optimisticHalfWidth=width, feasible=width <= TOLERANCE and calibration >= 20)


def group_split(collection, groups):
    """Keep all receivers and offers from one independent acquisition together."""
    ordered = sorted(groups, key=lambda group: (digest((collection + "\0" + group).encode()), group))
    cut = len(ordered) * 3 // 5
    return {group: "calibration" if i < cut else "holdout" for i, group in enumerate(ordered)}


def unique_fields(pairs):
    fields = {}
    for key, value in pairs:
        if key in fields:
            raise ValueError(f"duplicate field {key!r}")
        fields[key] = value
    return fields


def identifier(value):
    return isinstance(value, str) and value.isprintable() and value and value == value.strip()


def screen(design_bytes, inventory_bytes):
    design = json.loads(design_bytes, object_pairs_hook=unique_fields)
    descriptions = {"collection", "profile", "license", "groupDefinition", "eligibilityRule",
                    "decoderVersion", "waveformReference", "clockAlignment"}
    fields = descriptions | {"kind", "statistic", "edgesDb", "inventorySha256", "scheduledAttempts"}
    if not isinstance(design, dict) or set(design) != fields:
        raise ValueError("unexpected study design fields")
    if not all(identifier(design[k]) for k in descriptions):
        raise ValueError("missing or malformed study provenance")
    if design["kind"] not in ("synthetic", "candidate") or design["statistic"] not in ("min", "mean"):
        raise ValueError("unsupported study kind or whole-frame statistic")
    if design["inventorySha256"] != digest(inventory_bytes):
        raise ValueError("inventory digest mismatch")
    edges = design["edgesDb"]
    if (not isinstance(edges, list) or len(edges) < 4 or
            any(type(x) not in (int, float) or not math.isfinite(x) for x in edges) or
            any(a >= b for a, b in zip(edges, edges[1:]))):
        raise ValueError("need at least three ordered bins with finite edges")
    knots = [a / 2 + b / 2 for a, b in zip(edges, edges[1:])]
    if any(not a < k < b for a, k, b in zip(edges, knots, edges[1:])):
        raise ValueError("bin midpoint cannot be represented")

    reader = csv.reader(io.StringIO(inventory_bytes.decode("utf-8"), newline=""), strict=True)
    if next(reader, None) != COLUMNS:
        raise ValueError("expected pre-decode inventory columns only")
    identities, offers, eligible = set(), {}, []
    for row in reader:
        if len(row) != len(COLUMNS) or not all(identifier(value) for value in row[:5]):
            raise ValueError(f"invalid inventory line {reader.line_num}")
        group, source, receiver, offer, profile, attempted, statistic, reason = row
        if profile != design["profile"]:
            raise ValueError("mixed or unexpected profile")
        if offers.setdefault((source, offer), group) != group:
            raise ValueError("same offer in different groups")
        key = source, receiver, offer
        if key in identities:
            raise ValueError(f"duplicate receiver attempt {key}")
        identities.add(key)
        if attempted == "no" and identifier(reason) and not statistic:
            continue
        if attempted != "yes" or reason or not statistic:
            raise ValueError(f"unresolved eligibility or statistic on line {reader.line_num}")
        linear = float(statistic)
        if not math.isfinite(linear) or linear <= 0:
            raise ValueError("eligible attempts require positive finite whole-frame linear SNIR")
        eligible.append((group, 10 * math.log10(linear)))
    if (type(design["scheduledAttempts"]) is not int or
            len(identities) != design["scheduledAttempts"] or not identities):
        raise ValueError("scheduled receiver-attempt count mismatch or empty inventory")

    split = group_split(design["collection"], set(offers.values()))
    counts = {name: [Counter() for _ in knots] for name in SPLITS}
    outside = Counter()
    for group, db in eligible:
        name = split[group]
        if not edges[0] <= db <= edges[-1]:
            outside[name + "OutsideEdges"] += 1
        elif name == "holdout" and not knots[0] <= db <= knots[-1]:
            outside["holdoutOuterHalfBins"] += 1
        else:
            index = min(bisect.bisect_right(edges, db) - 1, len(knots) - 1)
            counts[name][index][group] += 1

    report = upper_bound(len(split), len(knots))
    report.update(kind=design["kind"], designSha256=digest(design_bytes),
                  inventorySha256=digest(inventory_bytes), toolSha256=digest(Path(__file__).read_bytes()),
                  splits=split, splitSha256=digest(json.dumps(split, sort_keys=True).encode()),
                  scheduled=len(identities), eligible=len(eligible), ineligible=len(identities)-len(eligible),
                  excluded=dict(outside), knotsDb=knots, alpha=ALPHA, tolerance=TOLERANCE,
                  stage="pre-decode support only", results=[])
    for name in SPLITS:
        for knot, groups in zip(knots, counts[name]):
            n = sum(groups.values())
            effective = n**2 / sum(count**2 for count in groups.values()) if n else 0
            width = half_width(len(knots), effective) if n and name == "holdout" else None
            sufficient = n >= 30 and len(groups) >= 10 and (name == "calibration" or width <= TOLERANCE)
            report["feasible"] &= sufficient
            report["results"].append(dict(split=name, knotDb=knot, attempts=n, groups=len(groups),
                                          effectiveGroups=effective, halfWidth=width, sufficient=sufficient))
    return report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)
    bound = commands.add_parser("bound", help="screen an optimistic independent group count")
    bound.add_argument("groups", type=int)
    bound.add_argument("--bins", type=int, default=3)
    inventory = commands.add_parser("screen", help="check the frozen design and pre-decode inventory")
    inventory.add_argument("design", type=Path)
    inventory.add_argument("inventory", type=Path)
    args = parser.parse_args()
    try:
        if args.command == "bound":
            result = upper_bound(args.groups, args.bins)
        else:
            result = screen(args.design.read_bytes(), args.inventory.read_bytes())
    except (OSError, ValueError, OverflowError, csv.Error) as error:
        parser.error(str(error))
    print(json.dumps(result, indent=2, allow_nan=False, sort_keys=True))
    return 0 if result["feasible"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
