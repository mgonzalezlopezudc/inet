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


if __name__ == "__main__":
    main()
