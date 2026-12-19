"""Paired acoustic access experiments for the static maritime capstone networks."""

import argparse
import json
import math
from decimal import Decimal
from pathlib import Path
import subprocess


ROOT = Path(__file__).resolve().parent
NS = 1_000_000_000


def choose_access(offered, unique, minimum_delivery):
    """Use a prior unscheduled probe. Do not select on the comparison seed."""
    if offered <= 0 or not 0 <= unique <= offered or not 0 <= minimum_delivery <= 1:
        raise ValueError("Invalid probe or delivery target")
    return "Reserved" if unique / offered < minimum_delivery else "Probe"


def simulate(folder, mode, config, seed, sources=None):
    folder.mkdir(parents=True, exist_ok=False)
    args = ["inet", "--" + mode, "-u", "Cmdenv", "-f", "access.ini", "-c", config,
            "-r", "0", f"--seed-set={seed}", f"--result-dir={folder}"]
    if sources == 1:
        args += ["--*.srcB.app[0].recordCount=0", "--*.srcC.app[0].recordCount=0"]
    with (folder / "simulation.log").open("w") as log:
        subprocess.run(args, cwd=ROOT, stdout=log, stderr=subprocess.STDOUT, check=True)
    values = {}
    with (folder / f"{config}-#0.sca").open() as stream:
        for line in stream:
            if line.startswith(("scalar ", "par ")):
                _, module, key, value = line.strip().split(maxsplit=3)
                values[module.partition(".")[2], key] = value
    generators = ["srcA", "srcB", "srcC"] if sources else ["deepAuv"]
    offered = sum(int(values[f"{name}.app[0]", "sourceSubmitted"]) for name in generators)
    unique = int(values["buoy.app[0]", "sinkUnique"])
    if offered != 3 * (sources or 1) or not 0 <= unique <= offered:
        raise ValueError(f"{config} has unexpected offer or sink counts")
    result = {"config": config, "seed": seed, "offered": offered, "unique": unique}
    if not sources:
        result.update(ranging_result(folder / f"{config}-#0.vec", values))
    return result


def radio_intervals(path, horizon_ns):
    """Recover half-open transmitting and receiving intervals in simulation ticks."""
    names, starts, intervals = {}, {}, {}
    with path.open() as stream:
        for line in stream:
            fields = line.split()
            if not fields:
                continue
            if fields[0] == "vector" and fields[3] in ("transmissionState:vector", "receptionState:vector"):
                _, number, radio, statistic, columns = fields
                if columns != "ETV":
                    raise ValueError("Expected event, time and value columns")
                names[number] = radio.partition(".")[2], statistic.startswith("transmission")
                intervals[names[number]] = []
            elif fields[0] in names:
                number, _, seconds, state = fields
                radio, tx = names[number]
                tick = int(Decimal(seconds) * NS)
                # IRadio enum values TRANSMITTING=2 and RECEIVING=3.
                if int(state) == (2 if tx else 3):
                    starts.setdefault(number, tick)
                elif number in starts:
                    intervals[radio, tx].append((starts.pop(number), tick))
    for number, tick in starts.items():
        intervals[names[number]].append((tick, horizon_ns))
    return intervals


def propagate(interval, sender, receiver, speed):
    delay = round(NS * math.dist(sender, receiver) / speed)
    return interval[0] + delay, interval[1] + delay


def clearance(a, b):
    """Positive for disjoint intervals, zero for touching, negative for overlap."""
    return max(a[0], b[0]) - min(a[1], b[1])


