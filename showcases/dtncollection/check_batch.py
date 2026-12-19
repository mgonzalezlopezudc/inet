# SPDX-License-Identifier: LGPL-3.0-or-later
"""Check symbol scheduling, storage and independent batch reconstruction."""
import json
from pathlib import Path
import re
import sys


# Planned symbols, accepted symbols, peak relay bytes, received and recovery masks in priority order.
CASES = {
    "BatchFull": (9, 9, 633, "777", "333"),
    "BatchInterleaved": (9, 9, 633, "777", "555"),
    "BatchSix": (9, 9, 633, "770", "330"),
    "BatchSpread": (9, 9, 633, "333", "333"),
    "BatchBudget": (6, 6, 422, "333", "333"),
    "BatchSeven": (7, 7, 495, "733", "333"),
    "BatchShort": (9, 9, 633, "300", "300"),
    "BatchShortSpread": (9, 9, 633, "110", "000"),
    "BatchTwo": (2, 2, 146, "300", "300"),
    "BatchOne": (0, 0, 0, "000", "000"),
    "BatchStore": (9, 6, 422, "555", "555"),
    "BatchData": (6, 6, 422, "333", "333"),
}


FORECAST = {
    "ForecastSix": (6, 6, 422, "333", "333"),
    "ForecastSource": (4, 4, 282, "330", "330"),
    "ForecastRelay": (3, 3, 219, "700", "300"),
    "ForecastOverlap": (4, 4, 282, "330", "330"),
    "ForecastMiss": (0, 0, 0, "000", "000"),
    "ForecastExpiry": (0, 0, 0, "000", "000"),
    "ForecastTick": (2, 2, 146, "300", "300"),
    "ForecastCapped": (2, 2, 146, "300", "300"),
}


def verify(root, cases):
    results = json.loads((root / "results.json").read_text())
    if sorted(r["config"] for r in results) != sorted(cases):
        raise ValueError("Incomplete batch comparison")
    for result in results:
        if result["status"] or "error" in result:
            raise ValueError(result)
        name = result["config"]
        scalar = next((root / result["directory"]).glob("*.sca")).read_text()
        values = {(node, metric): int(value) for node, metric, value in re.findall(
            r"^scalar DtnCollection\.(\w+)\.app\[0\]\.(?:endpoint|agent) (\w+) (\d+)$", scalar, re.M)}
        planned, admitted, peak, seen, decoded = cases[name]
        forwarded = sum(int(mask).bit_count() for mask in seen)
        total = sum(size for size, mask in zip((17, 8, 11), decoded) if mask != "0")
        expected = {
            "sensor": dict(plannedSymbols=planned, acceptedSymbols=admitted,
                           refusedSymbols=planned - admitted, udpSubmitted=admitted),
            "relay": dict(peakStoredBytes=peak, udpSubmitted=forwarded),
            "receiver": dict(delivered=forwarded, recoveredRecords=3 - decoded.count("0"), reconstructedBytes=total),
        }
        if name in FORECAST:
            expected["sensor"]["forecastSlots"] = 1 if name == "ForecastExpiry" else planned
        for i in range(3):
            expected["receiver"][f"record{i}ReceivedMask"] = int(seen[i])
            expected["receiver"][f"record{i}RecoveryMask"] = int(decoded[i])
        for node, metrics in expected.items():
            for metric, target in metrics.items():
                if values[node, metric] != target:
                    raise ValueError(f"{name} {node}.{metric} expected {target}, got {values[node, metric]}")
        print(name, forwarded, total, peak)


if __name__ == "__main__":
    verify(Path(sys.argv[1]), FORECAST if "--forecast" in sys.argv[2:] else CASES)
