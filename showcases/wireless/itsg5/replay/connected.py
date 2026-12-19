#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later
"""Build a self-contained replay from one or more ConnectedVehicle Cmdenv logs."""

import argparse
from collections import defaultdict, deque
import json
import math
from pathlib import Path
import re

from replay_icons import icon_url


def event(t, stage, label, module, *, fault=False, monitor=False):
    return dict(t=t, stage=stage, label=label, module=module, fault=fault, monitor=monitor)


def payload_key(data):
    # The counter can wrap. The first five bytes also identify when the sender
    # produced this snapshot, independently of the DENM's detection time.
    if data == "none":
        return None
    payload = bytes.fromhex(data)
    if len(payload) < 8:
        return None
    return payload[0], int.from_bytes(payload[1:5], "big")


def fault_history(path, run_id):
    """Read the platform's run-0 OMNeT++ text vectors and fixed link settings."""
    identifiers = {}
    settings = {}
    changes = []
    matched = False
    with path.open() as stream:
        for line in stream:
            if line.startswith("run "):
                if matched or line.split()[1] != run_id:
                    raise ValueError(f"{path} and Cmdenv log have different run IDs")
                matched = True
            elif line.startswith(("attr ", "config ")):
                _, key, value = line.rstrip("\n").split(" ", 2)
                settings.setdefault(key, value)
            elif " branchStateChanged:vector " in line and line.startswith("vector "):
                _, number, module, _, columns = line.split()
                if columns not in ("ETV", "TV"):
                    raise ValueError(f"{path} unsupported branch vector columns {columns}")
                identifiers[number] = module.split(".", 1)[1]
            elif identifiers and line.partition("\t")[0] in identifiers:
                number, *_, seconds, value = line.split()
                branch, enabled = divmod(int(value), 2)
                label = f"{identifiers[number]} · branch {branch} " + ("enabled" if enabled else "isolated")
                changes.append([float(seconds) * 1000, label])
    if not matched or settings.get("seedset") != "0" or settings.get("*.sumoManager.sumoSeed") != "42":
        raise ValueError(f"{path} needs the platform seed set 0 and SUMO seed 42")
    for key, value in settings.items():
        match = re.fullmatch(r"\*\.(downlink\[\d+\])\.failed", key)
        if match and value == "true":
            changes.append([0, f"{match[1]} · Ethernet link disabled in configuration"])
    return sorted(changes)


