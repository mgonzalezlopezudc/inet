# SPDX-License-Identifier: LGPL-3.0-or-later
"""Compare packet-level loop transfer with the standalone RMS voltage calculation."""
import json
import math
from pathlib import Path
import sys

from check_listening import read
from environment.hybrid import induction


# Distance (m), pickup turns, frequency (Hz), drive and load (ohms),
# extra power attenuation (1/m), sensitivity (W).
CASES = {
    "CoilOne": (1, 100, 10000, 10, 50, 0, 1e-10),
    "CoilTwo": (2, 100, 10000, 10, 50, 0, 1e-10),
    "CoilThree": (3, 100, 10000, 10, 50, 0, 1e-10),
    "CoilSensitive": (3, 100, 10000, 10, 50, 0, 1e-11),
    "CoilTurns": (3, 200, 10000, 10, 50, 0, 1e-10),
    "CoilFrequency": (3, 100, 20000, 10, 50, 0, 1e-10),
    "CoilDecay": (2, 100, 10000, 10, 50, 1, 1e-10),
    "CoilLoss": (2, 100, 10000, 10, 50, 1.1, 1e-10),
    "CoilLoad": (2, 100, 10000, 10, 100, 0, 1e-10),
    "CoilDrive": (2, 100, 10000, 20, 50, 0, 1e-10),
}


def verify(directory, name):
    distance, turns, frequency, drive, load, decay, sensitivity = CASES[name]
    estimate = induction(0.1, 0.02, distance, 100, turns, frequency, math.sqrt(1 / drive), load)
    power = estimate["idealLoadPowerW"] * math.exp(-decay * distance)
    data = read(directory)
    offers = [(t * 10**9, 204) for t in (1, 6, 11)]
    duration = 300000000 + round(distance / 299792458 * 1e9)
    expected = [(t + duration, bits) for t, bits in offers if power >= sensitivity]
    if data["source", "packetLengths:vector"] != offers or data["sink", "packetLengths:vector"] != expected:
        raise ValueError(f"{name} unexpected packet times or sizes")
    snir = data["receiver", "minSnir:vector"]
    if [t for t, _ in snir] != [t for t, _ in expected]:
        raise ValueError(f"{name} unexpected reception times")
    # No interferers. The configured -90 dBm background contributes 1 pW.
    if any(not math.isclose(value * 1e-12, power, rel_tol=1e-9) for _, value in snir):
        raise ValueError(f"{name} signal power differs from loop calculation")
    print(name, f"{power * 1e12:.3f} pW predicted", len(snir), "received")
    return snir[0][1] if snir else None


def check(root):
    results = json.loads((root / "results.json").read_text())
    if sorted(r["config"] for r in results) != sorted(CASES):
        raise ValueError("Incomplete induction campaign")
    values = {}
    for result in results:
        if result["status"] or "error" in result:
            raise ValueError(result)
        values[result["config"]] = verify(root / result["directory"], result["config"])
    return values


if __name__ == "__main__":
    check(Path(sys.argv[1]))
