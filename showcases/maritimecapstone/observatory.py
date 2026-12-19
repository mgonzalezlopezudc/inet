#!/usr/bin/env python3
"""Run the Smart Ocean Observatory cases and join version 1 records to shore receipts."""
# SPDX-License-Identifier: LGPL-3.0-or-later

import argparse
import csv
import json
import math
import re
import shlex
import struct
import subprocess
from collections import Counter
from decimal import Decimal
from pathlib import Path

HERE = Path(__file__).resolve().parent
CASES = {
    # Offered, admitted by the buoy, unique at shore, extra shore copies
    "Observatory": (6, 6, 6, 0), "Observatory3d": (6, 6, 6, 0),
    "Waves": (6, 5, 5, 0), "WaveFallback": (6, 6, 6, 0),
    "CoastalOutage": (6, 6, 1, 0), "MissedPass": (6, 6, 0, 0),
    "ShortContact": (6, 6, 2, 0), "LateContact": (6, 6, 4, 0),
    "EarlyContact": (6, 6, 6, 0), "LowEnergy": (5, 5, 5, 0),
    "Anomaly": (7, 7, 7, 0), "EmergencyCopies": (7, 11, 7, 3),
}
PREFIX = "SmartOceanObservatory."
HEADER = struct.Struct(">BIQQH")
NODES = ("source", "gateway", "auv")
# Relay indices follow the recorder's relayModules list. The satellite
# emits a handoff at ingress1 while the coastal relay also reports egress2.
PREDECESSORS = {
    "ingress0": ("sent",), "egress0": ("ingress0",),
    "ingress1": ("egress0",), "ingress2": ("egress0",), "egress2": ("ingress2",),
    "ingress3": ("ingress1", "egress2"), "bundle3": ("ingress3",), "received": ("bundle3",),
}


def require(ok, message):
    if not ok:
        raise ValueError(message)


def config_name(value):
    require(re.fullmatch(r"[a-zA-Z0-9_][a-zA-Z0-9_-]*", value), f"Invalid configuration name {value!r}")
    return value


def seconds(value):
    """Read seconds and SI submultiples used by MarineObservationTiming."""
    match = re.fullmatch(r"([0-9]+(?:\.[0-9]+)?(?:[eE][+-]?[0-9]+)?)([munpfa]?s)?", str(value))
    require(match, f"Invalid simulation time {value!r}")
    number = Decimal(match[1])
    require(math.isfinite(float(number)), f"Invalid simulation time {value!r}")
    exponent = ("s", "ms", "us", "ns", "ps", "fs", "as").index(match[2] or "s") * -3
    return number.scaleb(exponent)


