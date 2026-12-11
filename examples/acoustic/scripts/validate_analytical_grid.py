#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later

"""Compare the planned model grids with independent numerical quadrature."""

import itertools
import math

from reference_budget import REFERENCE_FACTOR, REFERENCE_PRESSURE_SQUARED


BANDS_HZ = (
    (1000, 2000), (1450, 1550), (1453, 1557), (9440, 13600),
    (10000, 12000), (11000, 13000), (12000, 14000), (10000, 14000),
    (17920, 22080), (42920, 47080), (49000, 50000),
)


def noise_psd(frequency_hz, shipping, wind):
    f = frequency_hz / 1000
    levels = (
        17 - 30 * math.log10(f),
        40 + 20 * (shipping - 0.5) + 26 * math.log10(f) - 60 * math.log10(f + 0.03),
        50 + 7.5 * math.sqrt(wind) + 20 * math.log10(f) - 40 * math.log10(f + 0.4),
        -15 + 20 * math.log10(f),
    )
    return REFERENCE_FACTOR * REFERENCE_PRESSURE_SQUARED * math.fsum(10 ** (level / 10) for level in levels)


def thorp_gain(frequency_hz, distance_m):
    squared_khz = (frequency_hz / 1000) ** 2
    absorption_db_per_km = (0.11 * squared_khz / (1 + squared_khz)
                            + 44 * squared_khz / (4100 + squared_khz)
                            + 0.000275 * squared_khz + 0.003)
    if distance_m <= 1:
        return 1.0
    return distance_m ** -1.5 * 10 ** (-absorption_db_per_km * (distance_m - 1) / 10000)


def error_db(estimated, reference):
    return abs(10 * math.log10(estimated / reference))


def converged_integral(function, lower, upper):
    """Composite Simpson rule with step halving and a 0.001 dB convergence check."""
    previous = None
    panels = 16
    while True:
        step = (upper - lower) / panels
        interior = math.fsum((4 if i % 2 else 2) * function(lower + i * step)
                             for i in range(1, panels))
        value = step * (function(lower) + interior + function(upper)) / 3
        if previous is not None and error_db(value, previous) < 0.001:
            return value
        previous = value
        panels *= 2


def grid_noise(lower, upper, shipping, wind):
    first_bin = 1000 + ((lower - 1000) // 10) * 10
    return math.fsum(
        (min(upper, start + 10) - max(lower, start)) * noise_psd(start + 5, shipping, wind)
        for start in range(first_bin, upper, 10)
    )


def ten_interval_gain(function, lower, upper):
    step = (upper - lower) / 10
    return step * (0.5 * (function(lower) + function(upper))
                   + math.fsum(function(lower + i * step) for i in range(1, 10)))


def main():
    noise_results = []
    split_errors = []
    for shipping, wind in itertools.product((0, 0.5, 1), (0, 5, 10, 15)):
        for lower, upper in BANDS_HZ:
            reference = converged_integral(lambda f: noise_psd(f, shipping, wind), lower, upper)
            error = error_db(grid_noise(lower, upper, shipping, wind), reference)
            noise_results.append((error, lower, upper, shipping, wind))
        combined = grid_noise(10000, 14000, shipping, wind)
        split = grid_noise(10000, 12000, shipping, wind) + grid_noise(12000, 14000, shipping, wind)
        split_errors.append(abs(split / combined - 1))

    loss_results = []
    for distance in (1, 150, 1000, 5000, 10000):
        for lower, upper in BANDS_HZ:
            def gain(frequency):
                return thorp_gain(frequency, distance)

            reference = converged_integral(gain, lower, upper)
            error = error_db(ten_interval_gain(gain, lower, upper), reference)
            loss_results.append((error, lower, upper, distance))

    print("Noise cases and worst (dB, low Hz, high Hz, shipping, wind):",
          len(noise_results), max(noise_results))
    print("Maximum adjacent split relative error:", max(split_errors))
    print("Loss cases and worst (dB, low Hz, high Hz, distance m):",
          len(loss_results), max(loss_results))
    print("Loss cases beyond 0.1 dB:", [row for row in loss_results if row[0] > 0.1])
    assert max(noise_results)[0] <= 0.1
    assert max(split_errors) <= 1e-9


if __name__ == "__main__":
    main()
