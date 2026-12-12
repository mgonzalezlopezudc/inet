# SPDX-License-Identifier: LGPL-3.0-or-later

"""Numerical controls for a receiver that samples band-limited acoustic power."""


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


if __name__ == "__main__":
    main()