def read_records(path, age):
    records, totals = {}, {}
    sources = set()
    age = seconds(age)
    require(age > 0, "Invalid maximum record age")
    horizon = None
    sink_total = None
    last_time = 0
    with path.open(newline="") as stream:
        rows = csv.reader(stream)
        require(next(rows, None) == ["kind", "origin", "timeSeconds", "recordHex", "total"], "Unexpected trace header")
        for kind, origin, timestamp, wire, total in rows:
            require(horizon is None, "Trailing data after finished")
            if kind == "source":
                source = int(origin)
                require(not (timestamp or wire or total or records or totals) and
                        0 < source <= 0xffffffff and source not in sources,
                        "Invalid source declaration")
                sources.add(source)
                continue
            if kind == "sourceTotal":
                source = int(origin)
                require(not (timestamp or wire) and source in sources and source not in totals and sink_total is None,
                        "Invalid source total")
                totals[source] = int(total)
                continue
            if kind == "sinkTotal":
                require(not (origin or timestamp or wire) and sources == totals.keys() and sink_total is None,
                        "Invalid sink total")
                sink_total = int(total)
                continue
            time = seconds(timestamp)
            require(time >= last_time, "Invalid event time")
            last_time = time
            if kind == "finished":
                require(not (origin or wire or total), "Unexpected fields at finish")
                horizon = float(time)
                continue
            require(not totals and sink_total is None and not total, "Unexpected event after totals")
            raw = bytes.fromhex(wire)
            require(len(raw) >= HEADER.size, "Truncated observation")
            version, source, sequence, ns, length = HEADER.unpack_from(raw)
            require(version == 1 and source in sources and len(raw) == HEADER.size + length, "Malformed observation")
            key = source, sequence
            if kind in ("sent", "refused"):
                require(key not in records and int(origin) == source, "Invalid source identity")
                created = Decimal(ns).scaleb(-9)
                require(created <= time, "Future timestamp")
                records[key] = dict(source=source, sequence=sequence, created=float(created),
                                    deadline=float(created + age), wire=raw, events=[], received=None)
            else:
                require(key in records and records[key]["wire"] == raw, f"Unknown or conflicting record {key}")
                require(not origin and kind in PREDECESSORS and
                        any(stage in PREDECESSORS[kind] for stage, _ in records[key]["events"]),
                        f"Unexpected or out-of-order {kind} for {key}")
                if kind == "received":
                    # Preserve the exact exclusive deadline even for fractional seconds.
                    require(time < Decimal(ns).scaleb(-9) + age, f"Expired receipt for {key}")
                    if records[key]["received"] is None:
                        records[key]["received"] = float(time)
            records[key]["events"].append([kind, float(time)])
    require(horizon is not None and totals and sink_total is not None, "Incomplete trace")
    require(Counter(source for source, _ in records) == Counter(totals), "Missing source events")
    for record in records.values():
        del record["wire"]
    received = sum(kind == "received" for r in records.values() for kind, _ in r["events"])
    require(received == sink_total, "Sink total disagrees with trace")
    return list(records.values()), horizon


def run_id(stream, config, network=None):
    """Reject SCA and VEC files copied from a different run."""
    identifier = None
    attributes = {}
    for line in stream:
        if line.startswith("run "):
            identifier = line.split()[1]
        elif line.startswith("attr "):
            _, name, value = line.rstrip().split(maxsplit=2)
            attributes[name] = value
        elif identifier:
            break
    stream.seek(0)
    networks = (network,) if network else (PREFIX[:-1], "inet.showcases.maritimecapstone." + PREFIX[:-1])
    require(identifier and attributes.get("configname") == config and attributes.get("runnumber") == "0"
            and attributes.get("network") in networks, f"Unexpected run in {stream.name}")
    return identifier


