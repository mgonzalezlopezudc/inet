#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Run matched ITS-G5 and gateway scenarios and build a self-contained replay."""

import argparse
import csv
import hashlib
import json
import math
from pathlib import Path
import re
import shlex
import shutil
import subprocess
import xml.etree.ElementTree as ET
from collections import defaultdict

from replay_icons import icon_url

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[3]
HIGHWAY = ["ReplayHighway", "ReplayControl"]
GATEWAY = ["ReplayGateway", "ReplayOutage"]
HIGHWAY_NAMES = ["mapemReceived", "spatemReceived", "hazardReactionTriggered", "hazardReactionCleared"]
GATEWAY_NAMES = ["packetSent", "gatewayIngressDelay", "gatewayOutageDropped", "payloadVerified", "receivedOnA"]


def require(condition, message):
    if not condition:
        raise ValueError(message)


def record(directory):
    library = ROOT / "src/libINET_dbg.so"
    stamp = library.stat()
    runner = Path(shutil.which("opp_run_dbg")).resolve()
    metadata = {
        "revision": subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=ROOT, text=True).strip(),
        "dirty": bool(subprocess.check_output(["git", "status", "--porcelain"], cwd=ROOT)),
        "library": str(library),
        "runner": str(runner),
        "commands": [],
    }
    with library.open("rb") as stream:
        metadata["sha256"] = hashlib.file_digest(stream, "sha256").hexdigest()
    for config in HIGHWAY + GATEWAY:
        ini = "highway.ini" if config in HIGHWAY else "gateway.ini"
        command = [str(ROOT / "bin/inet"), "--debug", "-u", "Cmdenv", "-f", ini, "-c", config,
                   "-r", "0", f"--result-dir={directory}"]
        if config in HIGHWAY:
            # SUMO resolves detector output relative to the additional file.
            # Keep each run's inputs and detector output outside the checkout.
            inputs = directory / config
            inputs.mkdir(exist_ok=True)
            for name in ("highway.sumocfg", "highway.net.xml", "highway.rou.xml", "highway.det.xml"):
                shutil.copyfile(HERE.parent / "highway" / name, inputs / name)
            command.append(f'--*.sumoManager.sumoConfiguration="{inputs / "highway.sumocfg"}"')
        log = directory / f"{config}.log"
        print(f"Running {config} -> {log}", flush=True)
        with log.open("w") as stream:
            result = subprocess.run(command, cwd=HERE, stdout=stream, stderr=subprocess.STDOUT)
        require(result.returncode == 0, f"{config} failed, see {log}")
        require(library.stat().st_mtime_ns == stamp.st_mtime_ns and library.stat().st_ino == stamp.st_ino,
                "INET library changed during the comparison. Run again with a stable build.")
        metadata["commands"].append(command)
    (directory / "recording.json").write_text(json.dumps(metadata, indent=2))


def vectors(directory, config):
    names = HIGHWAY_NAMES if config in HIGHWAY else GATEWAY_NAMES
    pattern = "type =~ vector AND (" + " OR ".join(f'name =~ "{name}:vector*"' for name in names) + ")"
    source = directory / f"{config}-#0.vec"
    output = directory / f"{config}.csv"
    subprocess.run(["opp_scavetool", "export", "-F", "CSV-R", "-f", pattern, "-o", output, source], check=True)
    attributes, settings, series = {}, {}, {}
    with output.open() as stream:
        for row in csv.DictReader(stream):
            if row["type"] == "runattr":
                attributes[row["attrname"]] = row["attrvalue"]
            if row["type"] == "config":
                settings.setdefault(row["attrname"], row["attrvalue"])
            if row["type"] != "vector":
                continue
            key = row["module"].split(".", 1)[1], row["name"].split(":")[0]
            require(key not in series, f"Duplicate vector {key}")
            samples = list(zip(map(float, row["vectime"].split()), map(float, row["vecvalue"].split()), strict=True))
            require(all(math.isfinite(t) and math.isfinite(v) for t, v in samples)
                    and all(a[0] <= b[0] for a, b in zip(samples, samples[1:])), f"Invalid vector {key}")
            series[key] = samples
    require(series and attributes["configname"] == config and attributes["runnumber"] == attributes["seedset"] == "0",
            f"Missing or mismatched run {config}")
    require(settings.get("warmup-period", "0s") == "0s", "Unexpected warm-up")
    if config in HIGHWAY:
        require(settings["*.sumoManager.sumoSeed"] == "42" and settings["sim-time-limit"] == "16s",
                "Unexpected SUMO configuration")
    else:
        require(settings["sim-time-limit"] == "240ms", "Unexpected gateway duration")
    return series


