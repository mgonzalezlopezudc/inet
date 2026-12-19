# SPDX-License-Identifier: LGPL-3.0-or-later
"""Matched stopping trials with CAN load, CPU contention and receiver outage."""

import argparse
from concurrent.futures import ThreadPoolExecutor
import csv
from itertools import product
from pathlib import Path
import re
import subprocess
import xml.etree.ElementTree as ET

from check import HERE, LAYOUTS

EVENTS = (*range(800, 810), 808.4, 808.5)
CASES = list(product(LAYOUTS, EVENTS, (False, True), (False, True), (False, True)))


def configure(folder, case):
    layout, event, load, blocked, loss = case
    folder.mkdir(parents=True, exist_ok=True)
    source = HERE.parent / "connected" / "cars.sumocfg"
    config = ET.parse(source)
    for entry in config.findall("input/*"):
        entry.set("value", str((source.parent / entry.get("value")).resolve()))
    config.find("time/step-length").set("value", "0.01")
    output = ET.SubElement(config.getroot(), "output")
    ET.SubElement(output, "collision-output", value=str(folder / "collisions.xml"))
    config.write(folder / "cars.sumocfg")
    prefix = "*.onboard" if layout == "Domain" else "*"
    traffic = f"""
{prefix}.hasBackgroundTraffic = true
{prefix}.background.numApps = 1
{prefix}.background.app[0].canId = 0x500
{prefix}.background.app[0].sendCount = 50
{prefix}.background.app[0].startTime = 798ms
{prefix}.background.app[0].sendInterval = 253.333us
""" if load else ""
    (folder / "trial.ini").write_text(f"""[Config Trial]
extends = {layout}
sim-time-limit = 5s
*.sumoManager.sumoConfiguration = absFilePath("cars.sumocfg")
*.middle.brakeSource = true
*.middle.brake.broadcast = false
**.brake.brakeTime = {event}ms
**.brake.duration = 6s
**.ecu.period = 10ms
**.ecu.startTime = 806ms
**.ecu.backgroundExecutionTime = 6ms
**.ecu.preemptive = {str(not blocked).lower()}
**.vector-recording = false
{traffic}
{"*.rear.wlan.radio.receiver.sensitivity = 0dBm" if loss else ""}
""")


def simulate(folder, case):
    configure(folder, case)
    with (folder / "trial.log").open("w") as log:
        subprocess.run(["inet", "--release", "-u", "Cmdenv", "-f", "omnetpp.ini",
                        "-f", folder / "trial.ini", "-c", "Trial", "-r", "0",
                        f"--result-dir={folder}"], cwd=HERE, stdout=log, stderr=subprocess.STDOUT, check=True)


def run(folder, jobs):
    def trial(index):
        simulate(folder / str(index), CASES[index])
        print("Completed", index, CASES[index], flush=True)

    folder.mkdir(parents=True, exist_ok=False)
    with ThreadPoolExecutor(jobs) as pool:
        list(pool.map(trial, range(len(CASES))))


