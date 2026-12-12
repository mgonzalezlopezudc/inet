# SPDX-License-Identifier: LGPL-3.0-or-later

"""Numerical controls for a receiver that samples band-limited acoustic power."""

import random


def observe(arrivals, samples, *, own_transmission=None):
    """Return received in-band power in µW, or no observation during own TX."""
    return [
        None if own_transmission and own_transmission[0] <= tick < own_transmission[1]
        else sum(power for start, end, power, in_band in arrivals if start <= tick < end and in_band)
        for tick in samples
    ]


def rising_edges(trace, threshold):
    edges = 0
    previous = None
    for power in trace:
        if previous is not None and power is not None and previous < threshold <= power:
            edges += 1
        previous = power
    return edges


def infer_onsets(trace, duration):
    """Invert an ideal rectangular envelope with a known duration in samples."""
    starts = [0] * len(trace)
    window = 0
    for i, power in enumerate(trace):
        if i >= duration:
            window -= starts[i - duration]
        if power is None or power < window:
            return None
        starts[i] = power - window
        window += starts[i]
    return {i: power for i, power in enumerate(starts) if power}


def reservation_outcome(trace, listen_start, listen_end, quiet_ceiling):
    """Make a bounded round decision using only samples in the qualified window."""
    if not 0 <= listen_start < listen_end <= len(trace):
        raise ValueError("The complete observation window must lie within the round")
    window = trace[listen_start:listen_end]
    if any(power is not None and power > quiet_ceiling for power in window):
        return "busy"
    return "incomplete" if any(power is None for power in window) else "quiet"


def verify_conservative_round():
    # This profile admits only peer propagation delays of 10–100 ms.
    # Its 5 ms tone is fully observable in [5,105) at 1 ms cadence.
    samples = range(105)
    self_tone = (0, 5)
    cases = (
        ([], self_tone, "quiet"),
        ([(10, 15, 2, True)], self_tone, "busy"),
        ([(100, 105, 2, True)], self_tone, "busy"),
        ([(80, 85, 1, True)] * 2, self_tone, "busy"),
        ([(80, 85, 2, True)], self_tone, "busy"),
        ([(80, 85, 99, False)], self_tone, "quiet"),
        ([(10, 15, 2, True)], (0, 15), "incomplete"),
    )
    rng = random.Random(0)
    for arrivals, muted, expected in cases:
        trace = observe(arrivals, samples, own_transmission=muted)
        actual = reservation_outcome(trace, 5, 105, quiet_ceiling=0)
        assert actual == expected
        # A nonquiet round waits one to four additional rounds.
        delay = 0 if actual == "quiet" else rng.randrange(1, 5)
        assert delay == 0 if expected == "quiet" else 1 <= delay <= 4
    print("Conservative quiet, indistinguishable busy, and incomplete-round controls passed")


def main():
    samples = range(99, 126)  # 1 ms cadence across three deliberately separated arrivals.
    first = (100, 105, 1, True)
    second = (110, 115, 1, True)
    third = (120, 125, 1, True)
    assert rising_edges(observe([first, second], samples), 1) == 2
    assert rising_edges(observe([first, second, third], samples), 1) == 3

    coincident = observe([first, first], samples)
    assert coincident == observe([(100, 105, 2, True)], samples)
    assert rising_edges(coincident, 1) == 1
    assert rising_edges(observe([first, (104, 109, 1, True)], samples), 1) == 1
    assert observe([first, (110, 115, 40, False)], samples) == observe([first], samples)

    muted = observe([first, second, third], samples, own_transmission=(99, 102))
    assert muted[:3] == [None] * 3 and muted[3] == 1
    assert rising_edges(muted, 1) == 2
    print("Resolved, coincident, overlapping, off-band and half-duplex controls passed")

    # Concurrent launches at 117, 120 and 126 m arrive at 78, 80 and 84 ms
    # at 1500 m/s, all within the 105 ms synchronized round.
    interval = range(105)
    simultaneous_launches = [(78, 83, 4, True), (80, 85, 1, True), (84, 89, 2, True)]
    overlapping = observe(simultaneous_launches, interval)
    assert rising_edges(overlapping, 1) == 1
    assert infer_onsets(overlapping, 5) == {78: 4, 80: 1, 84: 2}
    quantized = [(power // 2) * 2 for power in overlapping]
    assert infer_onsets(quantized, 5) == {78: 4, 84: 2}
    pair = observe([(80, 85, 1, True)] * 2, interval)
    stronger = observe([(80, 85, 2, True)], interval)
    assert infer_onsets(pair, 5) == infer_onsets(stronger, 5) == {80: 2}
    assert infer_onsets(observe(simultaneous_launches, interval, own_transmission=(79, 81)), 5) is None
    print("Synchronized overlap inversion, quantization loss and unresolved controls passed")
    verify_conservative_round()


if __name__ == "__main__":
    main()
