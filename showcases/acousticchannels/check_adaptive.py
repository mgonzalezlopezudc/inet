# SPDX-License-Identifier: LGPL-3.0-or-later
"""Validate acoustic modem choices, completion times, decoding and emitted energy."""
import json
import math
from pathlib import Path
import re
import sys

from check_listening import read


# R and F identify robust and fast transmissions. A dash means no reception.
CASES = {
    "ModemAdaptive": ("RFFRRF", "110111"),
    "ModemRobust": ("RRRRRR", "111111"),
    "ModemFast": ("FFFFFF", "110011"),
    "ModemClear": ("RFFFFF", "111111"),
    "ModemNoisy": ("RRRRRR", "111111"),
    "ModemMargin": ("RRRRRR", "111111"),
    "ModemExpired": ("RRRRRR", "111111"),
    "ModemTick": ("RFRFRF", "111111"),
    "ModemRate": ("FFFFFF", "000000"),
    "ModemMissing": ("RRRRRR", "------"),
    "ModemGap": ("RFRFFF", "1-1111"),
    "ModemOverlap": ("RRRFFF", "111111"),
}


def verify(directory, name, reference):
    data = read(directory)
    modes, outcomes = CASES[name]
    departures = [1, 1.32, 1.64, 3.64, 5.64, 7.64] if name == "ModemOverlap" else [1, 3, 5, 7, 9, 11]
    starts = [round(t * 1e9) for t in departures]
    if data["transmitter", "fastMode:vector"] != [(t, m == "F") for t, m in zip(starts, modes)]:
        raise ValueError(f"{name} unexpected mode selection")
    states = [(0, 1)]
    reports = []
    energy = 0
    ratios = []
    for i, (start, mode, outcome) in enumerate(zip(starts, modes, outcomes)):
        duration = 150_000_000 if mode == "F" else 300_000_000
        power = 25 if mode == "F" and name != "ModemRate" else 100
        energy += duration * power / 1e9
        states.extend([(start, 2), (start + duration, 1)])
        if outcome == "-":
            continue
        end = start + duration + 66_666_667
        reports.append((end, int(outcome)))
        noisy = name in ("ModemNoisy", "ModemRate") or (
            name in ("ModemAdaptive", "ModemRobust", "ModemFast") and i in (2, 3))
        ratios.append((end, reference * power / 100 / (10 if noisy else 1)))
    if data["transmitter", "transmissionState:vector"] != states:
        raise ValueError(f"{name} incorrect airtime")
    if data["transmitter", "decoded:vector"] != reports:
        raise ValueError(f"{name} unexpected decode reports")
    if data["sink", "packetLengths:vector"] != [(t, 204) for t, _ in reports]:
        raise ValueError(f"{name} unexpected upper-layer indications")
    observed = data["receiver", "minSnir:vector"]
    if len(observed) != len(ratios) or any(t != u or not math.isclose(x, y, rel_tol=1e-10)
                                           for (t, x), (u, y) in zip(observed, ratios)):
        raise ValueError(f"{name} unexpected measured SNIR")
    scalar = next(directory.glob("*.sca")).read_text()
    actual = float(re.search(r"^scalar \S+\.transmitter\.transmitter radiatedEnergy (\S+)", scalar, re.M)[1]) * 1e9
    if not math.isclose(energy, actual, rel_tol=1e-10):
        raise ValueError(f"{name} expected {energy} nJ, got {actual}")
    print(name, modes, outcomes, f"{actual:g} nJ")


def main(root):
    results = json.loads((root / "results.json").read_text())
    if sorted(r["config"] for r in results) != sorted(CASES):
        raise ValueError("Incomplete adaptive modem comparison")
    runs = {}
    for result in results:
        if result["status"] or "error" in result:
            raise ValueError(result)
        runs[result["config"]] = root / result["directory"]
    reference = read(runs["ModemRobust"])["receiver", "minSnir:vector"][0][1]
    if not math.isfinite(reference) or reference <= 0:
        raise ValueError("Invalid reference SNIR")
    for name, directory in runs.items():
        verify(directory, name, reference)


if __name__ == "__main__":
    main(Path(sys.argv[1]))
