"""Paired synthetic mission experiments. One tick represents one second."""
import argparse
import json
import math
from pathlib import Path
import random
import statistics

from evidence import audit, calibrate
from ocean import Water, coverage, link
from relay import Relay

PROFILES = {
    "Ocean Digital Twin": dict(gradient=-0.04),
    "Offshore Wind Farm": dict(targets=[100, 250, 400, 550]),
    "Autonomous Seabed Survey": dict(battery=260),
    "Congested Shipping Strait": dict(vessels=120),
    "Global Maritime Internet": dict(offshore=20000),
    "Under-Ice Exploration": dict(ice=True),
    "Coral Reef Observatory": dict(reef=True),
    "Subsea Infrastructure Network": dict(failure=50),
    "Autonomous Smart Harbor": dict(vessels=45, battery=300),
    "Energy-Neutral Ocean Network": dict(harvest=4),
}


def encounter(a, b):
    dx, dy, vx, vy = (u - v for u, v in zip(a, b))
    speed2 = vx * vx + vy * vy
    t = max(0, -(dx * vx + dy * vy) / speed2) if speed2 else 0
    return t, math.hypot(dx + vx * t, dy + vy * t)


def surface(fleet, now, offshore, waves):
    tracks = [(x + vx * now, y + vy * now, vx, vy) for x, y, vx, vy in fleet]
    closest = min((encounter(tracks[0], b) for b in tracks[1:]), key=lambda p: p[1])
    x, y = tracks[0][:2]
    r = math.hypot(x, y)
    blocked = sum(0 < bx < x and abs(by * x - y * bx) < 15 * r for bx, by, *_ in tracks[1:])
    height = 8 + waves * math.sin(now / 5)
    horizon = math.sqrt(2 * 6371000) * (math.sqrt(height) + math.sqrt(25))
    distance = offshore + r
    return dict(position=[x, y], cpa=closest, blocked=blocked, height=height,
                vhf=distance < horizon and blocked < 2,
                wifi=distance < 500, cellular=distance < 5000)


