# SPDX-License-Identifier: LGPL-3.0-or-later

"""Bounded contender identification from synthetic complex baseband samples."""

import cmath
import math
import random


SAMPLE_RATE = 8_000
TONE_SAMPLES = 40
LISTEN_START = 40
LISTEN_END = 840
EARLIEST = 80
LATEST = 800
OFFSETS = (-1200, -400, 400, 1200)
NOISE_LIMIT = 0.02
MIN_AMPLITUDE = 0.5
MAX_AMPLITUDE = 1.0
THRESHOLD = 0.25

PILOTS = {
    offset: [cmath.exp(2j * math.pi * offset * i / SAMPLE_RATE)
             for i in range(LISTEN_END)]
    for offset in OFFSETS
}


def observe(arrivals, seed=None, masked=()):
    """Superpose one path per burst, with constant complex gain per path."""
    rng = random.Random(seed)
    samples = [
        rng.uniform(0, NOISE_LIMIT) * cmath.exp(2j * math.pi * rng.random())
        if seed is not None else 0j
        for _ in range(LISTEN_END)
    ]
    for offset, start, gain in arrivals:
        for i in range(start, start + TONE_SAMPLES):
            samples[i] += gain * PILOTS[offset][i]
    for i in masked:
        samples[i] = None
    return samples


def detect(samples):
    """Report detected pilot offsets, or None for a masked observation."""
    if any(sample is None for sample in samples[LISTEN_START:LISTEN_END]):
        return None
    scores = {}
    for offset, pilot in PILOTS.items():
        correlation = [samples[i] * pilot[i].conjugate() for i in range(LISTEN_END)]
        scores[offset] = max(abs(sum(correlation[start:start + TONE_SAMPLES])) / TONE_SAMPLES
                             for start in range(EARLIEST, LATEST + 1))
    return {offset for offset, score in scores.items() if score > THRESHOLD}, scores


def prove_bounds():
    # A partial overlap is a contiguous geometric sum at the difference
    # frequency. The bound also covers the complete (orthogonal) window.
    largest_interference = max(
        sum(MAX_AMPLITUDE / (TONE_SAMPLES *
                            abs(math.sin(math.pi * (offset - other) / SAMPLE_RATE)))
            for other in OFFSETS if offset != other)
        for offset in OFFSETS
    ) + NOISE_LIMIT
    weakest_pilot = MIN_AMPLITUDE - largest_interference
    assert largest_interference < THRESHOLD < weakest_pilot
    print(f"Absent upper bound {largest_interference:.6f}; "
          f"present lower bound {weakest_pilot:.6f}; threshold {THRESHOLD}")


def verify_shared_tone_ambiguity():
    offset = OFFSETS[0]
    shared = observe([(offset, 640, 0.5), (offset, 640, 0.5)])
    single = observe([(offset, 640, 1.0)])
    adjacent = observe([(offset, 640, 1.0), (offset, 680, 1.0)])
    assert shared == single
    assert observe([(offset, 640, 0.5), (offset, 640, -0.5)]) == observe([])
    assert detect(shared)[0] == detect(single)[0] == detect(adjacent)[0] == {offset}
    print("Shared-pilot controls reproduce exact coincidence and cancellation; adjacent reuse counts once")


def verify_distinct_pilots():
    a, b, c, d = OFFSETS
    cases = (
        ("silence", []),
        ("earliest and latest", [(a, EARLIEST, 0.5), (d, LATEST, 0.5j)]),
        ("same tick", [(a, 640, 0.5), (b, 640, -0.5j)]),
        ("adjacent", [(a, 640, 0.5), (b, 680, 0.5)]),
        ("partial overlap", [(a, 640, -0.5j), (b, 645, 1j), (c, 652, 0.5)]),
        ("all coincident", [(a, 640, -0.5), (b, 640, 1.0j),
                            (c, 640, -1.0j), (d, 640, 0.5)]),
        ("in-domain near–far", [(a, 640, 1.0), (b, 644, 0.5j), (c, 665, -1.0)]),
    )
    lowest_present = math.inf
    highest_absent = 0
    for name, arrivals in cases:
        expected = {offset for offset, _, _ in arrivals}
        for seed in range(8):
            observed, scores = detect(observe(arrivals, seed))
            assert observed == expected, (name, seed, observed, expected)
            for offset, score in scores.items():
                if offset in expected:
                    lowest_present = min(lowest_present, score)
                else:
                    highest_absent = max(highest_absent, score)
    print(f"{len(cases) * 8} seeded controls passed; maximum absent {highest_absent:.6f}; "
          f"minimum present {lowest_present:.6f}")


def verify_out_of_domain():
    a, b, _, _ = OFFSETS
    present, scores = detect(observe([(a, 640, 5.0)]))
    assert a in present and b in present
    print(f"A single pilot at amplitude 5 also reports its absent neighbor ({scores[b]:.6f})")

    present, _ = detect(observe([(a, 640, 0.20)]))
    assert not present
    assert detect(observe([(a, EARLIEST, 0.5)], masked=range(EARLIEST, EARLIEST + 40))) is None
    print("Below-floor and half-duplex controls cannot establish a contender count")


if __name__ == "__main__":
    prove_bounds()
    verify_shared_tone_ambiguity()
    verify_distinct_pilots()
    verify_out_of_domain()
