#!/usr/bin/env python3
"""Verify two signal-control experiments and report every completed SUMO trip."""

import argparse
import csv
from decimal import Decimal
from pathlib import Path
import re
import subprocess
import xml.etree.ElementTree as ET


SCENE = Path(__file__).resolve().parents[3] / "showcases/wireless/itsg5/sumo"


def require(condition, message):
    if not condition:
        raise ValueError(message)


def run(config, output, backend):
    directory = output / config
    directory.mkdir(parents=True, exist_ok=True)
    corridor = config.startswith("Corridor")
    # Keep the original route, signal program and step length. Add trip
    # reporting in the run directory so concurrent runs cannot share files.
    scenario = ET.parse(SCENE / ("priority.sumocfg" if corridor else "advice.sumocfg"))
    for item in scenario.find("input"):
        item.set("value", str(SCENE / item.attrib["value"]))
    emissions = ET.SubElement(scenario.getroot(), "output")
    ET.SubElement(emissions, "tripinfo-output", value=str(directory / "trips.xml"))
    devices = ET.SubElement(scenario.getroot(), "emissions")
    ET.SubElement(devices, "device.emissions.probability", value="1")
    scenario.write(directory / "scenario.sumocfg")
    command = [
        "inet", "--debug", "-u", "Cmdenv", "-f", "intersection.ini", "-c", config, "-r", "0",
        "--sim-time-limit=60s", "--cmdenv-express-mode=false", "--cmdenv-event-banners=false",
        "--*.vehicle[*].**.cmdenv-log-level=warn", "--*.roadside.**.cmdenv-log-level=warn",
        "--*.radioMedium.**.cmdenv-log-level=warn",
        "--*.sumoManager.cmdenv-log-level=detail", f'--*.sumoManager.backend="{backend}"',
        f'--*.sumoManager.sumoConfiguration="{directory / "scenario.sumocfg"}"', f"--result-dir={directory}",
    ]
    log = directory / "simulation.log"
    with log.open("w") as stream:
        result = subprocess.run(command, cwd=SCENE, stdout=stream, stderr=subprocess.STDOUT, timeout=90)
    require(result.returncode == 0, f"{config} failed. See {log}")
    trips = {}
    for trip in ET.parse(directory / "trips.xml").findall("tripinfo"):
        trips[trip.attrib["id"]] = {
            "travel_s": float(trip.attrib["duration"]),
            "stops": int(trip.attrib["waitingCount"]),
            "waiting_s": float(trip.attrib["waitingTime"]),
            "fuel_mg": float(trip.find("emissions").attrib["fuel_abs"]),
        }
    expected = {"emergency", "ordinary1", "ordinary2"} if corridor else {"west", "south"}
    require(trips.keys() == expected, f"Incomplete trips in {config}")
    with log.open() as stream:
        records = [match[1].split() for line in stream if (match := re.search(r"\bSUMO (.*)$", line))]
    require(any(record[0] == "step" for record in records), f"No traffic trace in {log}")
    return trips, records


def check_advice(config, records):
    requests = [r for r in records if r[:2] == ["set", "speed"]]
    releases = [r for r in records if r[:2] == ["released", "speed"]]
    commands = {}
    for fields in records:
        if fields[0] == "step":
            step = fields[1]
        if fields[:2] in (["set", "speed"], ["released", "speed"]):
            require(step not in commands, f"Two speed commands in step {step} of {config}")
            commands[step] = fields
    if config == "IntersectionNoAdvice":
        require(not requests and not releases, "Unadvised vehicle received a command")
    else:
        require(requests and releases, f"Missing speed advice or withdrawal in {config}")
        require(all(r[2] == "west" and 0 < float(r[3]) < 6 for r in requests), "Invalid advice target")
        require(all(r[2] == "west" for r in releases), "Wrong release target")
    return commands


def check_priority(config, records):
    changes = [r[2:] for r in records if r[:2] == ["set", "phase"]]
    if config == "CorridorPriority":
        require(changes == [["first", "1"], ["second", "1"]], f"Wrong priority commands {changes}")
        for light in ("first", "second"):
            samples = []
            step = None
            for record in records:
                if record[0] == "step":
                    step = Decimal(record[1])
                elif record[:2] == ["signal", light]:
                    require(step is not None, f"{light} signal precedes its step")
                    samples.append((step, record[2]))
            states = [state for _, state in samples]
            first_yellow = states.index("yr")
            first_green = states.index("rG")
            yellow = samples[first_yellow:first_green]
            require(samples[first_green][0] < Decimal(10) and len(yellow) == 20 and
                    all(state == "yr" and time == yellow[0][0] + Decimal(i) / 10
                        for i, (time, state) in enumerate(yellow)) and
                    samples[first_green][0] == yellow[0][0] + Decimal(2),
                    f"{light} has no early main-road green with a full 2 s clearance")
    else:
        require(not changes, f"Unexpected changes in {config}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("--backend", choices=("embedded", "traci"), default="embedded")
    args = parser.parse_args()
    output = args.output.resolve()
    results = {}
    commands = {}
    for config in ("IntersectionNoAdvice", "IntersectionPerfectAdvice", "IntersectionSpeedAdvice",
                   "CorridorFixed", "CorridorUnmatched", "CorridorPriority"):
        trips, records = run(config, output, args.backend)
        if config.startswith("Intersection"):
            commands[config] = check_advice(config, records)
        else:
            check_priority(config, records)
        results[config] = trips
        print(config, trips, flush=True)
    require(results["CorridorFixed"] == results["CorridorUnmatched"], "Unmatched station affected traffic")
    require(commands["IntersectionSpeedAdvice"] == commands["IntersectionPerfectAdvice"],
            "The clear radio path changed controller commands at SUMO step boundaries")
    for config in ("IntersectionSpeedAdvice", "IntersectionPerfectAdvice"):
        require(results[config]["west"]["waiting_s"] < results["IntersectionNoAdvice"]["west"]["waiting_s"],
                f"The west vehicle did not slow before the red in {config}")
        require(results[config]["south"] == results["IntersectionNoAdvice"]["south"],
                f"The green approach changed in {config}")
    require(results["CorridorPriority"]["emergency"]["travel_s"] < results["CorridorFixed"]["emergency"]["travel_s"],
            "The emergency vehicle did not benefit in the test corridor")
    with (output / "trips.csv").open("w", newline="") as stream:
        writer = csv.DictWriter(stream, fieldnames=["config", "vehicle", "travel_s", "stops", "waiting_s", "fuel_mg"])
        writer.writeheader()
        for config, trips in results.items():
            for vehicle, values in sorted(trips.items()):
                writer.writerow(dict(config=config, vehicle=vehicle, **values))


if __name__ == "__main__":
    main()
