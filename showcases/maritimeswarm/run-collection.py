#!/usr/bin/env python3
"""Translate the paired pickup plan to INET tracks, source times, contacts and energy phases."""
# SPDX-License-Identifier: LGPL-3.0-or-later

import argparse
import csv
import json
import math
from pathlib import Path
import subprocess

from mission_planner import plan

HERE = Path(__file__).resolve().parent
MULES = {"dataMule": "10.0.1.3", "eastMule": "10.0.1.5"}
SOURCES = {"sensor": 601, "eastSensor": 603}
CASES = ("Cooperative", "NoCharge", "RadioOnly", "MissedOffload")


def prepare(scenario, assignments):
    """The fixed network has one trip per vehicle, with both leaving the buoy at zero."""
    jobs = {j["id"]: j for j in scenario["jobs"]}
    vehicles = {m["id"]: m for m in scenario["mules"]}
    if set(vehicles) != set(MULES) or set(jobs) != set(SOURCES) or {a["mule"] for a in assignments} != set(MULES):
        raise ValueError("the paired experiment needs two feasible assignments to distinct vehicles")
    lines = ["[Config Cooperative]", "extends = CollectionBase"]
    for a in assignments:
        node, sensor = a["mule"], a["job"]
        m, j = vehicles[node], jobs[sensor]
        x = j["position"][0]
        arrival, returned = a["arrival"], a["returned"]
        if (m["depot"] != [10, 0, -5] or j["position"][1:] != [0, -5] or a["start"] != 0
                or arrival <= 0.5 or returned + 1 >= 28 or not returned < a["ready"] <= 28):
            raise ValueError("expected a nonzero constant-depth trip and a charging period within this fixture")
        drive = list(MULES).index(node)
        # Transmit 0.5 s before closest approach, avoiding a coincident TX and RX.
        # Service starts after the return, with vehicle and buoy transducers 1 m apart.
        lines.extend([
            f"*.{sensor}.mobility.initialX = {x}m",
            f"*.{sensor}.app[0].startTime = {arrival-0.5}s",
            f'*.{sensor}.app[0].destAddress = "{MULES[node]}"',
            f'*.{node}.mobility.turtleScript = xml("<movement><set x=\'10\' y=\'0\' z=\'-5\' '
            f'speed=\'{abs(x-10)/min(arrival, returned-arrival)}\'/>'
            f'<moveto x=\'{x}\' t=\'{arrival}\'/><moveto x=\'10\' t=\'{returned-arrival}\'/></movement>")',
            f'*.{node}.app[0].availability = "{returned+0.1}s {returned+1}s"',
            f'*.{node}.energyStorage.nominalCapacity = {m["capacity"]}J',
            f'*.{node}.energyStorage.initialCapacity = {m["energy"]}J',
            f'*.drive[{drive}].phases = [{{start: 0s, power: {a["moving_power"]}W}}, '
            f'{{start: {returned}s, power: 0W}}]',
            # The alternating generator starts awake. Set its first interval to zero,
            # sleep until docking, then generate once and sleep past the horizon.
            f'*.dock[{drive}].generationInterval = simTime() == 0s ? 0s : {a["ready"]-returned}s',
            f'*.dock[{drive}].sleepInterval = simTime() == 0s ? {returned}s : 30s',
        ])
    lines.extend([
        "*.buoy.mobility.initialY = 1m",
        f'*.dock[*].powerGeneration = {scenario["charge_w"]}W',
        "", "[Config NoCharge]", "extends = Cooperative", "*.dock[*].powerGeneration = 0W",
        "", "[Config RadioOnly]", "extends = NoCharge",
        "*.drive[0].phases = [{start: 0s, power: 0W}]", "*.drive[1].phases = [{start: 0s, power: 0W}]",
        "", "[Config MissedOffload]", "extends = Cooperative", '*.eastMule.app[0].availability = "30s 31s"',
    ])
    return "\n".join(lines) + "\n"


def require(condition, message):
    if not condition:
        raise ValueError(message)