def satellites(now, fleet_size, charge):
    # Synthetic moving beam centres along a coastal corridor.
    beams = []
    for i in range(6):
        x = ((now * (30 + 5 * (i % 2)) + i * 1200) % 7200) - 3600
        beams.append(dict(x=x, id=i, channel=i % 3, constellation=i % 2))
    visible = sorted([b for b in beams if abs(b["x"]) <= 900 and charge[b["id"]] >= 1],
                     key=lambda b: abs(b["x"]))
    if not visible:
        return [], 0
    chosen = visible[0]
    reuse = sum(b["channel"] == chosen["channel"] for b in visible)
    charge[chosen["id"]] -= 1
    return visible, max(8, 1024 // (reuse * fleet_size))


def simulate(name, seed, adaptive=True, duration=150):
    profile = PROFILES[name]
    rng = random.Random(seed)
    water = Water(temperature=rng.uniform(9, 15), gradient=profile.get("gradient", -0.02))
    waves = rng.uniform(0, 3)
    fleet = [(600, 0, -3, 0)] + [(rng.uniform(0, 700), rng.uniform(-150, 150),
                                    rng.uniform(-3, 3), rng.uniform(-1, 1))
                                   for _ in range(profile.get("vessels", 8) - 1)]
    capacity = profile.get("battery", 600)
    vehicles = [dict(x=i * 20, energy=capacity, estimate=i * 20, mode="boot") for i in range(3)]
    targets = list(profile.get("targets", [80, 160, 240]))
    inspected = set()
    relay = Relay()
    history = []
    charge = [45] * 6
    last_contact = 0
    last_beam = None
    samples = [11.8, 11.9, 15.2, 16.3, 16.5, 12, 11.8]
    last_sample = None
    highest = -math.inf
    lowest = math.inf
    for now in range(duration):
        sea = surface(fleet, now, profile.get("offshore", 0), waves)
        beams, quota = satellites(now, len(fleet), charge)
        active = beams[0]["id"] if beams else None
        overlap = any(b["id"] == last_beam for b in beams)
        handover = active != last_beam and last_beam is not None
        last_beam = active
        remaining = set(targets) - inspected
        goals = {}
        for i, v in enumerate(vehicles):
            x = v["x"]
            if not profile.get("ice") and now % 15 == 0:
                v["estimate"] = x
            elif now % 10 == 0 and now - last_contact <= 5 and i:
                v["estimate"] = (v["estimate"] + vehicles[0]["estimate"] + x - vehicles[0]["x"]) / 2
            failed = now >= profile.get("failure", duration) and i == 0
            # Keep returning until recharged. A returning vehicle cannot
            # reserve a target that another vehicle could still reach.
            returning = adaptive and (v["energy"] < 3 * x / 4 + 30 or now - last_contact > 18 or
                                      (v.get("returning", False) and v["energy"] < capacity))
            v["returning"] = returning
            goal = 0
            if not (failed or returning) and v["energy"] > 0:
                goal = min(remaining, key=lambda g: (abs(v["estimate"] - g), g), default=0)
                remaining.discard(goal)
            goals[i] = goal, 1 if failed else 4
        waiting = [i for i, v in enumerate(vehicles)
                   if not goals[i][0] and v["x"] <= 3 and v["energy"] < capacity]
        dock = min(waiting, key=lambda k: vehicles[k]["energy"], default=None)
        for i, v in enumerate(vehicles):
            x = v["x"]
            goal, speed = goals[i]
            dx = max(-speed, min(speed, goal - x))
            if now < 2:
                mode, cost, dx = "boot", 4, 0
            elif i in waiting:
                mode, cost = ("dock", -8) if dock == i else ("waiting", 0.3)
                dx = 0
            elif not v["energy"]:
                mode, cost, dx = "depleted", 0, 0
            else:
                mode, cost = ("transit", 3) if dx else ("sleep", 0.2)
            if cost > v["energy"]:
                mode, dx, cost = "depleted", 0, v["energy"]
            v.update(x=x + dx, mode=mode, estimate=v["estimate"] + dx + 0.03,
                     energy=min(capacity, v["energy"] - cost + profile.get("harvest", 0)))
            if v["x"] in targets:
                inspected.add(v["x"])
        x = vehicles[0]["x"]
        acoustic = link(water, x, 60, now, [len(fleet) / 10], waves * math.sin(now / 6))
        paths = {}
        if acoustic["state"] == "lock":
            paths["acoustic"] = (2, acoustic["rate"] // 8, rng.random() < 0.15)
        if abs(x - 80) <= 12 and waves < 2:
            paths["optical"] = (1, 512, False)
        if x < 5:
            paths["induction"] = (1, 64, False)
        if sea["vhf"]:
            paths["VHF"] = (3, 48, False)
        if sea["wifi"] or sea["cellular"]:
            paths["Wi-Fi" if sea["wifi"] else "cellular"] = (1, 256, False)
        if beams and (not handover or (adaptive and overlap)):
            paths["satellite"] = (4, quota, False)
        if "acoustic" in paths or "optical" in paths or "induction" in paths:
            last_contact = now
        if now % 5 == 0:
            value = samples[(now // 5) % len(samples)] if profile.get("reef") else water.temperature
            if not profile.get("reef") or not adaptive or last_sample is None or abs(value - last_sample) >= 1 or value > highest or value < lowest:
                relay.add(1, "telemetry", now, f"{value:08.3f}".encode())
                last_sample = value
            highest, lowest = max(value, highest), min(value, lowest)
        if now % 15 == 0:
            relay.add(2, "bulk", now, bytes(160))
        if now % 30 == 0:
            relay.add(3, "command", now, bytes(16))
        if now == profile.get("failure", 70):
            relay.add(4, "alarm", now, bytes(12))
        if not adaptive:
            paths = {k: paths[k] for k in ["acoustic"] if k in paths}
        queue = relay.advance(now, paths, reverse=adaptive)
        history.append(dict(time=now, vehicles=[v.copy() for v in vehicles], sea=sea,
                            beams=beams, queue=queue, paths=list(paths), acoustic=acoustic,
                            delivered=len(relay.delivered), inspected=len(inspected)))
    relay.db.close()
    return dict(name=name, seed=seed, adaptive=adaptive, history=history, events=relay.events,
                offered=sum(e[2] == "queued" for e in relay.events), delivered=len(relay.delivered),
                temperature=water.temperature, waves=waves)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("--seeds", default=3, type=int)
    parser.add_argument("--measurements", type=Path)
    args = parser.parse_args()
    if args.seeds < 1:
        parser.error("Provide at least one seed")
    results = dict(runs=[], summary=[], rays=coverage(Water()), checks=[],
                   evidence=dict(kind="synthetic sensitivity study", field_validated=False,
                                 time_step_s=1, capacity_j=[260, 600], speed_limit_mps=4,
                                 assumptions=["ideal reverse feedback", "parallel end-to-end paths",
                                              "linear sound-speed sensitivity", "central vehicle control"]))
    if args.measurements:
        results["fit"] = calibrate(args.measurements)
    for name in PROFILES:
        for adaptive in (False, True):
            runs = [simulate(name, seed, adaptive) for seed in range(args.seeds)]
            results["checks"].extend(audit(run) for run in runs)
            results["runs"].append(runs[0])
            rates = [r["delivered"] / r["offered"] for r in runs]
            results["summary"].append(dict(name=name, adaptive=adaptive, seeds=args.seeds,
                                           mean=statistics.mean(rates), sd=statistics.pstdev(rates)))
    template = Path(__file__).with_name("viewer.html").read_text()
    args.output.mkdir(parents=True)
    data = json.dumps(results, allow_nan=False, separators=(",", ":"))
    (args.output / "study.json").write_text(data)
    (args.output / "index.html").write_text(template.replace("/*DATA*/", data.replace("<", "\\u003c")))


if __name__ == "__main__":
    main()
