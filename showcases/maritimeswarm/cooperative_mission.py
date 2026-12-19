"""Deterministic vehicle, communication and navigation helpers for mission studies."""

import math
import random
import json

# These are illustrative scenario parameters, not measured vehicle profiles.
PROFILES = {
    "auv": dict(speed=2.0, hotel_w=2.0, drag=0.125, sensors=("depth", "salinity"), solar_w=0),
    "usv": dict(speed=3.0, hotel_w=5.0, drag=0.4, sensors=("gps", "weather"), solar_w=12),
    "glider": dict(speed=0.3, hotel_w=0.2, drag=0.2, sensors=("depth", "temperature"), solar_w=0),
    "rov": dict(speed=1.0, hotel_w=8.0, drag=0.5, sensors=("camera", "depth"), solar_w=0),
    "research_vessel": dict(speed=5.0, hotel_w=100, drag=5.0, sensors=("gps", "sonar"), solar_w=200),
    "buoy": dict(speed=0, hotel_w=1.0, drag=0, sensors=("weather", "salinity"), solar_w=15),
}


def propulsion(profile, ground_velocity, current):
    """Return cubic propulsion and hotel power from velocity through water."""
    if len(ground_velocity) != len(current) or not all(math.isfinite(x) for x in (*ground_velocity, *current)):
        raise ValueError("velocity and current must have equal finite dimensions")
    through_water = math.dist(ground_velocity, current)
    if through_water > profile["speed"]:
        raise ValueError("water speed exceeds profile limit")
    return profile["hotel_w"] + profile["drag"] * through_water ** 3


def charge(initial, capacity, duration, start_power, end_power, solar=0):
    """Integrate a linear dock-power ramp and constant solar contribution."""
    values = (initial, capacity, duration, start_power, end_power, solar)
    if not all(math.isfinite(v) for v in values) or min(values) < 0 or initial > capacity:
        raise ValueError("invalid charging inputs")
    return min(capacity, initial + duration * ((start_power + end_power) / 2 + solar))


def closest_approach(p1, v1, p2, v2, horizon):
    if not math.isfinite(horizon) or horizon < 0 or not len(p1) == len(v1) == len(p2) == len(v2):
        raise ValueError("invalid trajectories")
    if not all(math.isfinite(x) for seq in (p1, v1, p2, v2) for x in seq):
        raise ValueError("nonfinite trajectory")
    delta = [a-b for a, b in zip(p1, p2)]
    relative = [a-b for a, b in zip(v1, v2)]
    speed2 = sum(v*v for v in relative)
    t = min(horizon, max(0, -sum(x*v for x, v in zip(delta, relative))/speed2)) if speed2 else 0
    return t, math.hypot(*(x + t*v for x, v in zip(delta, relative)))


def avoid(p1, v1, p2, v2, horizon, clearance, communication_ready):
    """Stop the first vehicle when a communicated conflict needs action."""
    if not math.isfinite(clearance) or clearance < 0:
        raise ValueError("invalid clearance")
    original = closest_approach(p1, v1, p2, v2, horizon)
    stopped = closest_approach(p1, [0]*len(v1), p2, v2, horizon)
    action = communication_ready and original[1] < clearance and stopped[1] > original[1]
    return dict(action="stop" if action else "continue", before=original, after=stopped if action else original,
                safe=(stopped[1] if action else original[1]) >= clearance)


def auction(bids, delivery_probability, delay, deadline, seed=0):
    """Return received lowest-cost bids with unique vehicle and job assignment."""
    if not all(math.isfinite(x) for x in (delivery_probability, delay, deadline)) or not 0 <= delivery_probability <= 1 or min(delay, deadline) < 0:
        raise ValueError("invalid link")
    rng = random.Random(seed)
    received = []
    for bid in bids:
        if not math.isfinite(bid["cost"]) or bid["cost"] < 0:
            raise ValueError("invalid bid")
        if rng.random() < delivery_probability and delay <= deadline:
            received.append(bid)
    selected, vehicles, jobs = [], set(), set()
    for bid in sorted(received, key=lambda x: (x["cost"], x["vehicle"], x["job"])):
        if bid["vehicle"] not in vehicles and bid["job"] not in jobs:
            selected.append(bid)
            vehicles.add(bid["vehicle"])
            jobs.add(bid["job"])
    return selected


def merge_samples(samples):
    """Average distinct observations by cell after removing identity repeats."""
    seen, cells = {}, {}
    for sample in samples:
        key = sample["vehicle"], sample["sequence"]
        record = sample["cell"], sample["value"]
        if not math.isfinite(record[1]):
            raise ValueError("nonfinite sample")
        if key in seen:
            if seen[key] != record:
                raise ValueError("conflicting observation identity")
            continue
        seen[key] = record
        cells.setdefault(record[0], []).append(record[1])
    return {cell: sum(values)/len(values) for cell, values in cells.items()}


def example():
    bids = [dict(vehicle="west", job="west-sensor", cost=10),
            dict(vehicle="east", job="east-sensor", cost=12),
            dict(vehicle="west", job="east-sensor", cost=25)]
    samples = [dict(vehicle="west", sequence=0, cell="grid-1", value=34),
               dict(vehicle="east", sequence=0, cell="grid-1", value=36)]
    return {
        "profiles": PROFILES,
        "bids_received_in_time": auction(bids, 1, 0.5, 1, seed=4),
        "bids_delayed": auction(bids, 1, 2, 1, seed=4),
        "bids_lost": auction(bids, 0, 0.5, 1, seed=4),
        "sample_map": merge_samples(samples),
        "avoidance": avoid([0, 0], [1, 0], [5, -5], [0, 1], 10, 2, True),
        "no_communication": avoid([0, 0], [1, 0], [5, -5], [0, 1], 10, 2, False),
        "docked_energy_j": charge(10, 100, 4, 0, 4, 1),
    }


if __name__ == "__main__":
    print(json.dumps(example(), indent=2, allow_nan=False))
