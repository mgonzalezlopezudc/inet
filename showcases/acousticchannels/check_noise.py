# SPDX-License-Identifier: LGPL-3.0-or-later
"""Compare minimum SNIR at equal-range receivers against the ambient run."""
import json
import math
from pathlib import Path
import sys


# Expected total noise divided by ambient at west and east, outside the pulse.
CASES = {
    "NoiseAmbient": (1, 1),
    "NoiseZero": (1, 1),
    "NoiseLocal": (1.8, 5),
    "NoiseDepth": (5 / 3, 3),
    "NoisePair": (5.8, 5.8),
    "NoisePulse": (1.8, 5),
}


def capture(directory):
    vectors = {}
    for line in next(directory.glob("*.vec")).read_text().splitlines():
        fields = line.split()
        if not fields:
            continue
        if fields[0] == "vector":
            vectors[fields[1]] = (fields[2].split(".")[-1], fields[3], [])
        elif fields[0] in vectors:
            vectors[fields[0]][2].append((float(fields[2]), float(fields[3])))
    data = {(node, metric): rows for node, metric, rows in vectors.values()}
    for sink in ("sink", "secondSink"):
        if data[sink, "packetLengths:vector"] != [(t, 204) for t in (1.366666667, 6.366666667, 11.366666667)]:
            raise ValueError(f"{directory} wrong deliveries at {sink}")
    return [data[node, "minSnir:vector"] for node in ("receiver", "thirdRadio")]


def verify(root):
    results = json.loads((root / "results.json").read_text())
    if sorted(r["config"] for r in results) != sorted(CASES):
        raise ValueError("Incomplete noise comparison")
    runs = {}
    for result in results:
        if result["status"] or "error" in result:
            raise ValueError(result)
        runs[result["config"]] = capture(root / result["directory"])
    ambient = runs["NoiseAmbient"][0][0][1]
    if not math.isfinite(ambient) or ambient <= 0:
        raise ValueError("Expected finite positive ambient SNIR")
    for name, stations in runs.items():
        for rows, factor in zip(stations, CASES[name]):
            if len(rows) != 3:
                raise ValueError(f"{name} missing SNIR samples")
            for i, (time, value) in enumerate(rows):
                expected = factor * (3 if name == "NoisePulse" and i == 1 else 1)
                if not math.isclose(value * expected, ambient, rel_tol=1e-10):
                    raise ValueError(f"{name} at {time} expected noise factor {expected}, got SNIR {value}")
        print(name, [[round(ambient / value, 4) for _, value in rows] for rows in stations])


if __name__ == "__main__":
    verify(Path(sys.argv[1]))
