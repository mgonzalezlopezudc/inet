# SPDX-License-Identifier: LGPL-3.0-or-later
"""Verify overlapping ray power and echo-tail interference against a time-domain oracle."""
import json
import math
from pathlib import Path
import sys

from check_reflection import capture, DIRECT, SURFACE, BOTTOM


CASES = {
    "EchoDirect": (0, 0),
    "EchoSurface": (1, 0),
    "EchoBottom": (0, 1),
    "EchoBoth": (1, 1),
    "EchoHalf": (0.25, 0.5),
    "EchoReverse": (0.25, 0.5),
    "EchoShift": (0.25, 0.5),
    "EchoNoOverlap": (0, 0),
    "EchoTailOverlap": (1, 1),
    "EchoTailMinimum": (1, 1),
}
DURATION = 300000000


def rays(surface, bottom):
    f2 = 11.52**2
    absorption = 0.11 * f2 / (1 + f2) + 44 * f2 / (4100 + f2) + 0.000275 * f2 + 0.003
    return [(round(length / 1500 * 1e9),
             fraction * (DIRECT / length)**1.5 * 10**(-absorption * (length - DIRECT) / 10000))
            for length, fraction in ((DIRECT, 1), (SURFACE, surface), (BOTTOM, bottom)) if fraction]


def snir_extrema(paths, offers, desired, reference):
    pulses = [(departure + delay, departure + delay + DURATION, fraction * reference, departure == desired)
              for departure in offers for delay, fraction in paths]
    start = desired + min(delay for delay, _ in paths)
    end = desired + max(delay for delay, _ in paths) + DURATION
    cuts = sorted({start, end, *(t for left, right, _, _ in pulses for t in (left, right) if start < t < end)})
    samples = []
    for left, right in zip(cuts, cuts[1:]):
        signal = sum(power for a, b, power, own in pulses if own and a <= left < b)
        noise = 1 + sum(power for a, b, power, own in pulses if not own and a <= left < b)
        samples.append((signal / noise, right - left))
    return min(v for v, _ in samples), max(v for v, _ in samples), sum(v * dt for v, dt in samples) / (end - start)


def verify(root):
    results = json.loads((root / "results.json").read_text())
    if sorted(r["config"] for r in results) != sorted(CASES):
        raise ValueError("Incomplete multipath campaign")
    runs = {}
    for r in results:
        if r["status"] or "error" in r:
            raise ValueError(r)
        runs[r["config"]] = capture(root / r["directory"])
    reference = runs["EchoDirect"]["receiver", "minSnir:vector"][0][1]
    for name, data in runs.items():
        paths = rays(*CASES[name])
        offers = [1000000000, 1350000000] if name.startswith(("EchoTail", "EchoNoOverlap")) else [1000000000, 6000000000, 11000000000]
        accepted = offers[:1] if name.startswith("EchoTail") else offers
        start_delay, end_delay = paths[0][0], max(delay for delay, _ in paths)
        ends = [t + end_delay + DURATION for t in accepted]
        if data["source", "packetLengths:vector"] != [(t, 204) for t in offers]:
            raise ValueError(f"{name} unexpected departures")
        if [t for t, state in data["receiver", "receptionState:vector"] if state == 3] != [t + start_delay for t in accepted]:
            raise ValueError(f"{name} unexpected acquisition times")
        if data["sink", "packetLengths:vector"] != [(t, 204) for t in ends]:
            raise ValueError(f"{name} unexpected indications")
        if data["measurement", "decoded:vector"] != [(t, int(name != "EchoTailMinimum")) for t in ends]:
            raise ValueError(f"{name} unexpected decode decision")
        predicted = [snir_extrema(paths, offers, t, reference) for t in accepted]
        for i, key in enumerate([("receiver", "minSnir:vector"), ("measurement", "peakSnir:vector"), ("measurement", "meanSnir:vector")]):
            actual = data[key]
            if [t for t, _ in actual] != ends or any(not math.isclose(v, p[i], rel_tol=1e-8) for (_, v), p in zip(actual, predicted)):
                raise ValueError(f"{name} unexpected {key}: {actual}, predicted {predicted}")
        print(name, f"spread={(end_delay-start_delay)/1e6:.6f} ms",
              f"peak/direct={predicted[0][1]/reference:.6f}", f"min SNIR={predicted[0][0]:.6g}")
    return runs


if __name__ == "__main__":
    verify(Path(sys.argv[1]))