def highway(directory, config):
    series = vectors(directory, config)
    names, tracks, equipped = {}, defaultdict(list), []
    events, generated, cams, meter = [], {}, defaultdict(list), []
    warnings = {}
    with (directory / f"{config}.log").open() as stream:
        for line in stream:
            fields = line.rstrip().split("|", 2)
            if len(fields) != 3 or not fields[1].startswith("ItsG5Highway."):
                continue
            t, path, message = fields
            t = float(t)
            node = path.split(".")[1]
            who = names.get(node, node)
            words = message.split()
            if message.startswith("SUMO sample "):
                tracks[words[2]].append([t, *map(float, words[3:7])])
            elif message.startswith("SUMO created host "):
                # SumoNodeManager appends a vector entry per creation and never reuses indices.
                names[f"vehicle[{len(equipped)}]"] = words[3]
                equipped.append(words[3])
            elif message.startswith("SUMO signal "):
                meter.append([t, words[3]])
            elif message.startswith("SUMO set speed "):
                events.append([t, words[3], "SUMO target", f"{words[4]} m/s"])
            elif message.startswith("SUMO released speed "):
                events.append([t, words[3], "SUMO release", ""])
            elif message.startswith("Generated CAM "):
                generated[words[2]] = (t, who)
            elif message.startswith("Received CAM "):
                origin, sender = generated[words[2]]
                cams[who].append([t, sender, origin])
            elif message.startswith(("Sending GeoBroadcast ", "Forwarding GeoBroadcast ")):
                sequence = re.search(r"sequenceNumber=(\d+)", message).group(1)
                events.append([t, who, words[0], f"GeoBroadcast #{sequence}"])
            elif message.startswith(("Accepted DENM ", "Submitted DENM ", "Expired received DENM ")):
                action = re.search(r"action=(\d+/\d+)", message).group(1)
                events.append([t, who, words[0], action])
                if words[0] != "Expired":
                    # A repeated warning keeps its action ID but has a new packet tree.
                    tree = re.search(r"treeId=(\d+)", message).group(1)
                    if words[0] == "Submitted":
                        warnings[tree] = dict(tree=tree, sent=t, origin=who, action=action, deliveries=[])
                    else:
                        require(tree in warnings and warnings[tree]["action"] == action,
                                f"Unmatched DENM reception for tree {tree}")
                        warnings[tree]["deliveries"].append([t, who])
    require(tracks and equipped and events and generated and cams and meter[-1][0] == 16,
            f"Missing highway observations in {config}")
    infrastructure = {}
    for node, who in names.items():
        infrastructure[who] = {}
        for service in ("mapem", "spatem"):
            infrastructure[who][service] = [t for t, v in series[node + "." + service, service + "Received"]]
        for statistic, label in (("hazardReactionTriggered", "Reaction"), ("hazardReactionCleared", "Cleared")):
            for t, value in series[node + ".hazardResponse", statistic]:
                events.append([t, who, label, f"{value:g} m/s" if label == "Reaction" else ""])
    events.sort(key=lambda event: event[0])
    return dict(tracks=tracks, equipped=equipped, events=events, cams=cams, meter=meter,
                infrastructure=infrastructure, generated=len(generated), warnings=list(warnings.values()))


def gateway(directory, config):
    data = vectors(directory, config)
    traces = {
        "CAN source": [t for t, v in data["source.app[0]", "packetSent"]],
        "Gateway admission": [t for t, v in data["gateway.host", "gatewayIngressDelay"]],
        "Gateway drop": [t for t, v in data["gateway.host", "gatewayOutageDropped"]],
        "Ethernet verified": [t for t, v in data["receiver.sink", "payloadVerified"]],
        "FlexRay A · slot 3": [t for t, slot in data["peer[0].host", "receivedOnA"] if slot == 3],
    }
    require(len(traces["CAN source"]) == 10 and traces["FlexRay A · slot 3"] and
            len(traces["Gateway admission"]) == len(traces["Ethernet verified"]) > 0 and
            len(traces["Gateway admission"]) + len(traces["Gateway drop"]) == 10,
            f"Missing gateway events in {config}")
    return traces


