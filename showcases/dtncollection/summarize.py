#!/usr/bin/env python3
#
# SPDX-License-Identifier: LGPL-3.0-or-later
#

"""Read the standalone collection fixture's OMNeT++ scalar file."""

import argparse
import shlex
from decimal import Decimal
from pathlib import Path


def age_statistics(requested, arrival, horizon):
    if not Decimal(0) <= requested < horizon:
        raise ValueError("generation outside observation interval")
    if arrival is None:
        return Decimal(0), None
    if not requested <= arrival < horizon:
        raise ValueError("delivery outside observation interval")
    return horizon - arrival, (arrival + horizon) / 2 - requested


def stored_byte_seconds(wire_bytes, admitted_ns, released_ns):
    if admitted_ns is None or released_ns is None:
        return None
    if wire_bytes < 0 or admitted_ns < 0 or released_ns < admitted_ns:
        raise ValueError("invalid wire residence interval")
    return Decimal(wire_bytes) * (released_ns - admitted_ns) / 10**9


def summarize(path, horizon):
    values = {}
    with path.open(encoding="utf-8") as source:
        for line in source:
            if line.startswith("scalar DtnCollection."):
                _, module, name, value = shlex.split(line)
                key = (module.removeprefix("DtnCollection."), name)
                if key in values:
                    raise ValueError(f"{path} contains multiple runs or duplicate scalars")
                values[key] = Decimal(value)

    def scalar(node, component, name):
        return values[(f"{node}.app[0].{component}", name)]

    requested = scalar("sensor", "endpoint", "requestedAtNs") / 10**9
    delivered = scalar("receiver", "agent", "delivered")
    if delivered not in (0, 1) or not Decimal(0) <= requested < horizon:
        raise ValueError("unexpected delivery count or evaluation horizon")
    for node in ("sensor", "relay", "receiver"):
        submissions = scalar(node, "cla", "submitted")
        data_bytes = scalar(node, "cla", "submittedBytes")
        # This fixture sends one ADU byte per bundle and uses IPv4, UDP and PPP.
        overhead = data_bytes - submissions + 35 * submissions
        print(f"{node}: {submissions} submissions, {data_bytes} data bytes including credit envelopes, "
              f"{overhead} overhead bytes on data submissions, "
              f"{scalar(node, 'agent', 'expired')} expired records, "
              f"{scalar(node, 'agent', 'expiredBytes')} bundle bytes expired, "
              f"{scalar(node, 'agent', 'peakStoredBytes')} peak stored bundle bytes, "
              f"{scalar(node, 'agent', 'storedBytes')} final stored bundle bytes")
        if (f"{node}.app[0].cla", "offerAcknowledgments") in values:
            print(f"  {scalar(node, 'cla', 'creditsDebited')} credits debited, "
                  f"{scalar(node, 'cla', 'creditsGranted')} granted, "
                  f"{scalar(node, 'cla', 'offerAcknowledgments')} acknowledgments received")
    print("Stored byte-seconds unavailable from finish scalars alone.")
    if delivered == 0:
        print("Unique delivery count 0. Age coverage 0 s. Mean age unavailable.")
        return
    identity = (scalar("sensor", "endpoint", "acceptedCreationMs"), scalar("sensor", "endpoint", "acceptedSequence"))
    delivered_identity = (scalar("receiver", "endpoint", "deliveredCreationMs"), scalar("receiver", "endpoint", "deliveredSequence"))
    arrival = scalar("receiver", "endpoint", "deliveredAtNs") / 10**9
    if delivered_identity != identity or not requested <= arrival < horizon:
        raise ValueError("delivery identity or time does not match the recorded generation")
    coverage, mean_age = age_statistics(requested, arrival, horizon)
    print(f"Unique delivery count 1. First delivery delay {arrival - requested} s. "
          f"Age coverage {coverage} s ({coverage / horizon}). Mean age {mean_age} s. Area {coverage * mean_age} s².")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("scalar_file", type=Path)
    parser.add_argument("--horizon-seconds", type=Decimal, default=Decimal(30))
    args = parser.parse_args()
    try:
        summarize(args.scalar_file, args.horizon_seconds)
    except (OSError, KeyError, ValueError) as error:
        parser.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()
