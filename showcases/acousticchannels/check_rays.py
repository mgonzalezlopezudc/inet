# SPDX-License-Identifier: LGPL-3.0-or-later
"""Check native radio timing by integrating slowness along a sampled arc."""
import json
import math
from pathlib import Path
import sys


# Horizontal range, transmitter depth, receiver depth (m), speed gradient (1/s).
CASES = {
    "StraightGradient": (1000, 200, 200, -0.1),
    "UpwardRay": (1000, 200, 200, -0.1),
    "DownwardRay": (1000, 200, 200, 0.1),
    "UniformRay": (1000, 200, 200, 0),
    "SlantRay": (1000, 200, 400, -0.1),
    "ReverseRay": (1000, 400, 200, -0.1),
    "VerticalRay": (0, 200, 400, -0.1),
}


def reference(name):
    span, start, end, gradient = CASES[name]
    c1, c2 = (1500 + gradient * d for d in (start, end))
    if name == "StraightGradient" or not gradient:
        return span / c1
    if not span:
        return math.log(c2 / c1) / gradient
    # The center lies on the zero-speed line, equidistant from both endpoints.
    h1, h2 = c1 / abs(gradient), c2 / abs(gradient)
    center = (span**2 + h2**2 - h1**2) / (2 * span)
    radius = math.hypot(center, h1)
    first, last = math.atan2(-center, h1), math.atan2(span - center, h2)
    steps = 16384
    angle = (last - first) / steps
    speeds = (abs(gradient) * radius * math.cos(first + (i + 0.5) * angle) for i in range(steps))
    return math.fsum(radius * angle / speed for speed in speeds)


def verify(directory, name):
    lines = next(directory.glob("*.vec")).read_text().splitlines()
    ids = {fields[2] + "." + fields[3]: fields[1] for line in lines
           if line.startswith("vector ") for fields in [line.split()]}

    def times(key, value):
        vector = ids["AcousticChannelComparison." + key + ":vector"]
        return [round(float(fields[2]) * 1e9) for line in lines if line.startswith(vector + "\t")
                for fields in [line.split()] if int(fields[3]) == value]

    sent = times("transmitter.transmissionState", 2)
    received = times("receiver.receptionState", 3)
    delivered = times("sink.packetLengths", 204)
    delay = round(reference(name) * 1e9)
    if sent != [10**9, 6 * 10**9, 11 * 10**9] or received != [t + delay for t in sent]:
        raise ValueError(f"{name} expected {delay} ns, observed {sent} -> {received}")
    if delivered != [t + 300_000_000 for t in received]:
        raise ValueError(f"{name} changed payload count or reception duration")
    print(name, delay, "ns")


if __name__ == "__main__":
    root = Path(sys.argv[1])
    results = json.loads((root / "results.json").read_text())
    if sorted(r["config"] for r in results) != sorted(CASES):
        raise ValueError("Incomplete acoustic comparison")
    for result in results:
        if result["status"] or "error" in result:
            raise ValueError(result)
        verify(root / result["directory"], result["config"])