def parse(path, vectors=None):
    tracks = defaultdict(list)
    generated, submissions, snapshots = {}, {}, {}
    observations = defaultdict(list)
    warnings = []
    accepted = {}
    controls, requests, pending = [], [], deque()
    name = None
    run_id = None
    complete = False
    last_time = 0

    with path.open() as stream:
        for i, line in enumerate(stream, 1):
            if line.startswith("Preparing for running configuration "):
                if name is not None or not line.rstrip().endswith("run #0..."):
                    raise ValueError(f"{path} needs a single recording of run 0")
                name = line.split()[4].rstrip(",")
            if line.startswith("Assigned runID="):
                run_id = line.partition("=")[2].strip()
            if line.startswith("<!> Simulation time limit reached"):
                complete = True
            parts = line.rstrip().split("|", 2)
            if len(parts) != 3 or "." not in parts[1]:
                continue
            stamp, full_path, message = (part.strip() for part in parts)
            module = full_path.split(".", 1)[1]
            vehicle = module.split(".", 1)[0]
            t = round(float(stamp) * 1000, 9)
            if not math.isfinite(t) or t < last_time:
                raise ValueError(f"{path}:{i} invalid time {stamp}")
            last_time = t
            words = message.split()
            if message.startswith("SUMO sample "):
                tracks[words[2]].append([t, float(words[3]), float(words[6])])
            elif message.startswith("SUMO requested speed rear "):
                pending.append((t, words[4], words[5].removeprefix("owner=")))
            elif message.startswith(("SUMO set speed rear ", "SUMO released speed rear")):
                target = "Release" if words[1] == "released" else words[4] + " m/s"
                controls.append([t, target])
                if pending:
                    requested, value, owner = pending.popleft()
                    if requested >= t or float(value) != (-1 if words[1] == "released" else float(words[4])):
                        raise ValueError(f"{path}:{i} SUMO submission disagrees with queued speed request")
                    requests.append((requested, owner, t, target, module))
            elif message.startswith("SUMO discarded speed request for rear") and pending:
                pending.popleft()
            elif message.startswith(("Generated CAM ", "Received CAM ")):
                tree = words[2]
                if words[0] == "Generated" and tracks[vehicle]:
                    # At generation the station samples the last committed SUMO position.
                    generated[tree] = (vehicle, t, tracks[vehicle][-1][1])
                elif words[0] == "Received" and vehicle == "rear" and tree in generated:
                    sender, origin, x = generated[tree]
                    observations[sender].append([t, origin, x])
            elif message.startswith(("Submitted DENM ", "Accepted DENM ", "Ignoring DENM ")):
                fields = dict(re.findall(r"(\w+)=([^\s,]+)", message))
                tree = fields.get("treeId")
                action = fields.get("action")
                if tree is None or action is None:
                    raise ValueError(f"{path}:{i} missing DENM tree or action")
                if words[0] == "Submitted":
                    trace = dict(action=action, sent=t, origin=vehicle, tree=tree, deliveries=[],
                                 cancel="cancellation" in message,
                                 events=[event(t, "ITS-G5", f"DENM sent · {action}", module)])
                    submissions[tree] = trace
                    warnings.append(trace)
                elif tree in submissions:
                    trace = submissions[tree]
                    if action != trace["action"]:
                        raise ValueError(f"{path}:{i} inconsistent action for DENM tree {tree}")
                    if words[0] == "Accepted":
                        trace["deliveries"].append([t, vehicle])
                        trace["events"].append(event(t, "ITS-G5", f"Accepted by {vehicle}", module))
                    # Only the rear station feeds this run's onboard brake path.
                    if vehicle != "rear":
                        continue
                    if words[0] == "Ignoring":
                        label = "Unknown cancellation" if "unknown action" in message else "Ignored by rear"
                        trace["events"].append(event(t, "ITS-G5", label, module, fault=True))
                        continue
                    trace["received"] = t
                    accepted[action] = trace
            elif message.startswith(("BrakeCommand ", "BrakeActuation ", "BrakeRelease ",
                                     "Gateway event=", "Ethernet monitor ", "ECU event=",
                                     "Platform CAN ", "Platform Ethernet ")):
                fields = dict(re.findall(r"(\w+)=([^\s,]+)", message))
                kind = words[0]
                if kind in ("BrakeCommand", "BrakeActuation", "BrakeRelease"):
                    key = int(fields["serial"]), int(fields["generationMs"])
                else:
                    if kind == "ECU" and fields["kind"] != "foreground":
                        continue
                    if kind == "Gateway" and int(fields["canId"]) != 256:
                        continue
                    key = payload_key(fields.get("payload", fields.get("data", "")))
                if kind == "BrakeCommand":
                    action = fields["action"]
                    if key in snapshots:
                        raise ValueError(f"{path}:{i} duplicate command identity {key}")
                    trace = accepted.get(action)
                    if trace is None or "serial" in trace or trace["received"] != t:
                        # Some snapshots originate on a local timer without a new radio frame.
                        trace = dict(action=action, sent=t, origin="Local", cancel=fields["cancel"] == "1", events=[])
                        warnings.append(trace)
                    snapshots[key] = trace
                    trace.update(serial=key[0], generation=key[1], expires=int(fields["expiresMs"]))
                    trace["events"].append(event(t, "CAN", f"Command {key[0]} · {fields['deceleration']} m/s²", module))
                elif key in snapshots:
                    trace = snapshots[key]
                    events = trace["events"]
                    if kind == "ECU":
                        state = fields["event"]
                        label = "deadline missed" if state == "miss" else state
                        events.append(event(t, "ECU", f"Job {fields['job']} · {label}", module,
                                            fault=state in ("drop", "abort", "miss")))
                    elif kind == "Gateway":
                        state = fields["event"]
                        label = {"ingress": "CAN 0x100 received", "forward": "Forward",
                                 "outage": "Dropped · outage", "overflow": "Dropped · full",
                                 "rejected": "Rejected"}[state]
                        if state == "forward" and fields["slot"] != "0":
                            label += f" · {fields['channels']} slot {fields['slot']}"
                        events.append(event(t, "Gateway", label, module,
                                            fault=state in ("outage", "overflow", "rejected")))
                        trace["bytes"] = fields["payload"]
                    elif kind == "Platform":
                        label = "CAN received" if words[1] == "CAN" else f"Queued on downlink {fields['port']}"
                        events.append(event(t, words[1], label, module))
                        trace["bytes"] = fields["payload"]
                    elif kind == "Ethernet":
                        events.append(event(t, "Ethernet", "Payload verified", module, monitor=True))
                    elif kind == "BrakeActuation":
                        disposition = fields["disposition"]
                        route = fields["path"]
                        if route == "FlexRay":
                            events.append(event(t, route, f"{fields['channel']} slot {fields['slot']}", module))
                        elif route == "Ethernet":
                            events.append(event(t, route, "Delivered to sink", module))
                        events.append(event(t, "Actuator", disposition.capitalize(), module,
                                            fault=disposition in ("expired", "future", "stale")))
                        if disposition in ("apply", "update", "cancel"):
                            trace["applied"] = t
                    elif kind == "BrakeRelease":
                        reason = fields["reason"]
                        events.append(event(t, "Actuator", "Released · " + reason, module,
                                            fault=reason in ("stop", "crash")))
    if not name or not complete or (not warnings and name != "NoWarning") or any(
            not tracks.get(car) for car in ("front", "middle", "rear")):
        raise ValueError(f"{path} needs one complete run with DENM and front, middle and rear SUMO samples")
    if any("received" in trace for trace in warnings) and not snapshots:
        raise ValueError(f"{path} contains accepted DENMs without command logging. Check multiEvent and log levels")
    # Links to SUMO use the actual speed owner, including a request generated
    # during the same synchronous call as the actuator log. Other requests
    # still appear in the raw target history but are not assigned to a command.
    owners = defaultdict(list)
    for trace in snapshots.values():
        for item in trace["events"]:
            if item["stage"] == "Actuator" and (not item["fault"] or item["label"].startswith("Released")):
                owners[item["module"]].append((item["t"], trace))
    for requested, owner, t, target, module in requests:
        matches = owners.get(owner.partition(".")[2], [])
        prior = [(t, trace) for t, trace in matches if t <= requested]
        if prior:
            trace = max(prior, key=lambda pair: pair[0])[1]
            if "submitted" not in trace:
                trace["submitted"] = t
                trace["batch"] = []
                trace["events"].append(event(requested, "Actuator", "Requested · " + target, "rear.mobility"))
                trace["events"].append(event(t, "SUMO", "Submitted · " + target, module))
            if t == trace["submitted"]:
                trace["batch"].append(target)
    for trace in warnings:
        if any(e["module"] == "outputStage" for e in trace["events"]):
            arrival = next((e for e in trace["events"] if e["module"] == "inputStage"), None)
            if arrival:
                trace["events"].append(event(arrival["t"], "Uplink", "Sent to Ethernet uplink", "inputStage"))
        if "submitted" in trace:
            batch = trace.pop("batch")
            if len(batch) > 1:
                trace["events"][-1]["label"] = f"Submitted {len(batch)} targets · {batch[0]} → {batch[-1]}"
            for a, b in zip(tracks["rear"], tracks["rear"][1:]):
                if trace["submitted"] == a[0]:
                    label = f"Next sample · {b[2]:g} m/s (Δ {b[2] - a[2]:+.3f})"
                    trace["events"].append(event(b[0], "Motion", label, "sumoManager"))
                    break
        trace["events"].sort(key=lambda item: item["t"])
        faults = [e for e in trace["events"] if e["fault"]]
        if faults:
            trace["status"] = faults[0]["label"] + (" · actuator reached" if "applied" in trace else "")
        elif "applied" in trace:
            trace["status"] = "Actuator reached"
        elif "serial" in trace:
            trace["status"] = "No actuator observation"
        elif "received" in trace:
            trace["status"] = "No command observed"
        else:
            trace["status"] = "No rear acceptance"
    faults = fault_history(vectors / f"{name}-#0.vec", run_id) if vectors else []
    return dict(name=name, source=path.name, tracks=tracks, warnings=warnings, faults=faults,
                observations=observations, targets=controls, end=tracks["rear"][-1][0])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--vectors", type=Path, help="Platform result directory for recorded branch and link faults")
    parser.add_argument("output", type=Path, help="Destination .html file")
    parser.add_argument("logs", nargs="+", type=Path, help="One Cmdenv log per condition")
    args = parser.parse_args()
    try:
        runs = [parse(path, args.vectors) for path in args.logs]
    except (OSError, ValueError, IndexError, KeyError) as error:
        parser.error(str(error))
    if not any(run["warnings"] for run in runs):
        parser.error("Include at least one run with a warning")
    if len({r["name"] for r in runs}) < len(runs):
        parser.error("Choose different configurations for comparison")
    if any(run["tracks"][car][0] != runs[0]["tracks"][car][0]
           for run in runs for car in ("front", "middle", "rear")):
        parser.error("Runs differ at the first SUMO sample")
    if args.output.suffix.lower() != ".html":
        parser.error("Output must be an .html file")
    data = json.dumps(runs, separators=(",", ":"), allow_nan=False).replace("<", "\\u003c")
    template = Path(__file__).with_name("connected.html.in").read_text(encoding="utf-8")
    template = template.replace("@EXCHANGES@", Path(__file__).with_name("exchanges.js").read_text())
    page = template.replace("@VEHICLE@", icon_url("vehicle_l")).replace("@RUN_DATA@", data)
    args.output.write_text(page, encoding="utf-8")
    for run in runs:
        for trace in run["warnings"]:
            print(run["name"], trace["action"], trace.get("serial", "—"), trace["status"],
                  "·", len(trace["events"]), "events")


if __name__ == "__main__":
    main()
