# SPDX-License-Identifier: LGPL-3.0-or-later
"""Check restart accounting, payload preservation and contact timing."""
from collections import Counter
import csv
from decimal import Decimal
import json
from pathlib import Path
import re
import sys


# Expected arrival seconds, excluding the fixed Ethernet and UDP delay.
EARLY = list(range(80, 85))
NORMAL = list(range(110, 116))
RESUMED = list(range(120, 126))
# Start count after interruption, recovered live, recovered retired, offline expiry.
RECOVERY = (1, 6, 0, 0)
CASES = {
    "Control": (NORMAL, None),
    "Volatile": ([], None),
    "Restart": (RESUMED, RECOVERY),
    "Crash": (RESUMED, RECOVERY),
    "OfflineExpiry": ([120], (1, 1, 5, 5)),
    "Missed": (list(range(135, 141)), RECOVERY),
    "SameContact": ([110, 111, 115, 116, 117, 118], RECOVERY),
    "Retired": (EARLY + [120], (1, 1, 10, 0)),
    "FinishDown": ([], (0, 0, 0, 6)),
    "BeforeDeadline": ([Decimal("136.419")], (1, 1, 5, 5)),
    "Deadline": ([], (1, 0, 6, 6)),
    "TwoRestarts": ([120, 123, 124, 125, 126, 127], (2, 12, 0, 0)),
    "ShoreVolatile": (EARLY + NORMAL, None),
    "ShoreHistory": (EARLY + [115], (1, 0, 5, 0)),
    "PendingDelivery": ([125] * 6, RECOVERY),
}


def check(directory, name):
    seconds, recovery = CASES[name]
    values = {}
    for line in next(directory.glob("*.sca")).read_text().splitlines():
        match = re.fullmatch(r"scalar RestartObservatory\.(\S+) (\w+) (\d+)", line)
        if match:
            values[match[1], match[2]] = int(match[3])

    def expect(module, **metrics):
        for metric, expected in metrics.items():
            actual = values.get((module, metric))
            if actual != expected:
                raise ValueError(f"{name} {module}.{metric} expected {expected}, found {actual}")

    ground = "groundRelay.agent"
    shore = "shore.agent"
    replay = name in ("ShoreVolatile", "ShoreHistory")
    expect(ground, udpSubmitted=11 if replay else len(seconds), storedRecords=0,
           stoppedDiscards=6 if name == "Volatile" else 0)
    expect(shore, delivered=len(seconds), duplicates=5 if name == "ShoreHistory" else 0)
    expect("shore.app[1]", unique=min(6, len(seconds)), duplicates=5 if name == "ShoreVolatile" else 0)
    if name == "Retired":
        expect(ground, retiredDeliveredBundles=5, deliveryReportsReceived=5)
    if recovery:
        restarts, live, retired, expired = recovery
        expect(shore if name in ("ShoreHistory", "PendingDelivery") else ground,
               storeRestarts=restarts, recoveredRecords=live, recoveredRetiredIdentities=retired, expiredOffline=expired)
    with (directory / f"Store{name}-0.csv").open() as stream:
        rows = list(csv.DictReader(stream))
    offered = [r["recordHex"] for r in rows if r["kind"] == "sent"]
    admitted = [r["recordHex"] for r in rows if r["kind"] == "bundle3"]
    received = [r for r in rows if r["kind"] == "received"]
    if len(set(offered)) != 6 or Counter(admitted) != Counter(offered):
        raise ValueError(f"{name} input records changed")
    expected = admitted if seconds else []
    if len(seconds) == 1:
        expected = admitted[-1:]
    if name == "ShoreVolatile":
        expected = admitted[:5] + admitted
    if Counter(r["recordHex"] for r in received) != Counter(expected):
        raise ValueError(f"{name} incorrect payloads or multiplicity")
    delay = Decimal("0.0010132" if name == "Retired" else "0.00101216")
    if name == "PendingDelivery":
        delay = Decimal(0)
    times = [Decimal(r["timeSeconds"]) for r in received]
    if times != [s + delay for s in seconds]:
        raise ValueError(f"{name} unexpected arrival times {times}")
    print(name, len(received), times[0] if times else "none")
    return offered


def verify(root):
    results = json.loads((root / "results.json").read_text())
    if len(results) != len(CASES) or {r["config"] for r in results} != {"Store" + name for name in CASES}:
        raise ValueError("Incomplete restart matrix")
    workload = None
    for result in results:
        if result["status"] or "error" in result:
            raise ValueError(result)
        sent = check(root / result["directory"], result["config"].removeprefix("Store"))
        if workload is not None and workload != sent:
            raise ValueError("Unmatched input workload")
        workload = sent


if __name__ == "__main__":
    verify(Path(sys.argv[1]))
