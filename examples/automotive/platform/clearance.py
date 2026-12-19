# SPDX-License-Identifier: LGPL-3.0-or-later
"""Measure rear-end contact with a faster-braking immediate leader."""

import argparse
from concurrent.futures import ThreadPoolExecutor
import csv
from itertools import product
from pathlib import Path
import subprocess
import xml.etree.ElementTree as ET

from check import HERE

SPEEDS = (12, 18)
RATES = (8, 9)
MARGINS = (-0.25, 0.05, 0.35, 1, 3, 7, 12)
DELAYS = (0, 20, 100, None)


def reference(speed, decel):
    return round(speed**2 / 12 - speed**2 / (2 * decel), 6)


def cases():
    for speed, rate in product(SPEEDS, RATES):
        for margin, delay in product(MARGINS, DELAYS):
            gap = round(reference(speed, rate) + margin, 2)
            yield "Distributed", speed, rate, gap, delay
            if (margin, delay) in ((0.05, 0), (0.35, 0), (0.35, 20)):
                for layout in ("Domain", "Zonal"):
                    yield layout, speed, rate, gap, delay
    for speed, delay in product(SPEEDS, DELAYS):
        yield "Distributed", speed, 6, reference(speed, 8) - 0.25, delay


def followups():
    for case in cases():
        if case[-1] is None:
            yield case
    for rate, margin in product(RATES, (16, 22, 30)):
        yield "Distributed", 18, rate, reference(18, rate) + margin, None


def simulate(folder, case, seconds=4):
    layout, speed, decel, gap, delay = case
    folder.mkdir(parents=True)
    source = HERE.parent / "connected" / "cars.sumocfg"
    config = ET.parse(source)
    net = config.find("input/net-file")
    net.set("value", str((source.parent / net.get("value")).resolve()))
    config.find("input/route-files").set("value", str(folder / "trial.rou.xml"))
    config.find("time/step-length").set("value", "0.01")
    processing = ET.SubElement(config.getroot(), "processing")
    ET.SubElement(processing, "collision.action", value="warn")
    ET.SubElement(processing, "collision.mingap-factor", value="0")
    output = ET.SubElement(config.getroot(), "output")
    ET.SubElement(output, "precision", value="7")
    ET.SubElement(output, "collision-output", value=str(folder / "contacts.xml"))
    ET.SubElement(output, "fcd-output", value=str(folder / "motion.xml"))
    config.write(folder / "trial.sumocfg")

    routes = ET.parse(source.parent / "cars.rou.xml")
    routes.getroot().remove(routes.find("vType"))
    for vehicle in routes.findall("vehicle"):
        car = vehicle.get("id")
        rate = 6 if car == "rear" else decel
        kind = ET.Element("vType", id=car, maxSpeed=str(speed), length="5", sigma="0", speedFactor="1",
                          tau="0.05", minGap="0", decel=str(rate), emergencyDecel=str(rate), apparentDecel="6")
        routes.getroot().insert(0, kind)
        vehicle.set("type", car)
        # Otherwise SUMO postpones rear insertion for some short gaps.
        # All subsequent car-following checks remain active.
        if car == "rear":
            vehicle.set("insertionChecks", "none")
        vehicle.set("departSpeed", str(speed))
        if car == "middle":
            vehicle.set("departPos", str(25 + gap))
    routes.write(folder / "trial.rou.xml")
    (folder / "trial.ini").write_text(f"""[Config Contact]
extends = {layout}
sim-time-limit = {seconds}s
*.sumoManager.sumoConfiguration = absFilePath("trial.sumocfg")
*.middle.mobility.initialX = {25 + gap}m
*.middle.brakeSource = true
*.middle.brake.broadcast = false
*.front.brake.brakeTime = 808ms
*.middle.brake.brakeTime = 808ms
**.brake.duration = {seconds + 1}s
**.source.app[0].deceleration = 6mps2
**.ecu.outputTime = {delay or 0}ms
**.vector-recording = false
{"*.rear.wlan.radio.receiver.sensitivity = 0dBm" if delay is None else ""}
""")
    with (folder / "trial.log").open("w") as log:
        subprocess.run(["inet", "--release", "-u", "Cmdenv", "-f", "omnetpp.ini", "-f", folder / "trial.ini",
                        "-c", "Contact", "-r", "0", f"--result-dir={folder}"], cwd=HERE, stdout=log,
                       stderr=subprocess.STDOUT, check=True)


