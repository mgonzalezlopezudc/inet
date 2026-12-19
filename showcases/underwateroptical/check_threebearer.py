# SPDX-License-Identifier: LGPL-3.0-or-later
"""Verify sequential bearer probes and actual packet departures on all three interfaces."""
from decimal import Decimal
import json
import math
from pathlib import Path
import sys


# Selected subnet per offer, total echoed probes, optical and induction timeout (ns).
CASES = {
    "HybridThree": ("OIA", 2, 5000000, 20000000),
    "HybridInductionLost": ("OAA", 2, 5000000, 20000000),
    "HybridInductionLate": ("OAA", 2, 5000000, 10000000),
    "HybridInductionStop": ("O", 2, 5000000, 20000000),
    "HybridDark": ("AIA", 1, 5000000, 20000000),
    "HybridAcoustic": ("AAA", 0, 5000000, 20000000),
    "HybridOpticalLate": ("AIA", 2, 800000, 20000000),
    "HybridInductionBoundary": ("OAA", 2, 5000000, 11360014),
    "HybridInductionTick": ("OIA", 2, 5000000, 11360015),
}


def range_at(time):
    s = time / 1e9
    if s <= 1:
        return 10
    if s < 3.9:
        return 10 - 8 * (s - 1) / 2.9
    if s < 4.3:
        return 2
    if s < 6.9:
        fraction = (s - 4.3) / 2.6
        return math.hypot(2 + 8 * fraction, 10 * fraction)
    return math.hypot(10, 10)


def verify(directory, name):
    sequence, echoes, optical_timeout, induction_timeout = CASES[name]
    choices, arrivals, frames, wrong_port = [], [], [[], [], []], []
    ids = {}
    for line in next(directory.glob("*.vec")).read_text().splitlines():
        fields = line.split()
        if not fields:
            continue
        if fields[0] == "vector":
            module, metric = fields[2:4]
            if module.endswith(".surveyor.app[0]") and metric == "bearerSelected:vector":
                ids[fields[1]] = choices
            elif module.endswith(".logger.app[0]") and metric == "rcvdPkSeqNo:vector":
                ids[fields[1]] = arrivals
            elif module.endswith(".surveyor.udp") and metric == "droppedPkWrongPort:vector(count)":
                ids[fields[1]] = wrong_port
            for i in range(3):
                if module.endswith(f".surveyor.wlan[{i}].mac") and metric == "sentDownPk:vector(packetBytes)":
                    ids[fields[1]] = frames[i]
        elif fields[0] in ids:
            ids[fields[0]].append((int(Decimal(fields[2]) * 10**9), int(fields[3])))

    expected_frames = [[], [], []]
    expected_choices, expected_arrivals = [], []
    for i, mode in enumerate(sequence):
        start = (1 + 3 * i) * 10**9
        bearer = "OAI".index(mode)
        expected_frames[0].append((start, 59))
        if mode == "O":
            decision = start + 1136088
            flight = 632044
        else:
            expected_frames[2].append((start + optical_timeout, 59))
            if mode == "I":
                decision = start + optical_timeout + 11360014
                flight = 6320007
            else:
                decision = start + optical_timeout + induction_timeout
                flight = 163200000 + round(range_at(decision) / 1500 * 1e9)
        expected_choices.append((decision, bearer))
        expected_arrivals.append((decision + flight, i))
        expected_frames[bearer].append((decision, 67))
    if name == "HybridInductionStop":
        expected_frames[0].append((4000000000, 59))
        expected_frames[2].extend([(4005000000, 59), (4016360014, 79)])
        if wrong_port != [(0, 0), (4016360014, 1)]:
            raise ValueError("Expected the late reply to reach a closed UDP port")
    if choices != expected_choices or arrivals != expected_arrivals or frames != expected_frames:
        raise ValueError(f"{name} unexpected choices, arrivals or frames: {choices} {arrivals} {frames}")
    scalars = next(directory.glob("*.sca")).read_text().splitlines()
    for app, metric, value in [(0, "packetReceived:sum(packetBytes)", 16 * len(sequence)),
                               (1, "echoedPk:sum(packetBytes)", 8 * echoes)]:
        if f"scalar ThreeBearerSurvey.logger.app[{app}] {metric} {value}" not in scalars:
            raise ValueError(f"{name} incorrect {metric}")
    delays = [(arrival - (1 + 3 * i) * 10**9) / 1e6 for i, (arrival, _) in enumerate(arrivals)]
    print(name, sequence, delays)
    return delays


def check(root):
    results = json.loads((root / "results.json").read_text())
    if sorted(r["config"] for r in results) != sorted(CASES):
        raise ValueError("Incomplete three-bearer campaign")
    delays = {}
    for r in results:
        if r["status"] or "error" in r:
            raise ValueError(r)
        delays[r["config"]] = verify(root / r["directory"], r["config"])
    return delays


if __name__ == "__main__":
    check(Path(sys.argv[1]))
