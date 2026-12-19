#!/usr/bin/env python3
"""Evaluate sampled acoustic and optical links using explicit scenario inputs."""
# SPDX-License-Identifier: LGPL-3.0-or-later

import argparse
import json
import math
from pathlib import Path

from prepare import optical, rays


def evaluate(data, bitrate, frequency, transmit_w, threshold, max_age):
    """Return one decision per sample, followed by a terminal availability boundary."""
    if not all(math.isfinite(x) and x > 0 for x in
               (bitrate, frequency, transmit_w, threshold, max_age)):
        raise ValueError("link inputs must be finite and positive")
    samples = data["samples"]
    if len(samples) < 2:
        raise ValueError("at least two samples are required")
    ocean = data["ocean"]
    def valid_position(point):
        return len(point) == 3 and all(math.isfinite(x) for x in point)
    decisions = []
    for i, sample in enumerate(samples[:-1]):
        nxt = samples[i + 1]
        profile = sample.get("ocean", ocean)
        dt = nxt["timeS"] - sample["timeS"]
        if not math.isfinite(dt) or dt <= 0 or dt > max_age:
            raise ValueError("sample times must increase within the maximum age")
        a, b = sample["a"]["position"], sample["b"]["position"]
        if not all(valid_position(p) for p in (a, b, nxt["a"]["position"], nxt["b"]["position"])):
            raise ValueError("positions must have three finite coordinates")
        if not math.isfinite(sample["timeS"]) or not math.isfinite(nxt["timeS"]):
            raise ValueError("sample times must be finite")
        delta = [y - x for x, y in zip(a, b)]
        distance = math.sqrt(sum(x * x for x in delta))
        if distance == 0:
            raise ValueError("endpoints must be separated")
        next_distance = math.dist(nxt["a"]["position"], nxt["b"]["position"])
        radial_speed = (next_distance - distance) / dt
        depth = max(-a[2], -b[2])
        speed = next(layer["soundSpeedMps"] for layer in profile["layers"]
                     if depth <= layer["bottomDepthM"])
        if not math.isfinite(speed) or speed <= 0 or abs(radial_speed) >= speed:
            raise ValueError("radial speed must be smaller than sound speed")
        # A first-order narrowband approximation with receiver-relative motion.
        doppler_hz = -frequency * radial_speed / speed
        delay, gain, spread = rays(a, b, profile["layers"], ocean["bottomDepthM"],
                                   profile["reflectionPower"], profile["absorptionPerM"])
        noise = sum(sample["noiseSourcesW"])
        if not math.isfinite(noise) or noise <= 0 or any(not math.isfinite(p) or p < 0 for p in sample["noiseSourcesW"]):
            raise ValueError("positive receiver-referred noise is required")
        ratio = transmit_w * gain / noise
        # This is a feasibility indicator, not an equalizer or packet error model.
        dispersion_symbols = spread * bitrate
        acoustic = ratio >= threshold and dispersion_symbols <= 1
        current_optical = optical(sample, data["optical"])
        next_optical = optical(nxt, data["optical"])
        # One-sample lookahead represents a forecast available at decision time.
        # No delivery is inferred from this geometric decision.
        predicted_optical = current_optical and next_optical
        decisions.append(dict(timeS=sample["timeS"], untilS=nxt["timeS"],
                              radialSpeedMps=radial_speed, dopplerHz=doppler_hz,
                              propagationDelayS=delay, gain=gain, noiseW=noise,
                              signalToNoise=ratio, delaySpreadS=spread,
                              dispersionSymbols=dispersion_symbols,
                              acousticFeasible=acoustic, opticalAvailable=current_optical,
                              opticalForecastAvailable=predicted_optical,
                              preferredBearer="optical" if predicted_optical else
                                              "acoustic" if acoustic else "none"))
    return decisions


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("input", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--bitrate", type=float, required=True, help="bit/s")
    parser.add_argument("--frequency", type=float, required=True, help="Hz")
    parser.add_argument("--transmit-w", type=float, required=True)
    parser.add_argument("--snr-threshold", type=float, required=True, help="linear power ratio")
    parser.add_argument("--max-age", type=float, required=True, help="maximum sample interval in seconds")
    args = parser.parse_args()
    data = json.loads(args.input.read_text())
    decisions = evaluate(data, args.bitrate, args.frequency, args.transmit_w,
                         args.snr_threshold, args.max_age)
    with args.output.open("x") as stream:
        json.dump({"model": "sampled analytical feasibility", "decisions": decisions}, stream, indent=2,
                  allow_nan=False)


if __name__ == "__main__":
    main()
