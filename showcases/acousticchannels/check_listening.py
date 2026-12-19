# SPDX-License-Identifier: LGPL-3.0-or-later
"""Check radio mode changes, packet delivery and state-based receiver energy."""
import json
import math
from pathlib import Path
import sys


# Command offsets relative to transmission, switch time (ms), controlled
# departures and delivered departures. All three packets are always sent.
ALL = (1, 6, 11)
CASES = {
    "ListenAlways": (0, 0, 0, (), ALL),
    "ListenNever": (0, 0, 0, (), ()),
    "ListenEarly": (0, 450, 50, ALL, ALL),
    "ListenInFlight": (49, 450, 50, ALL, ALL),
    "ListenLate": (51, 450, 50, ALL, ()),
    "ListenCut": (0, 399, 50, ALL, ()),
    "ListenAlternate": (0, 450, 50, (1, 11), (1, 11)),
    "ListenInstant": (51, 450, 0, ALL, ALL),
    "ListenVertical": (49, 450, 50, ALL, ALL),
    "ListenBottom": (49, 450, 50, ALL, ()),
    "ListenShifted": (49, 450, 50, ALL, ALL),
}
SECOND = 10**9
MS = 10**6
EXTRA = round(200 / 1500 * SECOND)
END = 13 * SECOND


def read(directory):
    vectors = {}
    for line in next(directory.glob("*.vec")).read_text().splitlines():
        fields = line.split()
        if not fields:
            continue
        if fields[0] == "vector":
            vectors[fields[1]] = (fields[2].split(".")[-1], fields[3], [])
        elif fields[0] in vectors:
            vectors[fields[0]][2].append((round(float(fields[2]) * SECOND), float(fields[3])))
    return {(node, metric): rows for node, metric, rows in vectors.values()}


def verify(directory, name):
    data = read(directory)
    wake, close, transition, windows, delivered = CASES[name]
    shift = EXTRA if name == "ListenShifted" else 0
    transit = 100 * MS + (EXTRA if name in ("ListenBottom", "ListenShifted") else 0)
    expected = [(s * SECOND + transit + 300 * MS, 204) for s in delivered]
    if data["source", "packetLengths:vector"] != [(s * SECOND, 204) for s in ALL]:
        raise ValueError(f"{name} unexpected input packets")
    if data["sink", "packetLengths:vector"] != expected:
        raise ValueError(f"{name} unexpected deliveries")
    # Integrate the expected time in each state independently of the vectors.
    always = name == "ListenAlways"
    modes = {0: 2 if always else 1}
    switching = len(windows) * transition * MS
    listening = END if always else len(windows) * (close - wake - transition) * MS
    receiving = 900 * MS if always else 0
    busy = 0
    for s in windows:
        start = s * SECOND + shift + wake * MS
        ready = start + transition * MS
        sleep = s * SECOND + shift + close * MS
        modes.update({start: 5, ready: 2, sleep: 1})
        arrival = s * SECOND + transit
        overlap = max(0, min(sleep, arrival + 300 * MS) - max(ready, arrival))
        if ready <= arrival:
            receiving += overlap
        else:
            busy += overlap
    if dict(data["receiver", "radioMode:vector"]) != modes:
        raise ValueError(f"{name} incorrect radio mode transitions")
    idle = listening - receiving - busy
    asleep = END - listening - switching
    expected_mj = (asleep + 80 * switching + 40 * idle + 60 * busy + 100 * receiving) / SECOND
    for node in ("energyConsumer", "supply"):
        samples = data[node, "powerConsumption:vector"] + [(END, 0)]
        actual_mj = sum((end - start) * watts for (start, watts), (end, _) in zip(samples, samples[1:])) / MS
        if not math.isclose(actual_mj, expected_mj, abs_tol=1e-8, rel_tol=0):
            raise ValueError(f"{name} {node} expected {expected_mj} mJ, got {actual_mj}")
    print(name, len(delivered), f"{actual_mj:.3f} mJ")


if __name__ == "__main__":
    root = Path(sys.argv[1])
    results = json.loads((root / "results.json").read_text())
    if sorted(r["config"] for r in results) != sorted(CASES):
        raise ValueError("Incomplete listening campaign")
    for result in results:
        if result["status"] or "error" in result:
            raise ValueError(result)
        verify(root / result["directory"], result["config"])
