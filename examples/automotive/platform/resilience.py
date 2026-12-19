# SPDX-License-Identifier: LGPL-3.0-or-later
"""Matched ITS-G5 warning trials with a moving three-car SUMO scenario."""

import argparse
from concurrent.futures import ThreadPoolExecutor
import csv
import math
from pathlib import Path
import random
import re
import subprocess
import xml.etree.ElementTree as ET

from check import HERE, LAYOUTS

N = 48
ARMS = [(layout, repeat, True) for layout in LAYOUTS for repeat in (False, True)]
ARMS.append(("Distributed", False, False))


def scenario(index):
    rng = random.Random(127000 + index)
    speed = rng.choice([12, 16])
    lead = rng.choice([8, 9])
    rear = rng.choice([5, 6])
    margin = rng.choice([0.1, 0.3, 0.6, 1, 1.5, 2])
    gap = round(speed**2 / 2 * (1 / rear - 1 / lead) + margin, 4)
    return dict(episode=index, speed=speed, lead=lead, rear=rear, gap=gap, margin=margin,
                distance=rng.choice([60, 160]), reaction=rng.choice([20, 100]),
                cpu=rng.choice([1, 4, 8]), burst=rng.choice([False, True]),
                sleep=rng.randint(4000, 9000), onset=rng.randint(800, 809))


def configure(folder, trial, arm, *, network="WirelessBraking", interval_ms=None, extra=""):
    layout, repeat, interference = arm
    if interval_ms is None:
        interval_ms = 30 if repeat else 0
    folder.mkdir(parents=True)
    source = HERE.parent / "connected" / "cars.sumocfg"
    config = ET.parse(source)
    net = config.find("input/net-file")
    net.set("value", str((source.parent / net.get("value")).resolve()))
    config.find("input/route-files").set("value", str(folder / "trial.rou.xml"))
    config.find("time/step-length").set("value", "0.01")
    processing = ET.SubElement(config.getroot(), "processing")
    ET.SubElement(processing, "step-method.ballistic", value="true")
    ET.SubElement(processing, "collision.action", value="warn")
    ET.SubElement(processing, "collision.mingap-factor", value="0")
    output = ET.SubElement(config.getroot(), "output")
    ET.SubElement(output, "precision", value="7")
    ET.SubElement(output, "collision-output", value=str(folder / "contacts.xml"))
    ET.SubElement(output, "fcd-output", value=str(folder / "motion.xml"))
    config.write(folder / "trial.sumocfg")
    routes = ET.parse(source.parent / "cars.rou.xml")
    routes.getroot().remove(routes.find("vType"))
    positions = dict(front=20 + trial["distance"], middle=25 + trial["gap"], rear=20)
    for vehicle in routes.findall("vehicle"):
        car = vehicle.get("id")
        rate = trial["rear" if car == "rear" else "lead"]
        step = trial["reaction"] / 1000 if car == "rear" else 0.01
        kind = ET.Element("vType", id=car, maxSpeed=str(trial["speed"]), length="5", sigma="0", speedFactor="1",
                          tau=str(step), actionStepLength=str(step), minGap="0", decel=str(rate),
                          emergencyDecel=str(rate), apparentDecel=str(trial["rear"]))
        routes.getroot().insert(0, kind)
        vehicle.set("type", car)
        vehicle.set("departSpeed", str(trial["speed"]))
        vehicle.set("departPos", str(positions[car]))
        if car == "rear":
            vehicle.set("insertionChecks", "none")
    routes.write(folder / "trial.rou.xml")
    prefix = "*.onboard" if layout == "Domain" else "*"
    traffic = f"""
{prefix}.hasBackgroundTraffic = true
{prefix}.background.numApps = 1
{prefix}.background.app[0].canId = 0x500
{prefix}.background.app[0].sendCount = 300
{prefix}.background.app[0].startTime = {trial["onset"] // 10 * 10 - 2}ms
{prefix}.background.app[0].sendInterval = 253.333us
""" if trial["burst"] else ""
    (folder / "trial.ini").write_text(f"""[Config Study]
extends = {layout}
network = inet.examples.automotive.platform.{network}
sim-time-limit = {trial.get("seconds", 5)}s
seed-set = {13000 + trial["episode"]}
num-rngs = 3
*.radioMedium.pathLoss.rng-0 = 1
*.radioMedium.pathLoss.typename = "NakagamiFading"
*.radioMedium.pathLoss.shapeFactor = 2
*.sumoManager.sumoConfiguration = absFilePath("trial.sumocfg")
*.front.mobility.initialX = {positions["front"]}m
*.middle.mobility.initialX = {positions["middle"]}m
*.middle.brakeSource = true
*.middle.brake.broadcast = false
*.front.brake.brakeTime = {trial["onset"]}ms
*.middle.brake.brakeTime = {trial["onset"]}ms
**.brake.duration = 6s
*.front.brake.repetitionInterval = {interval_ms}ms
*.front.brake.repetitionDuration = 90ms
*.front.wlan.radio.transmitter.power = 5mW
*.interference.transmitter.power = {"0.05mW" if interference else "1e-15W"}
*.interference.transmitter.duration = 3ms
*.interference.sleepInterval = {trial["sleep"]}us
**.source.app[0].deceleration = {trial["rear"]}mps2
**.ecu.executionTime = {trial["cpu"]}ms
{extra}
**.vector-recording = false
{traffic}""")