def report(output, metadata, enabled, control, buses):
    lines = ["# Highway and gateway observations", "",
             "One deterministic run per condition, run 0, seed set 0, no warm-up. "
             "Events and vehicles within a run are dependent. No confidence interval is estimated.", "",
             "## Highway", "",
             "Both 16 s runs use ITS-G5 profile 1 and embedded SUMO seed 42. The control disables speed response. "
             "CAM counts include both roadside and vehicle stations. A delivery is one accepted receiver event.", "",
             "| Condition | CAMs generated | CAM deliveries | DENM submissions | DENM acceptances | Reactions |",
             "|---|---:|---:|---:|---:|---:|"]
    for config, run in zip(HIGHWAY, (enabled, control)):
        counts = [sum(event[2] == kind for event in run["events"]) for kind in ("Submitted", "Accepted", "Reaction")]
        lines.append(f"| {config} | {run['generated']} | {sum(map(len, run['cams'].values()))} | "
                     f"{counts[0]} | {counts[1]} | {counts[2]} |")
    lines.extend(["", "Speed comparison at the same SUMO step, 10 s, for every reacting vehicle. "
                  "An unavailable sample is marked as a gap.", "",
                  "| Vehicle | First reaction (s) | Enabled (m/s) | Control (m/s) |", "|---|---:|---:|---:|"])
    reactions = {}
    for t, who, label, _ in enabled["events"]:
        if label == "Reaction":
            reactions.setdefault(who, t)
    require(reactions and not any(e[2] == "Reaction" for e in control["events"]), "No matched response control")
    for who, t in reactions.items():
        speeds = [next((f"{p[4]:.3f}" for p in run["tracks"].get(who, []) if p[0] == 10), "gap")
                  for run in (enabled, control)]
        lines.append(f"| {who} | {t:.6f} | {speeds[0]} | {speeds[1]} |")
    lines.extend(["", "## Separate gateway simulations", "",
                  "The two 240 ms simulations share the same CAN source schedule. The outage drops gateway inputs "
                  "from 75 ms inclusive until 105 ms exclusive. FlexRay counts are peer 0 observations of slot 3 "
                  "and do not establish payload identity.", "",
                  "| Condition | CAN sends | Admissions | Drops | Ethernet verified | FlexRay slot observations |",
                  "|---|---:|---:|---:|---:|---:|"])
    for config, bus in zip(GATEWAY, buses):
        lines.append(f"| {config} | " + " | ".join(str(len(v)) for v in bus.values()) + " |")
    lines.extend(["", "## Reproduction", "",
                  "Run from showcases/wireless/itsg5/replay using the debug build. Each command below returned 0. "
                  "The .log files contain the SUMO and ITS observations. The corresponding -#0.vec files provide "
                  "MAPEM, SPATEM, reaction and gateway event times via opp_scavetool CSV-R export.", "",
                  f"Revision {metadata['revision']}, local changes present = {metadata['dirty']}.",
                  f"Runner {metadata['runner']}. Library {metadata['library']}. SHA-256 {metadata['sha256']}.", "",
                  "```sh", *(shlex.join(command) for command in metadata["commands"]), "```", ""])
    (output / "benchmark.md").write_text("\n".join(lines))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path, help="result directory for logs, vectors, HTML and report")
    parser.add_argument("--reuse", action="store_true", help="regenerate from completed recordings")
    args = parser.parse_args()
    directory = args.directory.resolve()
    directory.mkdir(parents=True, exist_ok=True)
    if not args.reuse:
        require(not (directory / "recording.json").exists(), "Choose a new directory or use --reuse")
        record(directory)
    metadata = json.loads((directory / "recording.json").read_text())
    enabled, control = [highway(directory, config) for config in HIGHWAY]
    buses = [gateway(directory, config) for config in GATEWAY]
    require(buses[0]["CAN source"] == buses[1]["CAN source"], "Unmatched CAN source times")
    report(directory, metadata, enabled, control, buses)
    lanes = [[list(map(float, point.split(",")[:2])) for point in lane.get("shape").split()]
             for lane in ET.parse(directory / HIGHWAY[0] / "highway.net.xml").iter("lane")]
    data = dict(**enabled, control=control["tracks"], buses=buses, lanes=lanes,
                revision=metadata["revision"][:10], dirty=metadata["dirty"])
    encoded = json.dumps(data, separators=(",", ":"), allow_nan=False).replace("<", "\\u003c")
    template = (HERE / "replay.html.in").read_text()
    template = template.replace("@EXCHANGES@", (HERE / "exchanges.js").read_text())
    template = template.replace("@VEHICLE@", icon_url("vehicle_s")).replace("@ROADSIDE@", icon_url("roadside"))
    page = template.replace("@RUN_DATA@", encoded)
    (directory / "replay.html").write_text(page)
    print(f"Open {directory / 'replay.html'} and {directory / 'benchmark.md'}")


if __name__ == "__main__":
    main()
