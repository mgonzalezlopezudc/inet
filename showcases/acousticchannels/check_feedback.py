# SPDX-License-Identifier: LGPL-3.0-or-later
"""Check actual report airtime, freshness, loss and forward mode decisions."""
import json
import math
from pathlib import Path
import re
import sys

from check_listening import read


# Forward mode and decode sequences, report transmissions, delivered indications,
# valid decoded reports (including stale ones), accepted reports by index.
ALL = tuple(range(6))
CASES = {
    "ReturnAdaptive": ("RFFRRF", "110111", ALL, ALL, ALL, ALL),
    "ReturnClear": ("RFFFFF", "111111", ALL, ALL, ALL, ALL),
    "ReturnEfficient": ("RFFRRF", "110111", ALL, ALL, ALL, ALL),
    "ReturnSilent": ("RRRRRR", "111111", ALL, (), (), ()),
    "ReturnCorrupt": ("RRRRRR", "111111", ALL, ALL, (), ()),
    "ReturnExpired": ("RRRRRR", "111111", ALL, ALL, ALL, ()),
    "ReturnLate": ("RRRRRR", "111111", (0, 2, 4), (0, 2, 4), (0, 2, 4), ()),
    "ReturnPulse": ("RFRFFF", "111111", ALL, ALL, (0, 2, 3, 4, 5), (0, 2, 3, 4, 5)),
    "ReturnDeadline": ("RRRRRR", "111111", ALL, ALL, ALL, ALL),
    "ReturnTick": ("RFRFRF", "111111", ALL, ALL, ALL, ALL),
}


def verify(directory, name):
    modes, flags, sent, delivered, returned, accepted = CASES[name]
    data = read(directory)
    departures = [(1 + 2 * i) * 10**9 for i in ALL]
    expected_modes = [(t, int(mode == "F")) for t, mode in zip(departures, modes)]
    forward_durations = [150000000 if m == "F" else 300000000 for m in modes]
    completion = [t + d + 66666667 for t, d in zip(departures, forward_durations)]
    report_duration = 2640000000 if name == "ReturnLate" else 264000000
    returned_at = [t + report_duration + 66666667 for t in completion]
    if data["transmitter", "fastMode:vector"] != expected_modes:
        raise ValueError(f"{name} incorrect forward modes")
    if data["feedbackSource", "dataDecoded:vector"] != list(zip(completion, map(int, flags))):
        raise ValueError(f"{name} incorrect forward decode sequence")
    if data["sink", "packetLengths:vector"] != [(t, 204) for t in completion]:
        raise ValueError(f"{name} incorrect forward payload")
    transmission = [(0, 1)]
    for i in sent:
        transmission.extend([(completion[i], 2), (completion[i] + report_duration, 1)])
    if data["returnTransmitter", "transmissionState:vector"] != transmission:
        raise ValueError(f"{name} unexpected reverse airtime")
    if [t for t, _ in data["feedbackSource", "reportSent:vector"]] != [completion[i] for i in sent]:
        raise ValueError(f"{name} incorrect sent report times")
    if [t for t, _ in data.get(("feedbackSource", "reportDropped:vector"), [])] != [completion[i] for i in ALL if i not in sent]:
        raise ValueError(f"{name} wrong busy-drop timing")
    if data["feedbackSink", "packetLengths:vector"] != [(returned_at[i], 168) for i in delivered]:
        raise ValueError(f"{name} unexpected reverse packet indications")
    if data["transmitter", "decoded:vector"] != [(returned_at[i], int(flags[i])) for i in returned]:
        raise ValueError(f"{name} incorrect decoded reports")
    if data.get(("transmitter", "feedbackAccepted:vector"), []) != [(returned_at[i], int(i in accepted)) for i in returned]:
        raise ValueError(f"{name} incorrect accepted feedback")
    sca = next(directory.glob("*.sca")).read_text()
    forward_energy = sum(d * (25 if mode == "F" else 100) / 1e9 for d, mode in zip(forward_durations, modes))
    actual = float(re.search(r'^scalar \S+\.transmitter\.transmitter radiatedEnergy (\S+)', sca, re.M)[1]) * 1e9
    if not math.isclose(actual, forward_energy, rel_tol=1e-10):
        raise ValueError(f"{name} incorrect forward energy")
    reverse_energy = len(sent) * report_duration * (25 if name == "ReturnEfficient" else 1000) / 1e9
    print(name, modes, flags, len(accepted), "accepted", f"{actual:g} + {reverse_energy:g} nJ")
    return actual, reverse_energy


def check(root):
    results = json.loads((root / "results.json").read_text())
    if sorted(r["config"] for r in results) != sorted(CASES):
        raise ValueError("Incomplete acoustic feedback campaign")
    values = {}
    for r in results:
        if r["status"] or "error" in r:
            raise ValueError(r)
        values[r["config"]] = verify(root / r["directory"], r["config"])
    return values


if __name__ == "__main__":
    check(Path(sys.argv[1]))