def run(folder, jobs, extended=False):
    selection = followups() if extended else cases()

    def trial(item):
        index, case = item
        simulate(folder / str(index), case, 8 if extended else 4)
        print(index, *case, flush=True)

    folder.mkdir(parents=True)
    with ThreadPoolExecutor(jobs) as pool:
        list(pool.map(trial, enumerate(selection)))


def measure(folder, case, seconds=4):
    layout, speed, decel, gap, delay = case

    def check(condition, reason):
        if not condition:
            raise ValueError(f"{folder} {case}: {reason}")

    log = (folder / "trial.log").read_text()
    sca = (folder / "Contact-#0.sca").read_text()
    run_id = sca.splitlines()[1].removeprefix("run ")
    check(f"Assigned runID={run_id}\n" in log and f"Simulation time limit reached -- at t={seconds}s," in log
          and log.strip().endswith("End."), "incomplete run or mismatched scalar file")
    check("attr seedset 0\n" in sca and "par VehiclePlatform.sumoManager sumoSeed 42\n" in sca, "seeds")
    check(f"par VehiclePlatform zonal {str(layout == 'Zonal').lower()}\n" in sca and
          f"par VehiclePlatform detailed {str(layout == 'Domain').lower()}\n" in sca, "layout")
    lost = delay is None
    sensitivity = "0dBm" if lost else "-85dBm"
    check(f"par VehiclePlatform.rear.wlan.radio.receiver sensitivity {sensitivity}\n" in sca and
          log.count("|VehiclePlatform.front.denm|Submitted DENM") == 1 and
          log.count("|VehiclePlatform.middle.denm|Accepted DENM") == 1 and
          log.count("|VehiclePlatform.rear.denm|Accepted DENM") == int(not lost), "warning delivery")
    for car in ("front", "middle"):
        check(f"par VehiclePlatform.{car}.brake brakeTime 0.808s\n" in sca, "braking trigger")

    def timestamps(prefix):
        return [round(1000 * float(line.split("|")[0]), 6) for line in log.splitlines() if "|" + prefix in line]

    command = timestamps("BrakeCommand ")
    finish = timestamps("ECU event=finish ")
    sent = timestamps("ECU event=send ")
    applied = timestamps("BrakeActuation ")
    check(len(command) == len(finish) == len(sent) == len(applied) == int(not lost), "command path")
    if not lost:
        check(808 < command[0] < finish[0] <= sent[0] <= applied[0] and
              abs(sent[0] - finish[0] - delay) < 1e-5 and "deceleration=6 disposition=apply" in log, "service time")

    frames = ET.parse(folder / "motion.xml").getroot().findall("timestep")
    check(len(frames) == 100 * seconds, "trajectory length")
    first = None
    clearances = []
    slow = None
    minimum = gap
    final_speed = None
    for i, frame in enumerate(frames):
        # SUMO labels the step by its start. INET observes it at its end.
        check(round(1000 * float(frame.get("time"))) == 10 * i, "step time")
        cars = {v.get("id"): (float(v.get("x")), float(v.get("speed"))) for v in frame.findall("vehicle")}
        check(set(cars) == {"front", "middle", "rear"}, "missing vehicle")
        x, v = cars["rear"]
        final_speed = v
        leader_x, leader_v = cars["middle"]
        clearance = round(leader_x - x - 5, 7)
        clearances.append(clearance)
        if i <= 80:
            check(clearance == gap and all(s == speed for _, s in cars.values()), "pre-incident motion")
        else:
            check(abs(leader_v - max(0, speed - decel * (i - 80) / 100)) < 1e-6, "leader deceleration")
        if slow is None and v < speed:
            slow = 10 * (i + 1)
        if first is None and clearance < 0:
            first = (10 * i, round(v - leader_v, 6))
        minimum = min(minimum, clearance)

    check(slow is not None, "no response")
    if seconds == 8 or not lost:
        check(first is not None or final_speed == 0, "unfinished stop")
    if not lost:
        check(slow == (int(applied[0] // 10) + 2) * 10, "first response")
    contacts = ET.parse(folder / "contacts.xml").getroot()
    check(contacts.tag == "collisions" and bool(len(contacts)) == (first is not None), "collision vs overlap")
    recorded = None
    if first:
        recorded = round(float(contacts[0].get("time")) * 1000)
        check(all((c.get("collider"), c.get("victim")) == ("rear", "middle") for c in contacts)
              and recorded - first[0] in (0, 10) and clearances[recorded // 10] < 0, "first collision")
        if recorded != first[0]:
            check(clearances[first[0] // 10] >= -0.001, "unreported overlap exceeds 1 mm")
    return dict(layout=layout, speed_mps=speed, leader_decel_mps2=decel, gap_m=gap,
                margin_m=round(gap - reference(speed, decel), 2), output_ms=delay, outage=int(lost),
                actuator_ms=None if lost else applied[0], first_slower_ms=slow, contact=int(first is not None),
                first_overlap_ms=first[0] if first else None, sumo_contact_ms=recorded,
                closing_mps=first[1] if first else None,
                min_clearance_m=None if first else minimum)


def plot(rows, path):
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    from matplotlib.colors import ListedColormap

    fig, axes = plt.subplots(2, 2, figsize=(11, 6))
    fig.subplots_adjust(left=.11, bottom=.17, top=.82, right=.97, hspace=.65, wspace=.28)
    fig.suptitle("Rear contact under distributed control", fontsize=17, weight="bold", y=.98)
    fig.text(.5, .90, "Orange = contact     •     Blue = no contact     •     Columns show initial bumper gap (m)",
             ha="center", fontsize=11)
    for panel, ax, (speed, rate) in zip("ABCD", axes.flat, product(SPEEDS, RATES)):
        data = {(r["margin_m"], r["output_ms"]): r["contact"] for r in rows
                if r["layout"] == "Distributed" and r["speed_mps"] == speed and r["leader_decel_mps2"] == rate}
        cells = [[data[m, d] for m in MARGINS] for d in DELAYS]
        ax.imshow(cells, aspect="auto", cmap=ListedColormap(["#d5e9f2", "#ac3e11"]), vmin=0, vmax=1)
        for i, row in enumerate(cells):
            for j, hit in enumerate(row):
                ax.text(j, i, "Hit" if hit else "Clear", color="white" if hit else "#164362",
                        ha="center", va="center", fontsize=9)
        ax.set_xticks(range(len(MARGINS)), [f"{reference(speed, rate) + m:.2f}" for m in MARGINS])
        ax.set_yticks(range(4), ["0 ms", "20 ms", "100 ms", "Outage"])
        ax.tick_params(length=0)
        ax.set_title(f"{panel}    {speed} m/s   ·   middle brakes at {rate} m/s²", loc="left", pad=10)
        ax.spines[:].set_visible(False)
    fig.text(.5, .045, "Rows vary added ECU output time or remove the warning. Rear braking is limited to 6 m/s².",
             ha="center", fontsize=10)
    fig.savefig(path, dpi=150)
    plt.close(fig)


def save(path, rows):
    with path.open("w", newline="") as stream:
        writer = csv.DictWriter(stream, fieldnames=rows[0], lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)


def analyze(folder):
    main = {case: measure(folder / str(i), case) for i, case in enumerate(cases())}
    extra = []
    for i, case in enumerate(followups()):
        row = measure(folder / "extended" / str(i), case, 8)
        if case in main:
            for key in ("first_slower_ms", "first_overlap_ms", "sumo_contact_ms", "closing_mps"):
                if main[case][key] != row[key]:
                    raise ValueError(f"{case}: inconsistent {key} in extended run")
        extra.append(row)
    rows = list(main.values())
    save(folder / "clearance.csv", rows)
    save(folder / "extended.csv", extra)
    plot(rows, folder / "clearance.png")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--results", type=Path, default=HERE / "results/clearance")
    parser.add_argument("--jobs", type=int, default=4)
    parser.add_argument("--reuse", action="store_true", help="analyze an existing complete campaign")
    args = parser.parse_args()
    folder = args.results.resolve()
    if not args.reuse:
        run(folder, args.jobs)
        run(folder / "extended", args.jobs, extended=True)
    analyze(folder)