def verify(directory, case, assignments, scenario):
    scalars, positions, vectors = {}, {}, {}
    with (directory / f"{case}-#0.sca").open() as stream:
        for line in stream:
            if line.startswith("scalar CooperativeCollection.") and len(line.split()) == 4:
                _, path, key, value = line.split(maxsplit=3)
                scalars[path.split(".", 1)[1], key] = float(value)
    with (directory / f"{case}-#0.vec").open() as stream:
        for line in stream:
            fields = line.split()
            if line.startswith("vector ") and fields[3] == "positionX:vector":
                vectors[fields[1]] = fields[2].split(".")[1]
            elif fields and fields[0] in vectors:
                positions[vectors[fields[0]], float(fields[2])] = float(fields[3])
    with (directory / f"{case}.csv").open() as stream:
        captures = list(csv.DictReader(stream))
    require(captures[-1]["kind"] == "finished", f"{case} incomplete record capture")
    jobs = {j["id"]: j for j in scenario["jobs"]}
    used = {}
    for a in assignments:
        vehicle, sensor = a["mule"], a["job"]
        index = list(MULES).index(vehicle)
        require(positions[vehicle, a["arrival"]] == jobs[sensor]["position"][0] and
                positions[vehicle, a["returned"]] == 10, f"{case} wrong track for {vehicle}")
        missed = case == "MissedOffload" and vehicle == "eastMule"
        rows = [r for r in captures if r["recordHex"]
                and int.from_bytes(bytes.fromhex(r["recordHex"])[1:5], "big") == SOURCES[sensor]]
        stages = ["sent", f"ingress{index}"]
        if not missed:
            stages.extend([f"egress{index}", "ingress2", "bundle2", "received"])
        require([r["kind"] for r in rows] == stages and len({r["recordHex"] for r in rows}) == 1,
                f"{case} incorrect path or identity for {sensor}")
        require(float(rows[1]["timeSeconds"]) < a["arrival"], f"{case} pickup missed")
        if not missed:
            require(math.isclose(float(rows[2]["timeSeconds"]), a["returned"] + 0.1),
                    f"{case} unexpected offload time")
        require(scalars[f"{vehicle}.app[0]", "queued"] == int(missed), f"{case} incorrect backlog")
        energy = next(m["energy"] for m in scenario["mules"] if m["id"] == vehicle)
        used[vehicle] = energy - scalars[f"{vehicle}.energyStorage", "residualEnergyCapacity:last"]
    unique = scalars["shore.app[1]", "unique"]
    require(unique == (1 if case == "MissedOffload" else 2), f"{case} unexpected shore receipt count")
    print(case, int(unique), "delivered, net draw (J)", {m: round(v, 3) for m, v in used.items()})
    return used


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("--mode", choices=("release", "debug"), default="release")
    parser.add_argument("--controller", action="store_true", help="Use the initial mission-control assignments")
    args = parser.parse_args()
    directory = args.output.resolve()
    directory.mkdir(parents=True, exist_ok=False)
    scenario = json.loads((HERE / "collection.json").read_text())
    if args.controller:
        from mission_control import simulate
        assignments = [{k: v for k, v in entry.items() if k not in ("time", "event")}
                       for entry in simulate(scenario, [{"time": 0, "type": "replan"}])["events"]
                       if entry["event"] == "assigned"]
    else:
        assignments = plan(scenario)
    ini = directory / "assignments.ini"
    ini.write_text(prepare(scenario, assignments))
    energy = {}
    for case in CASES:
        with (directory / f"{case}.log").open("w") as log:
            subprocess.run(["inet", "--" + args.mode, "-u", "Cmdenv", "-f", "collection.ini", "-f",
                            str(ini), "-c", case, "-r", "0", f"--result-dir={directory}"], check=True,
                           cwd=HERE, stdout=log, stderr=subprocess.STDOUT)
        energy[case] = verify(directory, case, assignments, scenario)
    for a in assignments:
        vehicle = a["mule"]
        for control in ("RadioOnly", "Cooperative"):
            difference = energy["NoCharge"][vehicle] - energy[control][vehicle]
            require(abs(difference - a["energy_used"]) <= 0.021, f"Unexpected drive or charge energy for {vehicle}")


if __name__ == "__main__":
    main()