def ranging_result(path, values):
    speed = float(values["radioMedium.propagation", "propagationSpeed"].removesuffix("mps"))
    if "ConstantSpeedPropagation" not in values["radioMedium.propagation", "typename"]:
        raise ValueError("The arrival check requires constant propagation speed")
    intervals = radio_intervals(path, 64 * NS)
    for radio, tx in intervals:
        if not tx:
            continue
        if "radioMedium" not in values[radio, "radioMediumModule"]:
            raise ValueError("Data and ranging must share radioMedium")
        model = radio + ".transmitter.analogModel"
        if values[model, "centerFrequency"] != "11520Hz" or values[model, "bandwidth"] != "4160Hz":
            raise ValueError("Expected the same 11.52 kHz acoustic channel")
    anchors = [f"anchor{i}" for i in "ABCD"]
    nodes = anchors + ["relay", "deepAuv", "buoy"]
    xyz = {}
    for node in nodes:
        if "StationaryMobility" not in values[node + ".mobility", "typename"]:
            raise ValueError("The arrival check requires static positions")
        xyz[node] = [float(values[node + ".mobility", "initial" + axis].removesuffix("m")) for axis in "XYZ"]
    data = [(node, "relay" if node == "deepAuv" else "buoy", t) for node in ["deepAuv", "relay"]
            for t in intervals[node + ".wlan[0].radio", True]]
    data_matches = sum(propagate(pair, xyz[sender], xyz[receiver], speed)
                       in intervals[receiver + ".wlan[0].radio", False] for sender, receiver, pair in data)
    requests = intervals["relay.rangingRadio", True]
    if not requests:
        raise ValueError("No ranging opportunities")
    # Requests address A, B, C, D in cyclic order. Replies go to the relay.
    ranges = [("relay", anchors[i % 4], pair) for i, pair in enumerate(requests)]
    ranges += [(node, "relay", pair) for node in anchors for pair in intervals[node + ".radio", True]]
    observed = 0
    gaps = []
    for sender, receiver, pair in ranges:
        intended = propagate(pair, xyz[sender], xyz[receiver], speed)
        radio = "relay.rangingRadio" if receiver == "relay" else receiver + ".radio"
        if intended in intervals[radio, False]:
            observed += 1
        for other, other_receiver, frame in data:
            # Check both ends of each exchange, including the two radios on the relay.
            for at in (receiver, other_receiver):
                gaps.append(clearance(propagate(pair, xyz[sender], xyz[at], speed),
                                      propagate(frame, xyz[other], xyz[at], speed)))
    return {"rangingFrames": len(ranges), "matchedRxIntervals": observed, "dataFrames": len(data),
            "matchedDataRxIntervals": data_matches,
            "minimumGapNs": min(gaps, default=None)}


def run(root, mode, target, seed):
    report = {"minimumDelivery": target, "mode": mode, "workloads": []}
    for sources in (1, 3):
        case = root / f"{sources}-sources"
        probe = simulate(case / "pilot", mode, "Probe", seed, sources)
        choice = choose_access(probe["offered"], probe["unique"], target)
        alternate = "Probe" if choice == "Reserved" else "Reserved"
        selected = simulate(case / "selected", mode, choice, seed + 1, sources)
        control = simulate(case / "control", mode, alternate, seed + 1, sources)
        report["workloads"].append({"sources": sources, "pilot": probe, "selected": selected, "control": control})
    report["ranging"] = [simulate(root / name, mode, name, seed)
                         for name in ("RangingShared", "RangingOverlap", "RangingGuarded")]
    return report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path, help="new directory for runs and summary.json")
    parser.add_argument("--mode", choices=["debug", "release"], default="release")
    parser.add_argument("--target", type=float, default=0.9)
    parser.add_argument("--seed", type=int, default=0)
    args = parser.parse_args()
    if args.seed < 0 or not 0 <= args.target <= 1:
        parser.error("Use a nonnegative seed and a delivery target in [0,1]")
    root = args.output.resolve()
    root.mkdir(parents=True)
    report = run(root, args.mode, args.target, args.seed)
    result = json.dumps(report, indent=2)
    (root / "summary.json").write_text(result + "\n")
    print(result)
    shared, overlap, guarded = report["ranging"]
    if not (shared["dataFrames"] == 0 and overlap["minimumGapNs"] is not None and
            overlap["minimumGapNs"] < 0 and guarded["minimumGapNs"] is not None and
            guarded["minimumGapNs"] >= 100_000_000 and guarded["unique"] == 3 and
            guarded["dataFrames"] == guarded["matchedDataRxIntervals"] == 6 and
            guarded["rangingFrames"] == guarded["matchedRxIntervals"] == 12):
        raise SystemExit("Unexpected shared-medium result, inspect summary.json")


if __name__ == "__main__":
    main()