def read_results(directory, config, *, reconstruct_positions=False, network=None):
    stem = directory / (config_name(config) + "-#0")
    prefix = network.rsplit(".", 1)[-1] + "." if network else PREFIX
    parameters, scalars = {}, {}
    with stem.with_suffix(".sca").open() as stream:
        identifier = run_id(stream, config, network)
        for line in stream:
            if line.startswith(("par " + prefix, "scalar " + prefix)):
                kind, module, key, value = line.rstrip().split(maxsplit=3)
                name = module[len(prefix):] + "." + key
                if kind == "par":
                    require(name not in parameters, f"Duplicate parameter {name}")
                    parameters[name] = value
                elif " " not in value:
                    require(name not in scalars, f"Duplicate scalar {name}")
                    scalars[name] = float(value)
    records, horizon = read_records(directory / f"{config}-0.csv", parameters["shore.app[1].maxRecordAge"])
    if config in CASES or config == "Feedback":
        require(horizon == 240, "Expected the full 240 s observatory run")
    raw = json.loads(json.loads(parameters["groundRelay.app[0].contacts"])).split()
    require(len(raw) % 3 == 0, "Invalid contact tuples")
    contacts = [[float(seconds(raw[i+1])), float(seconds(raw[i+2]))] for i in range(0, len(raw), 3)]
    require(all(start < end for start, end in contacts), "Empty or reversed contact")
    links = {}
    for label, parameter in (("sat", "gateway.app[0].satAvailability"),
                             ("udp", "gateway.app[0].availability"),
                             ("optical", "source.app[0].opticalAvailability")):
        times = [float(seconds(t)) for t in json.loads(json.loads(parameters[parameter])).split()]
        require(len(times) % 2 == 0 and times == sorted(times) and
                all(start < end for start, end in zip(times[::2], times[1::2])), "Invalid availability intervals")
        links[label] = list(zip(times[::2], times[1::2]))
    energy = {node: [] for node in NODES}
    satellite = []
    selected = {prefix + node + ".energyStorage residualEnergyCapacity:vector": values
                for node, values in energy.items()}
    selected[prefix + "ship[0].satMac activeSatelliteId:vector"] = satellite
    delays = []
    selected[prefix + "shore.app[1] observationDelay:vector"] = delays
    vectors = {}
    with stem.with_suffix(".vec").open() as stream:
        require(run_id(stream, config, network) == identifier, "Scalar and vector run identifiers differ")
        for line in stream:
            fields = line.split()
            if line.startswith("vector "):
                key = " ".join(fields[2:4])
                if key in selected:
                    require(len(fields) == 5 and fields[4] == "ETV", "Expected event, time and value columns")
                    require(fields[1] not in vectors and all(v is not selected[key] for v in vectors.values()),
                            f"Duplicate vector {key}")
                    vectors[fields[1]] = selected[key]
            elif fields and fields[0] in vectors:
                require(len(fields) == 4, f"Invalid vector sample {line!r}")
                samples = vectors[fields[0]]
                time, value = float(fields[2]), float(fields[3])
                require(0 <= time <= horizon and (not samples or samples[-1][0] <= time) and math.isfinite(value),
                        f"Invalid sample in vector {fields[0]}")
                samples.append([time, value])
    require(satellite and all(energy.values()), "Missing satellite or battery measurements")
    # The sink emits one delay per first receipt. Equal totals alone cannot
    # distinguish a capture from another contact schedule using the same traffic.
    receipts = sorted((r["received"], r["received"] - r["created"])
                      for r in records if r["received"] is not None)
    require(len(receipts) == len(delays) and all(t == arrival and abs(d - delay) < 1e-10
            for (t, d), (arrival, delay) in zip(receipts, sorted(delays))),
            "Capture and shore delay vector disagree")
    counts = Counter(kind for record in records for kind, _ in record["events"])
    generated = Counter(record["source"] for record in records)
    for source in ("source.app[0]", "auv.app[0]"):
        require(generated[int(parameters[source + ".sourceId"])] == scalars[source + ".generated"],
                f"Source total disagrees with {source}")
    unique = sum(r["received"] is not None for r in records)
    metrics = (len(records), counts["ingress0"], unique, counts["received"] - unique)
    require(metrics[1:] == (scalars["gateway.app[0].accepted"], scalars["shore.app[1].unique"],
                            scalars["shore.app[1].duplicates"]), "Trace and independent scalars disagree")
    require(counts["received"] == scalars["shore.app[1].received"] and scalars["shore.app[1].conflicts"] == 0,
            "Inconsistent shore receipts")
    require(counts["ingress1"] == scalars["sat[0].satApp.groundHandoffs"], "Satellite observation mismatch")
    if config in CASES:
        require(metrics == CASES[config], f"{config}: observed {metrics}, expected {CASES[config]}")
    if config == "CoastalOutage":
        require(scalars["gateway.app[0].expiredInQueue"] == 4 and
                scalars["gateway.app[0].satFailure"] == 1, "Unexpected outage loss mechanism")
    if config == "EmergencyCopies":
        require(scalars["source.app[0].acousticCopies"] == 4, "Replication mismatch")
    if config == "LowEnergy":
        require(energy["source"][-1][1] == 0, "No depletion")
    if config == "Feedback":
        require(metrics == (6, 6, 6, 0) and counts["ingress2"] == 6 and
                scalars["gateway.app[0].satSubmitted"] == 0, "Expected learned preference for UDP")
    used = sum(float(parameters[node + ".energyStorage.initialCapacity"].removesuffix("J"))
               - values[-1][1] for node, values in energy.items())
    # Reconstruct the configured constant-depth transect and sinusoidal heave.
    # Limit this convenience overlay to the fixed, verified case definitions.
    positions = {}
    if config in CASES or config == "Feedback" or reconstruct_positions:
        for node in NODES:
            def parameter(name, unit):
                return float(parameters[node + ".mobility." + name].removesuffix(unit))
            x, y, z = [parameter("initial" + axis, "m") for axis in "XYZ"]
            speed = heave = 0
            period = 1
            if node != "source":
                speed = parameter("speed", "mps") + parameter("surfaceCurrentX", "mps") * math.exp(
                    z / parameter("currentDecayDepth", "m"))
                heave = parameter("heaveAmplitude", "m")
                period = float(seconds(parameters[node + ".mobility.wavePeriod"]))
            positions[node] = [[t, x + speed*t, y, z + heave*math.sin(2*math.pi*t/period)]
                               for t in range(int(horizon)+1)]
    return dict(config=config, horizon=horizon, contacts=contacts, links=links, records=records, energy=energy,
                satellite=satellite, positions=positions, counts=metrics, radioJoules=round(used, 4))


