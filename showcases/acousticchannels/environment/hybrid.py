#!/usr/bin/env python3
"""Explore optical negotiation and a coaxial magnetic induction link."""
# SPDX-License-Identifier: LGPL-3.0-or-later
import argparse
import json
import math
from pathlib import Path


def induction(tx_radius_m, rx_radius_m, distance_m, tx_turns, rx_turns,
              frequency_hz, current_rms_a, load_ohm):
    """Approximate received load power with a small coaxial receiver loop."""
    numbers = (tx_radius_m, rx_radius_m, distance_m, tx_turns, rx_turns,
               frequency_hz, current_rms_a, load_ohm)
    if not all(math.isfinite(x) and x > 0 for x in numbers):
        raise ValueError("all induction inputs must be finite and positive")
    if rx_radius_m > 0.1 * math.hypot(tx_radius_m, distance_m):
        raise ValueError("receiver loop must be small relative to field variation")
    mu0 = 4 * math.pi * 1e-7
    mutual_h = (mu0 * tx_turns * rx_turns * math.pi * rx_radius_m**2 * tx_radius_m**2 /
                (2 * (tx_radius_m**2 + distance_m**2)**1.5))
    voltage_rms = 2 * math.pi * frequency_hz * mutual_h * current_rms_a
    return {"mutualInductanceH": mutual_h, "openCircuitVoltageRmsV": voltage_rms,
            "idealLoadPowerW": voltage_rms**2 / load_ohm}


def negotiate(offers, duration_s):
    """Negotiate at aligned samples, then transmit only after the setup delay."""
    if not math.isfinite(duration_s) or duration_s < 0:
        raise ValueError("setup delay must be finite and nonnegative")
    if not offers:
        raise ValueError("samples are required")
    state, ready_at, previous = "down", None, -1
    result = []
    for row in offers:
        t, available, acoustic = row["timeS"], row["opticalAvailable"], row["acousticFeasible"]
        if not math.isfinite(t) or t < 0 or t <= previous or not isinstance(available, bool) or not isinstance(acoustic, bool):
            raise ValueError("times must increase and link states must be Boolean")
        previous = t
        if not available:
            state, ready_at = "down", None
        elif state == "down":
            state, ready_at = "negotiating", t + duration_s
        if state == "negotiating" and t >= ready_at:
            state = "ready"
        result.append(dict(timeS=t, opticalState=state,
                           bearer="optical" if state == "ready" else "acoustic" if acoustic else "none"))
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)
    handshake = commands.add_parser("negotiate")
    handshake.add_argument("link_study", type=Path)
    handshake.add_argument("--setup-s", required=True, type=float)
    loop = commands.add_parser("induction")
    for name in ("tx-radius-m", "rx-radius-m", "distance-m", "tx-turns", "rx-turns",
                 "frequency-hz", "current-rms-a", "load-ohm"):
        loop.add_argument("--" + name, required=True, type=float)
    args = parser.parse_args()
    try:
        if args.command == "negotiate":
            result = negotiate(json.loads(args.link_study.read_text())["decisions"], args.setup_s)
        else:
            result = induction(args.tx_radius_m, args.rx_radius_m, args.distance_m, args.tx_turns,
                               args.rx_turns, args.frequency_hz, args.current_rms_a, args.load_ohm)
        print(json.dumps(result, indent=2, allow_nan=False))
    except (OSError, ValueError, KeyError) as exc:
        parser.exit(2, f"hybrid: {exc}\n")


if __name__ == "__main__":
    main()
