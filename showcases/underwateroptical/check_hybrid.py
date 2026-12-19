# SPDX-License-Identifier: LGPL-3.0-or-later
"""Verify probe decisions, optical echoes and end-to-end observation delivery."""
from decimal import Decimal
import json
from pathlib import Path
import sys


# O = optical, A = acoustic. Count requests actually echoed at the logger.
CASES = {
    "ProbeSurvey": ("OAO", 2),
    "ProbeAligned": ("OOO", 3),
    "ProbeDark": ("AAA", 0),
    "ProbeReverse": ("AAA", 3),
    "ProbeLate": ("AAA", 3),
    "ProbeStop": ("", 1),
    "ProbeDeadline": ("AAA", 3),
    "ProbeTick": ("OOO", 3),
    "TrackSurvey": ("OOO", 3),
    "TrackBeam": ("OAO", 2),
    "TrackAperture": ("OAO", 2),
    "TrackShort": ("OAO", 2),
    "TrackDim": ("OAO", 2),
    "TrackFull": ("OOO", 3),
    "TrackProjected": ("OAO", 2),
}


def verify(directory, name, expectations=None):
    expected, echoes = (CASES if expectations is None else expectations)[name]
    ids = {}
    choices, arrivals = [], []
    frames = [[], []]
    wrong_port = []
    for line in next(directory.glob("*.vec")).read_text().splitlines():
        fields = line.split()
        if not fields:
            continue
        if fields[0] == "vector":
            if fields[2].endswith(".surveyor.udp") and fields[3] == "droppedPkWrongPort:vector(count)":
                ids[fields[1]] = wrong_port
            for index in range(2):
                if fields[2].endswith(f".surveyor.wlan[{index}].mac") and fields[3] == "sentDownPk:vector(packetBytes)":
                    ids[fields[1]] = frames[index]
            if fields[2].endswith(".surveyor.app[0]") and fields[3] == "opticalSelected:vector":
                ids[fields[1]] = choices
            if fields[2].endswith(".logger.app[0]") and fields[3] == "rcvdPkSeqNo:vector":
                ids[fields[1]] = arrivals
        elif fields[0] in ids:
            ids[fields[0]].append((int(Decimal(fields[2]) * 10**9), int(fields[3])))
    scalars = next(directory.glob("*.sca")).read_text().splitlines()

    def count(app, key):
        return next(int(line.split()[-1]) for line in scalars if f".logger.app[{app}] {key} " in line)

    if count(1, "echoedPk:sum(packetBytes)") != 8 * echoes or count(0, "packetReceived:sum(packetBytes)") != 16 * len(expected):
        raise ValueError(f"{name} unexpected echo or observation volume")
    if [v for _, v in choices] != [int(c == "O") for c in expected] or [v for _, v in arrivals] != list(range(len(expected))):
        raise ValueError(f"{name} unexpected decisions or delivery {choices} {arrivals}")
    timeout = {"ProbeLate": 800000, "ProbeDeadline": 1136088}.get(name, 5000000)
    probes = [(t * 10**9, 59) for t in ((1,) if name == "ProbeStop" else (1, 4, 7))]
    if name == "ProbeStop":
        # UDP closes before the reply. The resulting ICMP port-unreachable frame
        # is the only permitted extra transmission.
        if wrong_port != [(0, 0), (1001136088, 1)]:
            raise ValueError(f"{name} expected a reply to the closed socket")
        probes.append((1001136088, 79))
    for index, observed in enumerate(frames):
        requests = probes if index == 0 else []
        samples = [(t, 67) for t, optical in choices if optical == 1 - index]
        if observed != sorted(requests + samples):
            raise ValueError(f"{name} unexpected frames on wlan{index}: {observed}")
    delays = []
    for i, ((decision, optical), (arrival, _)) in enumerate(zip(choices, arrivals)):
        start = (1 + 3 * i) * 10**9
        # 71 B per probe on the wire, 1 Mbps, plus 44–63 ns of propagation each way.
        if optical:
            valid = 1136088 <= decision - start <= 1136126 and 632044 <= arrival - decision <= 632063
        else:
            valid = decision - start == timeout and 169866667 <= arrival - decision <= 172630000
        if not valid:
            raise ValueError(f"{name} wrong decision or arrival {decision} {arrival}")
        delays.append((arrival - start) / 1e6)
    print(name, expected, echoes, delays)
    return delays


def check(root):
    results = json.loads((root / "results.json").read_text())
    if sorted(r["config"] for r in results) != sorted(CASES):
        raise ValueError("Expected complete probe and tracking campaigns")
    delays = {}
    for result in results:
        if result["status"] or "error" in result:
            raise ValueError(result)
        delays[result["config"]] = verify(root / result["directory"], result["config"])
    return delays


if __name__ == "__main__":
    check(Path(sys.argv[1]))
