#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later

"""Check and summarize the captured scheduled observation experiment."""

import argparse
import csv
import math
import sys
from pathlib import Path


CONFIGURATIONS = ("DbrLive", "NoRelay", "NoFix")
HORIZON = 40_000_000_000
PATH = ("sourceModule", "relayModule", "surfaceModule", "gatewayModule",
        "surfaceClaModule", "relayClaModule", "shoreClaModule", "shoreSinkModule")


def summarize(configuration, directory):
    path = directory / (configuration + "-#0.csv")
    with path.open(newline="") as stream:
        rows = list(csv.DictReader(stream))
    if not rows or rows[-1]["event"] != "finish" or int(rows[-1]["tick"]) != HORIZON:
        raise ValueError(f"{path} lacks the complete 40 s capture")
    events = {name: {} for name in PATH}
    states, previous = [], -1
    for row in rows:
        tick = int(row["tick"])
        if tick < previous or not 0 <= tick <= HORIZON:
            raise ValueError(f"{path} has unordered or out-of-range events")
        previous = tick
        kind = row["event"]
        if kind == "estimate":
            status = int(row["status"])
            if status == 5:
                coordinates = tuple(float(row[k]) for k in ("x", "y", "z"))
                expiry = int(row["expiry_tick"])
                if not all(math.isfinite(x) for x in coordinates) or expiry <= tick:
                    raise ValueError(f"{path} contains an invalid position")
                error = math.dist(coordinates, (85, 65, -11))
            else:
                expiry, error = tick, None
            states.append((tick, status, expiry, error))
        elif kind in events:
            sequence = int(row["sequence"])
            creation = int(row["creation_tick"])
            if int(row["origin"]) != 42 or sequence not in range(4) or creation != 2_430_000_000 + sequence * 2_000_000_000:
                raise ValueError(f"{path} has an unexpected observation identity")
            if sequence in events[kind] or tick < creation or tick >= creation + 30_000_000_000:
                raise ValueError(f"{path} has a duplicate, premature or expired path event")
            if kind in ("surfaceClaModule", "relayClaModule"):
                expected_contact = "surface-relay" if kind == "surfaceClaModule" else "relay-shore"
                start, end = (11_000_000_000, 12_000_000_000) if kind == "surfaceClaModule" else (14_000_000_000, 15_000_000_000)
                finish, forecast = int(row["service_finish_tick"]), int(row["forecast_arrival_tick"])
                if row["contact"] != expected_contact or not start <= tick < finish <= end or forecast < finish:
                    raise ValueError(f"{path} has an invalid scheduled contact")
            events[kind][sequence] = tick
        elif kind != "finish":
            raise ValueError(f"{path} has an unknown event {kind}")
    expected = {1, 3} if configuration == "DbrLive" else set()
    if set(events["sourceModule"]) != {0, 1, 2, 3} or any(set(events[k]) != expected for k in PATH[1:]):
        raise ValueError(f"{path} has missing or extra identities")
    for sequence in expected:
        if any(events[a][sequence] > events[b][sequence] for a, b in zip(PATH, PATH[1:])):
            raise ValueError(f"{path} has a path event before its predecessor")
    if not states or states[0][0] != 0:
        raise ValueError(f"{path} lacks the initial estimator state")
    valid, weighted_error = 0, 0.0
    for i, (start, status, expiry, error) in enumerate(states):
        end = states[i + 1][0] if i + 1 < len(states) else HORIZON
        if status == 5:
            span = max(0, min(end, expiry, HORIZON) - start)
            valid += span
            weighted_error += span * error
    delivered = len(expected)
    ages = [(events["shoreSinkModule"][i] - events["sourceModule"][i]) / 1e9 for i in expected]
    return (configuration, 4, len(events["surfaceModule"]), delivered, delivered / 4,
            sum(ages) / delivered if delivered else "", valid / HORIZON,
            weighted_error / valid if valid else "")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("results", type=Path)
    args = parser.parse_args()
    writer = csv.writer(sys.stdout, lineterminator="\n")
    writer.writerow(("configuration", "offered", "surface_received", "shore_delivered",
                     "deadline_delivery_ratio", "mean_delivered_age_s", "position_valid_fraction",
                     "mean_valid_position_error_m"))
    writer.writerows(summarize(configuration, args.results) for configuration in CONFIGURATIONS)


if __name__ == "__main__":
    main()
