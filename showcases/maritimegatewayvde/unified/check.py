#!/usr/bin/env python3
"""Verify the complete joint UDP, TER, SAT and BPv7 comparison from its captures."""

import argparse
import csv
import subprocess
from pathlib import Path


CASES = {
    "UnifiedUdp": [(42, 0, "udp", 15)],
    "UnifiedTer": [(42, 0, "ter", 15)],
    "UnifiedSat": [(42, 0, "sat", 15)],
    "UnifiedDtn": [(42, 0, "dtn", 15)],
    "UnifiedMissed": [(42, 0, "dtn", 15)],
    "UnifiedSequence": [(42, index, bearer, 1 << index)
                        for index, bearer in enumerate(("udp", "ter", "sat", "dtn"))],
    "UnifiedDeadline": [(42, seq, "udp", 15) for seq in range(5)],
    "UnifiedFresh": [(42, seq, "udp", 15) for seq in (3, 0, 4, 1, 2)],
    "UnifiedTwoSources": [(source, seq, "udp", 15) for source, seq in
                          ((42, 3), (42, 0), (43, 0), (42, 1), (42, 4), (42, 2))],
}


def read_events(path):
    with path.open(newline="") as stream:
        rows = list(csv.DictReader(stream))
    if not rows or rows[-1]["event"] != "finished":
        raise ValueError(f"Incomplete capture {path}")
    return rows


def check(directory, name):
    direct = read_events(directory / f"{name}.csv")
    bundles = read_events(directory / f"{name}-dtn.csv")

    def shared(rows):
        return [r for r in rows if r["event"] not in ("receipt", "sinkTotal")]

    if shared(direct) != shared(bundles):
        raise ValueError(f"{name} has inconsistent gateway captures")
    handoffs = [r for r in direct if r["event"] == "handoff"]
    actual = [(int(r["source_id"]), int(r["sequence"]), r["bearer"], int(r["ready_mask"]))
              for r in handoffs]
    if actual != CASES[name]:
        raise ValueError(f"{name} unexpected handoffs {actual}")
    wire = sorted(r["wire_hex"] for r in handoffs)
    for event in ("sent", "admission"):
        if sorted(r["wire_hex"] for r in direct if r["event"] == event) != wire:
            raise ValueError(f"{name} mismatched {event} records")
    requests = sorted((r["bearer"], r["request_id"], r["source_id"], r["sequence"], "0")
                      for r in handoffs if r["bearer"] != "udp")
    results = sorted((r["bearer"], r["request_id"], r["source_id"], r["sequence"], r["result"])
                     for r in direct if r["event"] == "completion")
    if results != requests:
        raise ValueError(f"{name} missing or unsuccessful local service result")
    for rows, dtn in ((direct, False), (bundles, True)):
        expected = sorted(r["wire_hex"] for r in handoffs
                          if (r["bearer"] == "dtn") == dtn and name != "UnifiedMissed")
        received = sorted(r["wire_hex"] for r in rows if r["event"] == "receipt")
        totals = [int(r["result"]) for r in rows if r["event"] == "sinkTotal"]
        if received != expected or totals != [len(expected)]:
            raise ValueError(f"{name} incorrect {'BPv7' if dtn else 'direct'} shore deliveries")
    if name == "UnifiedMissed":
        scalar = "scalar UnifiedObservation.gateway.agent expired 1"
        if scalar not in (directory / f"{name}.sca").read_text().splitlines():
            raise ValueError("The missed-contact control must expire at the gateway")
    print(f"{name} passed")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path, help="result directory")
    parser.add_argument("--run", choices=("debug", "release"), help="run INET before checking")
    args = parser.parse_args()
    directory = args.directory.resolve()
    if args.run:
        directory.mkdir(parents=True, exist_ok=True)
    for name in CASES:
        if args.run:
            with (directory / f"{name}.log").open("w") as log:
                subprocess.run(["inet", f"--{args.run}", "-u", "Cmdenv", "-c", name,
                                "-r", "0", f"--result-dir={directory}"], check=True,
                               cwd=Path(__file__).resolve().parent, stdout=log, stderr=subprocess.STDOUT)
        check(directory, name)


if __name__ == "__main__":
    main()
