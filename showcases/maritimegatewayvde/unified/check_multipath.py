# SPDX-License-Identifier: LGPL-3.0-or-later
"""Check replicated observation identities across independent shore captures."""
import json
from pathlib import Path
import re
import sys

from check import read_events


CASES = {
    "SamePath": ["udp", "udp"],
    "SplitTer": ["udp", "ter"],
    "SplitSat": ["udp", "sat"],
    "SplitBundle": ["udp", "dtn"],
    "SolePath": ["udp", "udp"],
    "ConfirmedPath": ["udp", "udp"],
    "SplitRadio": ["ter", "sat"],
    "SingleCopy": ["udp"],
    "MissBoth": ["udp", "udp"],
    "RecoverTer": ["udp", "ter"],
    "ShortDeadline": ["udp", "udp"],
}


def verify(directory, name):
    paths = CASES[name]
    direct = read_events(directory / f"{name}.csv")
    bundles = read_events(directory / f"{name}-dtn.csv")
    handoffs = [r for r in direct if r["event"] == "handoff"]
    if [r["bearer"] for r in handoffs] != paths:
        raise ValueError(f"{name} unexpected bearer sequence")
    sent = [r["wire_hex"] for r in direct if r["event"] == "sent"]
    if len(sent) != 1:
        raise ValueError(f"{name} expected one original observation")
    delivered = [p for p in paths if p != "udp" or name not in ("MissBoth", "RecoverTer")]
    for rows, event, count in ((direct, "admission", len(paths)), (direct, "handoff", len(paths)),
                               (direct, "receipt", len(delivered) - delivered.count("dtn")),
                               (bundles, "receipt", delivered.count("dtn"))):
        if [r["wire_hex"] for r in rows if r["event"] == event] != sent * count:
            raise ValueError(f"{name} incorrect {event} count or bytes")
    scalars = {(module, key): value for module, key, value in re.findall(
        r"^scalar UnifiedObservation\.(\w+\.app\[\d+\]) (\w+) (\S+)", (directory / f"{name}.sca").read_text(), re.M)}
    timely = int(name in ("SingleCopy", "ConfirmedPath"))
    expected = {
        "gateway.app[0]": dict(timelyReceipts=timely, confirmationTimeouts=0,
                               ignoredReceipts=len(delivered) - timely, ambiguousHandoffs=len(paths) - 1),
        "shore.app[3]": dict(receiptsSent=len(delivered)),
    }
    if len(paths) == 2:
        expected["source.app[0]"] = dict(acousticCopies=1)
    for index, count in [(0, len(delivered) - delivered.count("dtn")), (2, delivered.count("dtn"))]:
        expected[f"shore.app[{index}]"] = dict(unique=min(count, 1), duplicates=max(count - 1, 0))
    for module, checks in expected.items():
        for key, value in checks.items():
            if int(scalars[module, key]) != value:
                raise ValueError(f"{name} {module} {key} expected {value}, got {scalars[module, key]}")
    print(name, paths, len(delivered), timely)


def main(root):
    results = json.loads((root / "results.json").read_text())
    if sorted(r["config"] for r in results) != sorted(CASES):
        raise ValueError("Incomplete multipath campaign")
    for result in results:
        if result["status"] or "error" in result:
            raise ValueError(result)
        verify(root / result["directory"], result["config"])


if __name__ == "__main__":
    main(Path(sys.argv[1]))
