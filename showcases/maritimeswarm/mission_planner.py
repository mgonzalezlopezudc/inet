"""Synthetic offline assignment of independent depot-to-job round trips.

Input is JSON with mules, jobs and power_w, load_w, charge_w. Optional
current_mps is uniform, and drag_w_per_mps3 multiplies water-speed cubed.
Coordinates are metres, times seconds, energy joules, speeds metres per second.
"""
import json
import math
import sys


def _validate(records, coordinates, fields):
    seen = set()
    for row in records:
        identity = row["id"]
        if not isinstance(identity, str) or not identity.strip() or identity in seen:
            raise ValueError("expected distinct nonempty string identifiers")
        seen.add(identity)
        position = row[coordinates]
        if len(position) not in (2, 3) or not all(math.isfinite(x) for x in position):
            raise ValueError("expected finite 2D or 3D coordinates")
        if not all(math.isfinite(row[name]) for name in fields):
            raise ValueError("expected finite time, speed and energy")


def plan(scenario):
    propulsion, load, charge = (scenario[k] for k in ("power_w", "load_w", "charge_w"))
    drag = scenario.get("drag_w_per_mps3", 0)
    if not all(map(math.isfinite, (propulsion, load, charge, drag))) or min(propulsion, load, drag) < 0 or charge <= 0:
        raise ValueError("power must be nonnegative and charging power positive")
    current = scenario.get("current_mps")
    if current is not None and (len(current) not in (2, 3) or not all(map(math.isfinite, current))):
        raise ValueError("expected a finite current vector")
    _validate(scenario["mules"], "depot", ("speed", "energy", "capacity"))
    _validate(scenario["jobs"], "position", ("release", "deadline"))
    mules = {m["id"]: dict(m, available=0.0) for m in scenario["mules"]}
    for m in mules.values():
        if m["speed"] <= 0 or m["capacity"] <= 0 or not 0 <= m["energy"] <= m["capacity"]:
            raise ValueError("invalid mule speed or energy")
    assignments = []
    for job in sorted(scenario["jobs"], key=lambda j: (j["deadline"], j["id"])):
        if not 0 <= job["release"] <= job["deadline"]:
            raise ValueError("invalid job release or deadline")
        candidates = []
        for m in mules.values():
            distance = math.dist(m["depot"], job["position"])
            speed = m["speed"]
            outbound = inbound = speed
            if current is not None:
                if len(current) != len(m["depot"]):
                    raise ValueError("current and depot dimensions differ")
                if distance > 0:
                    # Counteract the cross-current, then add the along-track current.
                    # A round trip requires positive progress in both directions.
                    flow = math.hypot(*current)
                    if flow >= speed:
                        continue
                    along = sum(v * ((x - y) / distance) for v, x, y in zip(current, job["position"], m["depot"]))
                    axial = math.sqrt((speed - flow) * (speed + flow) + along * along)
                    outbound, inbound = axial + along, axial - along
                    if min(outbound, inbound) <= 0:
                        continue
            travel = distance / outbound
            duration = travel + distance / inbound
            start = max(m["available"], job["release"])
            power = propulsion + load + drag * speed * speed * speed
            used = power * duration
            if not math.isfinite(used) or not math.isfinite(start + duration):
                raise ValueError("invalid travel duration or energy")
            if start + travel <= job["deadline"] and used <= m["energy"]:
                candidates.append((distance, m["id"], start, travel, duration, used, power))
        if not candidates:
            assignments.append({"job": job["id"], "mule": None})
            continue
        distance, mule_id, start, travel, duration, used, power = min(candidates)
        m = mules[mule_id]
        remaining = m["energy"] - used
        returned = start + duration
        m["available"] = returned + (m["capacity"] - remaining) / charge
        if not math.isfinite(m["available"]):
            raise ValueError("invalid recharge time")
        m["energy"] = m["capacity"]
        assignments.append(dict(job=job["id"], mule=mule_id, start=start,
                                arrival=start + travel, returned=returned,
                                moving_power=power, energy_used=used, ready=m["available"]))
    return assignments


if __name__ == "__main__":
    with open(sys.argv[1], encoding="utf-8") as source:
        print(json.dumps(plan(json.load(source)), indent=2))