def simulate(folder, trial, arm, **options):
    configure(folder, trial, arm, **options)
    with (folder / "trial.log").open("w") as log:
        subprocess.run(["inet", "--release", "-u", "Cmdenv", "-f", "omnetpp.ini", "-f", folder / "trial.ini",
                        "-c", "Study", "-r", "0", f"--result-dir={folder}"], cwd=HERE, stdout=log,
                       stderr=subprocess.STDOUT, check=True)


def run(folder, jobs):
    def execute(item):
        i, arm = item
        simulate(folder / f"{i}-{arm}", scenario(i), ARMS[arm])
        print(i, arm, flush=True)

    folder.mkdir(parents=True)
    with ThreadPoolExecutor(jobs) as pool:
        list(pool.map(execute, ((i, j) for i in range(N) for j in range(len(ARMS)))))


def measure(folder, trial, arm, *, network="WirelessBraking", interval_ms=None):
    layout, repeat, interference = arm

    def check(condition, message):
        if not condition:
            raise ValueError(f"{folder}: {message}")

    log = (folder / "trial.log").read_text()
    sca = (folder / "Study-#0.sca").read_text()
    identity = sca.splitlines()[1].removeprefix("run ")
    seconds = trial.get("seconds", 5)
    check(f"Assigned runID={identity}\n" in log and log.strip().endswith("End.")
          and f"Simulation time limit reached -- at t={seconds}s," in log, "incomplete run")
    check(f"attr seedset {13000 + trial['episode']}\n" in sca and
          f"par {network}.sumoManager sumoSeed 42\n" in sca, "seed mismatch")
    values = {(module, name): value for module, name, value in
              re.findall(rf"^(?:scalar|par) {re.escape(network)}\.(\S+) (\S+) (.+)$", sca, re.M)}
    domain = layout == "Domain"
    check(f"par {network} detailed {str(domain).lower()}\n" in sca and
          f"par {network} zonal {str(layout == 'Zonal').lower()}\n" in sca, "layout")
    ecu = "onboard.gateway.ecu" if domain else "ecu"
    bus = "onboard.bus" if domain else "bus"
    rear = ET.parse(folder / "trial.rou.xml").find("vType[@id='rear']")
    step = str(trial["reaction"] / 1000)
    check(rear.get("tau") == rear.get("actionStepLength") == step and
          rear.get("decel") == rear.get("emergencyDecel") == str(trial["rear"]), "rear driver settings")
    check(values[ecu, "executionTime"] == f"{trial['cpu'] / 1000}s" and
          values["front.wlan.radio.transmitter", "power"] == "0.005W" and
          "NakagamiFading" in values["radioMedium.pathLoss", "typename"] and
          values["radioMedium.pathLoss", "shapeFactor"] == "2" and
          values["interference.transmitter", "power"] == ("5e-05W" if interference else "1e-15W") and
          round(float(values["interference", "sleepInterval"][:-1]) * 1e6) == trial["sleep"], "treatments")
    onset = trial["onset"]
    lines = [line.split("|", 2) for line in log.splitlines() if line.count("|") == 2]
    tx = [(round(float(t) * 1000, 6), msg) for t, module, msg in lines
          if module.endswith(".front.denm") and msg.startswith("Submitted DENM")]
    if interval_ms is None:
        interval_ms = 30 if repeat else 0
    expected_tx = list(range(onset, onset + 90, interval_ms)) if interval_ms else [onset]
    if trial.get("max_submissions"):
        expected_tx = expected_tx[:trial["max_submissions"]]
    check([t for t, _ in tx] == expected_tx, "submission times")
    check(all("action=10/0 " in msg and "active" in msg for _, msg in tx) and
          len({msg.split("action=")[1] for _, msg in tx}) == 1, "repeated event identity")
    received = [(float(t) * 1000, msg) for t, module, msg in lines
                if module.endswith(".rear.denm") and msg.startswith("Accepted DENM")]
    commands = [float(t) * 1000 for t, _, msg in lines if msg.startswith("BrakeCommand ")]
    applied = [float(t) * 1000 for t, _, msg in lines if msg.startswith("BrakeActuation ")]
    check(len(received) == len(commands) == len(applied) <= 1, "duplicate or missing brake command")
    attempt = None
    if received:
        accepted, msg = received[0]
        # Forwarded copies may arrive later. Match the accepted packet to
        # its originating submission by tree ID, not by nearest timestamp.
        ids = [m.split()[2] for _, m in tx]
        attempt = ids.index(msg.split()[2]) + 1
        check(tx[attempt - 1][0] < accepted == commands[0] < applied[0], "warning to actuator timing")
        expected_latency = trial["cpu"] + trial.get("queue_wait_ms", 0)
        check(abs(float(values[ecu, "ecuLatency:mean"]) * 1000 - expected_latency) < 1e-6, "ECU latency")
    busy = round(float(values[bus, "canBusNominalTime:sum"]) * 1e6)
    brake_us = busy - 68400 * trial["burst"]
    check(230 <= brake_us <= 260 if received else brake_us == 0, "CAN burst or brake transmission")

    frames = ET.parse(folder / "motion.xml").getroot()
    check(len(frames) == 100 * seconds, "trajectory length")
    gaps = []
    first_slower = None
    for i, frame in enumerate(frames):
        check(round(float(frame.get("time")) * 1000) == 10 * i, "step time")
        cars = {v.get("id"): (float(v.get("x")), float(v.get("speed"))) for v in frame}
        check(set(cars) == {"front", "middle", "rear"}, "missing vehicle")
        x, speed = cars["rear"]
        gap = round(cars["middle"][0] - x - 5, 7)
        gaps.append(gap)
        if i <= onset // 10:
            check(gap == trial["gap"] and abs(cars["front"][0] - x - trial["distance"]) < 1e-6 and
                  all(v == trial["speed"] for _, v in cars.values()), "pre-incident trajectory")
        else:
            expected = max(0, trial["speed"] - (i - onset // 10) * trial["lead"] / 100)
            check(abs(cars["middle"][1] - expected) < 1e-6, "leader speed")
        if first_slower is None and speed < trial["speed"]:
            first_slower = (i + 1) * 10
    check(first_slower is not None, "no response")
    contacts = ET.parse(folder / "contacts.xml").getroot()
    check(contacts.tag == "collisions" and bool(len(contacts)) == (min(gaps) < 0), "contact vs trajectory")
    contact_ms = None
    if len(contacts):
        contact_ms = round(1000 * float(contacts[0].get("time")))
        check(all((c.get("collider"), c.get("victim")) == ("rear", "middle") for c in contacts)
              and gaps[contact_ms // 10] < 0, "contact pair or time")
    return dict(**trial, layout=layout, repeated=int(repeat), interference=int(interference),
                attempt=attempt, accepted_ms=round(accepted, 6) if received else None,
                applied_ms=round(applied[0], 6) if received else None, busy_us=busy,
                slower_ms=first_slower, contact=int(bool(len(contacts))), contact_ms=contact_ms,
                min_gap_m=None if len(contacts) else min(gaps), final_mps=None if len(contacts) else speed)


def wilson(events, n):
    z = 1.959963984540054
    p = events / n
    center = (events + z**2 / 2) / (n + z**2)
    radius = z * math.sqrt(n * p * (1 - p) + z**2 / 4) / (n + z**2)
    return max(0, center - radius), min(1, center + radius)


def summarize(rows):
    contacts = sum(r["contact"] for r in rows)
    low, high = wilson(contacts, len(rows))
    return dict(n=len(rows), accepted=sum(r["attempt"] is not None for r in rows),
                contacts=contacts, risk=round(contacts / len(rows), 6),
                lower=round(low, 6), upper=round(high, 6))


def paired(before, after):
    if [r["episode"] for r in before] != [r["episode"] for r in after]:
        raise ValueError("Unmatched scenario order")
    differences = [a["contact"] - b["contact"] for a, b in zip(before, after)]
    avoided = differences.count(1)
    added = differences.count(-1)
    # Conditional on the number of discordant pairs, the null assigns each
    # direction equal probability. Ties give no information about direction.
    n = avoided + added
    tail = sum(math.comb(n, k) for k in range(min(avoided, added) + 1)) / 2**n
    return dict(avoided=avoided, added=added, reduction=round(sum(differences) / len(before), 6),
                exact_p=min(1, 2 * tail) if n else None)


def save(path, rows):
    with path.open("w", newline="") as stream:
        writer = csv.DictWriter(stream, fieldnames=rows[0], lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)


def plot(groups, summary, path):
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    from matplotlib.ticker import PercentFormatter

    fig, (a, b) = plt.subplots(1, 2, figsize=(11, 5), gridspec_kw={"width_ratios": [1.35, 1]})
    fig.subplots_adjust(left=.19, bottom=.22, top=.78, right=.97, wspace=.37)
    fig.suptitle("Do repeat warnings reach the rear car in time?", fontsize=16, weight="bold", y=.96)
    a.set_title("A    Contact within 5 seconds", loc="left", pad=14)
    labels = []
    for i, row in enumerate(summary):
        y = 6 - i
        color = "#006c73" if row["repeated"] else "#b54319" if row["interference"] else "#576278"
        a.hlines(y, row["lower"], row["upper"], color=color, lw=2)
        a.scatter(row["risk"], y, color=color, s=48, zorder=3)
        a.text(row["upper"] + .015, y, f"{row['contacts']}/{row['n']}", va="center", color=color, fontsize=9)
        policy = "3 sends" if row["repeated"] else "1 send"
        labels.append(f"{row['layout']}   {policy}" if row["interference"] else "Distributed   quiet, 1")
    a.set_yticks(range(6, -1, -1), labels)
    a.set_xlim(0, min(1, max(r["upper"] for r in summary) + .13))
    a.set_ylim(-.6, 6.6)
    a.xaxis.set_major_formatter(PercentFormatter(1, decimals=0))
    a.set_xlabel("Contact probability with 95% Wilson interval")
    a.grid(axis="x", alpha=.2)
    for y in (4.5, 2.5, .5):
        a.axhline(y, color="#e1e7eb", lw=1)

    b.set_title("B    Distributed, three sends", loc="left", pad=14)
    for i, attempt in enumerate((1, 2, 3, None)):
        subset = [r for r in groups[1] if r["attempt"] == attempt]
        hits = sum(r["contact"] for r in subset)
        safe = len(subset) - hits
        b.barh(3 - i, safe, color="#006c73", height=.6, label="No contact" if i == 0 else None)
        b.barh(3 - i, hits, left=safe, color="#b54319", height=.6, label="Contact" if i == 0 else None)
        b.text(len(subset) + .5, 3 - i, f"{hits}/{len(subset)}" if subset else "–", va="center", fontsize=9)
    b.set_yticks(range(3, -1, -1), ["First", "+30 ms", "+60 ms", "Missed"])
    b.set_xlim(0, N + 1)
    b.set_xlabel("Scenarios by first accepted warning")
    b.legend(loc="lower right", frameon=False, fontsize=9)
    for ax in (a, b):
        ax.spines[:].set_visible(False)
        ax.tick_params(length=0)
    fig.text(.19, .04, "A pairs the same 48 scenarios across configurations. B labels contacts / scenarios within each delivery group.",
             fontsize=9)
    fig.savefig(path, dpi=150)
    plt.close(fig)


def analyze(folder):
    groups = [[measure(folder / f"{i}-{j}", scenario(i), arm) for i in range(N)] for j, arm in enumerate(ARMS)]
    for single, repeated in zip(groups[:6:2], groups[1:6:2]):
        for a, b in zip(single, repeated):
            if a["attempt"] == 1 and (b["attempt"] != 1 or a["accepted_ms"] != b["accepted_ms"]):
                raise ValueError(f"First delivery changed before repetition in episode {a['episode']}")
    summary = [dict(layout=layout, repeated=int(repeat), interference=int(noise), **summarize(group))
               for (layout, repeat, noise), group in zip(ARMS, groups)]
    contrasts = [dict(comparison=name, **paired(groups[a], groups[b])) for name, a, b in
                 [("Distributed", 0, 1), ("Domain", 2, 3), ("Zonal", 4, 5), ("Remove interference", 0, 6)]]
    save(folder / "resilience.csv", [r for group in groups for r in group])
    save(folder / "risks.csv", summary)
    save(folder / "contrasts.csv", contrasts)
    plot(groups, summary, folder / "resilience.png")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--results", type=Path, default=HERE / "results/resilience")
    parser.add_argument("--jobs", type=int, default=4)
    parser.add_argument("--reuse", action="store_true", help="analyze a complete campaign without simulating")
    args = parser.parse_args()
    folder = args.results.resolve()
    if not args.reuse:
        run(folder, args.jobs)
    analyze(folder)
