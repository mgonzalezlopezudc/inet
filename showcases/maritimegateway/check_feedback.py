# SPDX-License-Identifier: LGPL-3.0-or-later
"""Check the charted buoy's submission order, shore delivery and reverse traffic."""

import json
from pathlib import Path
import re
import sys


FIELDS = ("submitted", "retries", "acknowledged", "unmatchedFeedback", "timedOut",
          "lifetimeLimited", "expiredInQueue", "localDrop", "queued", "unique", "duplicates")
DELIVERED = (8, 0, 8, 0, 0, 0, 0, 0, 0, 8, 0)
EXPECTED = {
    "Fifo": DELIVERED, "Fresh": DELIVERED, "Classes": DELIVERED, "Late": DELIVERED,
    "Missing": (8, 8, 0, 0, 8, 0, 0, 0, 0, 8, 8),
    "Closed": (1, 0, 0, 0, 0, 1, 0, 0, 7, 1, 0),
    "Lifetime": (5, 4, 0, 0, 4, 2, 2, 1, 0, 5, 4),
    "Stale": (8, 0, 0, 8, 8, 0, 0, 0, 0, 8, 0),
    "Duplicate": (8, 8, 8, 8, 0, 0, 0, 0, 0, 8, 8),
    "Expiry": (0, 0, 0, 0, 0, 0, 8, 0, 0, 0, 0),
}
ORDER = {
    "Fifo": "42/0 43/0 42/1 43/1 42/2 43/2 42/3 43/3",
    "Fresh": "43/3 42/3 42/0 43/0 42/1 43/1 42/2 43/2",
    "Classes": "43/3 43/0 43/1 42/0 43/2 42/3 42/1 42/2",
}


def check(directory, name):
    log = (directory / "simulation.log").read_text()
    scalars = next(directory.glob("*.sca")).read_text()
    values = dict(re.findall(r"^scalar ChartedGateway\.(?:shore|buoy)\.app\[0\] (\w+) (\d+)$", scalars, re.M))
    actual = tuple(int(values[key]) for key in FIELDS)
    if actual != EXPECTED[name]:
        raise ValueError(f"{name} counters {dict(zip(FIELDS, actual))}")
    selections = re.findall(r"^\[([\d.]+)\|ChartedGateway.buoy.app\[0\]\] Selected observation (\d+/\d+)", log, re.M)
    if name in ORDER:
        if [identity for _, identity in selections] != ORDER[name].split():
            raise ValueError((name, selections))
        if [float(t) for t, _ in selections] != list(range(20, 28)):
            raise ValueError((name, selections))
    arrivals = re.findall(r"^\[([\d.]+)\|ChartedGateway.buoy.udp\] Packet observationAck received", log, re.M)
    if len(arrivals) != int(values["acknowledged"]) + int(values["unmatchedFeedback"]):
        raise ValueError(f"{name} confirmations disagree with UDP arrivals")
    if name == "Stale":
        timeout = float(re.search(r"par ChartedGateway\.buoy\.app\[0\] acknowledgmentTimeout ([^s]+)s", scalars)[1])
        second = float(selections[1][0])
        if not second < float(arrivals[0]) < second + timeout:
            raise ValueError("The stale reply did not overlap another outstanding record")
    print(name, *actual)


def main(root):
    rows = json.loads((root / "results.json").read_text())
    if len(rows) != len(EXPECTED) or {r["config"] for r in rows} != {"Feedback" + case for case in EXPECTED}:
        raise ValueError("Expected the complete feedback matrix")
    print("case", *FIELDS)
    for row in rows:
        if row["status"] or "error" in row:
            raise ValueError(row)
        check(root / row["directory"], row["config"].removeprefix("Feedback"))


if __name__ == "__main__":
    main(Path(sys.argv[1]))