def measure(folder, case):
    layout, event, load, blocked, loss = case
    log = (folder / "trial.log").read_text()
    sca = (folder / "Trial-#0.sca").read_text()

    def check(condition, message):
        if not condition:
            raise ValueError(f"{folder} {case}: {message}")

    run_id = sca.splitlines()[1].removeprefix("run ")
    check(f"Assigned runID={run_id}\n" in log and "Simulation time limit reached -- at t=5s," in log
          and log.strip().endswith("End."), "incomplete run or mismatched scalar file")
    check("attr seedset 0\n" in sca and "par VehiclePlatform.sumoManager sumoSeed 42\n" in sca, "seeds")
    domain = layout == "Domain"
    ecu = "onboard.gateway.ecu" if domain else "ecu"
    bus = "onboard.bus" if domain else "bus"
    values = {(module, name): value for module, name, value in
              re.findall(r"^(?:scalar|par) VehiclePlatform\.(\S+) (\S+) (.+)$", sca, re.M)}
    # Background jobs finish at 812, 822, ..., 4992 ms. The final job
    # released at 4996 ms is still running at the simulation limit.
    expected = {"preemptive": str(not blocked).lower(), "startTime": "0.806s", "period": "0.01s",
                "backgroundExecutionTime": "0.006s", "executionTime": "0.001s", "deadline": "0.002s",
                "ecuDropped:count": "0", "ecuCompleted:count": str(419 + int(not loss))}
    check(all(values.get((ecu, key)) == value for key, value in expected.items()), "ECU scheduling")
    if load:
        sender = "onboard.background.app[0]" if domain else "background.app[0]"
        traffic = {"canId": "1280", "sendCount": "50", "startTime": "0.798s", "sendInterval": "0.000253333s"}
        check(all(values.get((sender, key)) == value for key, value in traffic.items()), "burst configuration")
    check(values["rear.wlan.radio.receiver", "sensitivity"] == ("0dBm" if loss else "-85dBm"), "receiver")
    for source in ("middle.brake", "front.brake"):
        check(abs(float(values[source, "brakeTime"].removesuffix("s")) * 1000 - event) < 1e-8
              and values[source, "duration"] == "6s", "incident time or duration")
    busy = round(float(values[bus, "canBusNominalTime:sum"]) * 1e6)
    # The timestamp changes bit stuffing in the brake payload.
    command_us = busy - 11400 * load
    check(command_us in ((0,) if loss else (240, 242, 244)), "CAN transmission time")
    check(f"par VehiclePlatform zonal {str(layout == 'Zonal').lower()}\n" in sca, "layout")
    check(log.count("|VehiclePlatform.front.denm|Submitted DENM") == 1 and
          log.count("|VehiclePlatform.middle.denm|Accepted DENM") == 1 and
          log.count("|VehiclePlatform.rear.denm|Accepted DENM") == 1 - loss, "warning delivery")

    events = [line.split("|", 2) for line in log.splitlines() if line.count("|") == 2]

    def times(pattern):
        matcher = re.compile(pattern)
        return [float(t) * 1000 for t, _, msg in events if matcher.match(msg)]

    command = times("BrakeCommand ")
    release = times(r"ECU event=release job=\d+ kind=foreground")
    apply = times("BrakeActuation .*disposition=apply")
    check(len(command) == len(release) == len(apply) == 1 - loss, "command path")
    check(times("SUMO set speed front 0$") == times("SUMO set speed middle 0$") == [810], "leader timing")
    if not loss:
        path = dict(Distributed="CAN", Domain="FlexRay", Zonal="Ethernet")[layout]
        check(event < command[0] < release[0] < apply[0] and f"disposition=apply path={path}" in log, "actuator")
        latency = float(values[ecu, "ecuLatency:mean"]) * 1000
        expected_latency = 1 + max(0, 812 - release[0]) if blocked and release[0] >= 806 else 1
        check(abs(latency - expected_latency) < 1e-6 and
              int(values[ecu, "ecuDeadlineMissed:count"]) == int(latency > 2), "CPU response")

    tracks = {car: {} for car in ("front", "middle", "rear")}
    for t, _, msg in events:
        if msg.startswith("SUMO sample "):
            _, _, car, x, _, _, speed, _ = msg.split()
            tick = round(float(t) * 1000)
            check(tick not in tracks[car], "duplicate trajectory sample")
            tracks[car][tick] = float(x), float(speed)
    for track in tracks.values():
        check(list(track) == list(range(10, 5001, 10)), "incomplete trajectory")
    middle, rear = tracks["middle"], tracks["rear"]
    check(rear[800] == (31.85, 15) and rear[810] == (32, 15) and middle[810] == (82, 15), "initial motion")
    start = rear[800][0] + (event - 800) * 0.015
    slower = next(t for t, (_, v) in rear.items() if v < 15)
    stop = next((t for t, (_, v) in rear.items() if v == 0), None)
    if not loss:
        check(slower == (int(apply[0] // 10) + 2) * 10, "first speed change")
    collisions = ET.parse(folder / "collisions.xml").getroot()
    check(collisions.tag == "collisions", "missing collision report")
    return dict(layout=layout, incident_ms=event, can_burst=int(load), nonpreemptive=int(blocked),
                outage=int(loss), bus_busy_us=busy, ecu_miss=int(values[ecu, "ecuDeadlineMissed:count"]),
                ecu_latency_ms=None if loss else round(latency, 6),
                actuator_ms=None if loss else round(apply[0], 6), first_slower_ms=slower, stop_ms=stop,
                stop_distance_m=None if stop is None else round(rear[stop][0] - start, 4),
                travel_to_5s_m=round(rear[5000][0] - start, 4), speed_at_5s_mps=rear[5000][1],
                min_clearance_m=round(min(middle[t][0] - rear[t][0] - 5 for t in rear if t >= event), 4),
                collisions=len(collisions.findall("collision")))


def plot(rows, path):
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    from matplotlib.colors import ListedColormap

    events = sorted(EVENTS)
    treatments = list(product(LAYOUTS, (0, 1), (0, 1)))
    data = {(r["layout"], r["can_burst"], r["nonpreemptive"], r["incident_ms"]): r
            for r in rows if not r["outage"]}
    fig, (a, b) = plt.subplots(1, 2, figsize=(12, 5.4), gridspec_kw={"width_ratios": [1.65, 1]})
    fig.subplots_adjust(left=.18, right=.97, top=.82, bottom=.22, wspace=.28)
    fig.suptitle("Rear braking across 288 matched trials", fontsize=16, weight="bold", y=.98)
    delta = [[round(100 * (data[(*key, t)]["travel_to_5s_m"] -
                           data[("Distributed", 0, 0, t)]["travel_to_5s_m"]), 2) for t in events]
             for key in treatments]
    a.imshow(delta, cmap=ListedColormap(["#e3eff4", "#bf4a1f"]), aspect="auto", vmin=0, vmax=15)
    for i, row in enumerate(delta):
        for j, value in enumerate(row):
            a.text(j, i, f"{value:g}", ha="center", va="center", fontsize=9,
                   color="white" if value >= 7.5 else "#1a4255")
    for y in (3.5, 7.5):
        a.axhline(y, color="white", lw=3)
    a.set_xticks(range(len(events)), events, rotation=45, ha="right")
    a.set_yticks(range(len(treatments)), [f"{layout}   {'burst' if load else 'quiet'}   {'NP' if blocked else 'P'}"
                                          for layout, load, blocked in treatments])
    a.set_title("A    Extra travel with warning (cm)", loc="left", pad=12)
    a.set_xlabel("Incident time (ms)")
    b.set_title("B    Minimum rear clearance (m)", loc="left", pad=12)
    for i, (loss, label, color) in enumerate([(0, "Received", "#156e76"), (1, "Outage", "#bf4a1f")]):
        values = [r["min_clearance_m"] for r in rows if r["outage"] == loss]
        low, high = min(values), max(values)
        b.barh(i, low, color=color, height=.42)
        b.text(1, i, label, va="center", color="white", weight="bold")
        limits = f"{low:.2f}" if low == high else f"{low:.2f}–{high:.2f}"
        b.text(low, i - .3, limits, ha="right", color=color, weight="bold")
    b.set(ylim=(1.5, -.6), yticks=[], xlim=(0, 48), xlabel="Smallest gap through 5 s")
    b.set_axisbelow(True)
    b.grid(axis="x", alpha=.2)
    for ax in (a, b):
        ax.spines[:].set_visible(False)
        ax.tick_params(length=0)
    fig.text(.18, .025, "A compares each column with its first row. P = preemptive, NP = nonpreemptive. "
             "B shows minima and labels the range across 144 trials per group.", fontsize=9)
    fig.savefig(path, dpi=160)
    plt.close(fig)


def analyze(folder):
    rows = [measure(folder / str(i), case) for i, case in enumerate(CASES)]
    for i in range(0, len(rows), 8):
        group = rows[i:i + 8]
        for quiet, burst in zip(group[:4], group[4:]):
            if burst["bus_busy_us"] - quiet["bus_busy_us"] != 11400:
                raise ValueError(f"Unmatched CAN busy time for {quiet}")
    with (folder / "braking.csv").open("w", newline="") as stream:
        writer = csv.DictWriter(stream, fieldnames=rows[0], lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)
    plot(rows, folder / "braking.png")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--results", type=Path, default=HERE / "results/braking")
    parser.add_argument("--jobs", type=int, default=4)
    parser.add_argument("--reuse", action="store_true", help="analyze an existing complete campaign")
    args = parser.parse_args()
    folder = args.results.resolve()
    if not args.reuse:
        run(folder, args.jobs)
    analyze(folder)