def feedback(runs):
    """Fit the next run's delivery priors only from unambiguous matured attempts."""
    outcomes = {"udp": [], "sat": []}
    for run in runs:
        require(run["config"] in ("Observatory", "CoastalOutage"), "Use the two fixed training configurations")
        for r in run["records"]:
            times = [time for kind, time in r["events"] if kind == "egress0"]
            if len(times) != 1 or r["deadline"] > run["horizon"]:
                continue
            # Only these two profiles have disjoint, known UDP and SAT opportunities.
            path = "sat" if run["config"] == "CoastalOutage" or times[0] < 65 else "udp"
            outcomes[path].append(None if r["received"] is None else r["received"] - times[0])
    lines = ["[Config Feedback]", "extends = Observatory",
             '*.gateway.app[0].availability = "64s 240s"', '*.gateway.app[0].satAvailability = "64s 120s"',
             "*.gateway.app[0].exactRecordSelection = true",
             '*.gateway.app[0].bearerSelectionMode = "adaptive"',
             "*.gateway.app[0].terDeliveryProbability = 0",
             "*.gateway.app[0].terEstimatedDelay = 0s", "*.gateway.app[0].terAttemptEnergy = 0J"]
    for path, observations in outcomes.items():
        delivered = [value for value in observations if value is not None]
        require(delivered, f"No measured {path} delay")
        prefix = "*.gateway.app[0]." + path
        lines.extend([f"# {len(delivered)}/{len(observations)} observed. Beta(1,1) smoothing.",
                      f"{prefix}DeliveryProbability = {(len(delivered)+1)/(len(observations)+2):.9f}",
                      f"{prefix}EstimatedDelay = {sum(delivered)/len(delivered):.9f}s",
                      f"{prefix}AttemptEnergy = 1J"])
    return "\n".join(lines) + "\n"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    parser.add_argument("--mode", choices=("release", "debug"), default="release")
    parser.add_argument("--run", action="store_true", help="Run in a new output directory")
    parser.add_argument("--config", action="append", type=config_name, help="Analyze a subset of existing runs")
    args = parser.parse_args()
    directory = args.directory.resolve()
    require(not (args.run and args.config), "Use --config for analysis only")
    if args.run:
        directory.mkdir(parents=True, exist_ok=False)
    results = {}
    for config in args.config or [*CASES, "Feedback"]:
        if args.run:
            command = ["inet", "--" + args.mode, "-u", "Cmdenv", "-f", "observatory.ini"]
            if config == "Feedback":
                ini = directory / "feedback.ini"
                ini.write_text(feedback([results["Observatory"], results["CoastalOutage"]]))
                command.extend(["-f", str(ini)])
            command.extend(["-c", config, "-r", "0", f"--result-dir={directory}"])
            log = directory / (config + ".log")
            with log.open("w") as stream:
                status = subprocess.run(command, cwd=HERE, stdout=stream, stderr=subprocess.STDOUT)
            require(status.returncode == 0, f"{shlex.join(command)} failed, see {log}")
        run = read_results(directory, config)
        results[config] = run
        (directory / (config + ".json")).write_text(json.dumps(run, allow_nan=False))
        print(config, *run["counts"], run["radioJoules"], flush=True)
    if "Observatory" in results and "Observatory3d" in results:
        require(all(results["Observatory"][key] == results["Observatory3d"][key]
                    for key in ("records", "energy", "satellite")), "Visualization changed the observed trajectories")


if __name__ == "__main__":
    main()
