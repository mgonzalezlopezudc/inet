# SPDX-License-Identifier: LGPL-3.0-or-later
"""Cross-check gateway learning against both independent shore captures."""
import json
import math
from pathlib import Path
import re
import sys

from check import read_events


SEQUENCE = ["udp", "ter", "sat", "dtn"]
# Bearers, transmitted replies, timely confirmations, ignored packets.
CASES = {
    "ReturnSequence": (SEQUENCE, 4, 4, 0),
    "ReturnQuick": (["dtn"] + ["udp"] * 4, 5, 4, 1),
    "ReturnPatient": (["dtn"] * 5, 5, 5, 0),
    "ReturnClosed": (SEQUENCE, 0, 0, 0),
    "ReturnWrongPort": (SEQUENCE, 4, 0, 4),
    "ReturnPartial": (SEQUENCE, 2, 2, 0),
    "ReturnUdp": (["udp"], 1, 1, 0),
    "ReturnTight": (["udp"], 1, 0, 1),
    "ReturnBoundary": (["udp"], 1, 0, 1),
    "ReturnOneTick": (["udp"], 1, 1, 0),
    "IdealTight": (["udp"], None, 1, 0),
}


def verify(directory, name):
    paths, sent, timely, ignored = CASES[name]
    direct = read_events(directory / f"{name}.csv")
    bundles = read_events(directory / f"{name}-dtn.csv")
    handoffs = [r for r in direct if r["event"] == "handoff"]
    if [r["bearer"] for r in handoffs] != paths:
        raise ValueError(f"{name} unexpected path sequence")
    receipts = {}
    for rows, dtn in ((direct, False), (bundles, True)):
        received = [r for r in rows if r["event"] == "receipt"]
        expected = [r["wire_hex"] for r in handoffs if (r["bearer"] == "dtn") == dtn]
        if sorted(r["wire_hex"] for r in received) != sorted(expected):
            raise ValueError(f"{name} incomplete or altered forward delivery")
        receipts.update({r["wire_hex"]: int(r["time_ticks"]) for r in received})
    scalars = dict(re.findall(r"^scalar UnifiedObservation\.(?:gateway\.app\[0\]|shore\.app\[3\]) (\w+) (\S+)",
                              (directory / f"{name}.sca").read_text(), re.M))
    checks = dict(timelyReceipts=timely, confirmationTimeouts=len(paths) - timely, ambiguousHandoffs=0)
    if sent is not None:
        checks.update(receiptsSent=sent, receiptsUnavailable=len(paths) - sent,
                      ignoredReceipts=ignored, receiptErrors=0)
    if name in ("ReturnSequence", "ReturnOneTick", "ReturnUdp", "IdealTight"):
        # A 21-byte UDP receipt on the configured Ethernet adds 6.05 us.
        reverse = 0 if sent is None else 0.00000605
        for row in handoffs:
            index = SEQUENCE.index(row["bearer"])
            prior = [1, 5, 12, 18][index]
            forward = (receipts[row["wire_hex"]] - int(row["time_ticks"])) * 10**int(row["scale_exp"])
            checks[f"bearer{index + 2}Delay"] = 0.25 * prior + 0.75 * (forward + reverse)
    if name in ("ReturnQuick", "ReturnPatient"):
        checks["bearer5Probability"] = 0.25 if name == "ReturnQuick" else 1
    for key, expected in checks.items():
        if not math.isclose(float(scalars[key]), expected, rel_tol=0, abs_tol=1e-11):
            raise ValueError(f"{name} {key} expected {expected}, found {scalars[key]}")
    print(name, len(paths), sent, timely, ignored)


def main(root):
    results = json.loads((root / "results.json").read_text())
    if len(results) != len(CASES) or {r["config"] for r in results} != set(CASES):
        raise ValueError("Incomplete receipt campaign")
    for result in results:
        if result["status"] or "error" in result:
            raise ValueError(result)
        verify(root / result["directory"], result["config"])


if __name__ == "__main__":
    main(Path(sys.argv[1]))
