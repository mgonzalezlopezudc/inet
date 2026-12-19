#!/usr/bin/env python3
"""Explore event-driven adaptation with a reproducible underwater link abstraction."""
import argparse
import json
import math
import random


def estimate_clock(samples):
    """Estimate remote clock offset and rate from simulation-time reference pairs."""
    if len(samples) < 2:
        raise ValueError("two timestamp pairs are required")
    if any(not all(math.isfinite(v) for v in sample) for sample in samples):
        raise ValueError("timestamps must be finite")
    mx = sum(x for x, _ in samples) / len(samples)
    my = sum(y for _, y in samples) / len(samples)
    spread = sum((x - mx) ** 2 for x, _ in samples)
    if spread == 0:
        raise ValueError("reference times must differ")
    rate = sum((x - mx) * (y - my) for x, y in samples) / spread
    if rate <= 0:
        raise ValueError("clock rate must be positive")
    return my - rate * mx, rate


def timestamp_exchange(start, distance, sound_speed, offset, rate, processing):
    """Return ideal reference-clock and remote-clock timestamps for one exchange."""
    if not all(math.isfinite(v) for v in (start, distance, sound_speed, offset, rate, processing)):
        raise ValueError("exchange values must be finite")
    if min(start, distance, processing) < 0 or sound_speed <= 0 or rate <= 0:
        raise ValueError("invalid exchange")
    propagation = distance / sound_speed
    return (start, offset + rate * (start + propagation),
            offset + rate * (start + propagation + processing),
            start + 2 * propagation + processing)


def range_from_exchange(exchange, rate, sound_speed):
    t1, t2, t3, t4 = exchange
    if rate <= 0 or sound_speed <= 0 or t4 < t1 or t3 < t2:
        raise ValueError("invalid timestamps or units")
    travel = (t4 - t1) - (t3 - t2) / rate
    if travel < -1e-12:
        raise ValueError("remote processing exceeds round trip")
    return max(0, travel) * sound_speed / 2


def estimate_remote_rate(exchanges):
    """Fit RTT against remote turnaround, assuming constant propagation."""
    offset, slope = estimate_clock([(t3-t2, t4-t1) for t1, t2, t3, t4 in exchanges])
    if offset < -1e-12:
        raise ValueError("estimated propagation cannot be negative")
    return 1 / slope


def position_from_ranges(anchors):
    """Solve 2D position from at least three non-collinear anchor ranges."""
    if len(anchors) < 3:
        raise ValueError("three anchors required")
    if any(not all(math.isfinite(v) for v in sample) or sample[2] < 0 for sample in anchors):
        raise ValueError("invalid anchor")
    x0, y0, r0 = anchors[0]
    aa = ab = bb = ac = bc = 0.
    for x, y, r in anchors[1:]:
        if not all(math.isfinite(v) for v in (x, y, r)) or r < 0:
            raise ValueError("invalid anchor")
        a, b = 2 * (x - x0), 2 * (y - y0)
        c = r0*r0 - r*r + x*x - x0*x0 + y*y - y0*y0
        aa += a*a
        ab += a*b
        bb += b*b
        ac += a*c
        bc += b*c
    det = aa*bb - ab*ab
    if det <= 1e-12 * aa * bb:
        raise ValueError("anchor geometry is singular")
    return ((ac*bb-bc*ab)/det, (bc*aa-ac*ab)/det)


def choose_relay(neighbors, uncertainty_limit, cost_multiplier=1):
    """Choose the furthest eligible forwarder using link and energy costs."""
    candidates = [n for n in neighbors if n["depth"] < 100 and n["uncertainty"] <= uncertainty_limit
                  and n["energy"] >= n["cost"] * cost_multiplier and n["probability"] > 0]
    return min(candidates, key=lambda n: ((n["depth"] + 15 * (1 - n["probability"]) +
                                            n["cost"] / n["energy"]), n["id"]), default=None)


def run(seed, adaptive=True, count=30):
    if count <= 0:
        raise ValueError("count must be positive")
    rng = random.Random(seed)
    # Each record has independent pre-sampled draws so both policies see the same conditions.
    draws = [[rng.random() for _ in range(3)] for _ in range(count)]
    neighbors = [
        dict(id="west", depth=45, uncertainty=2, energy=30., cost=0.5, probability=.90),
        dict(id="east", depth=35, uncertainty=2, energy=30., cost=0.8, probability=.75),
    ]
    delivered = sent = 0
    mode, failures, successes = "aloha", 0, 0
    events = []
    for i, randoms in enumerate(draws):
        now = i * 5.
        # A periodic beacon refreshes both neighbors. An outage removes east.
        available = [n for n in neighbors if not (50 <= now < 90 and n["id"] == "east")]
        # Clock pairs have a fixed 1% synthetic rate error and a 2 s offset.
        offset, rate = estimate_clock([(now, 2 + 1.01 * now), (now + 1, 2 + 1.01 * (now + 1))])
        corrected = (2 + 1.01 * (now + .1) - offset) / rate
        # Three known anchors and one relay cooperate on a two-way range fix.
        anchors = [(0., 0.), (100., 0.), (0., 100.), (100., 100.)]
        position = (30., 40.)
        ranges = []
        for index, (x, y) in enumerate(anchors):
            distance = math.hypot(position[0] - x, position[1] - y)
            exchange = timestamp_exchange(now + index * .5, distance, 1500., offset, rate, .1)
            ranges.append((x, y, range_from_exchange(exchange, rate, 1500.)))
        fix = position_from_ranges(ranges)
        if adaptive and mode == "aloha" and failures >= 2:
            mode, failures, successes = "reserved", 0, 0
        elif adaptive and mode == "reserved" and successes >= 4:
            mode, failures, successes = "aloha", 0, 0
        forwarder = choose_relay(available, 5, 1.3 if mode == "reserved" else 1)
        if forwarder is None:
            events.append(dict(time=now, event="no_forwarder", mode=mode))
            continue
        # The channel offers three attempts, with one pre-sampled variate per attempt.
        # A reservation reduces collision probability at the expense of extra energy.
        probability = forwarder["probability"] * (.65 if mode == "aloha" else .95)
        cost = forwarder["cost"] * (1.3 if mode == "reserved" else 1)
        success = False
        for draw in randoms:
            if forwarder["energy"] < cost:
                break
            forwarder["energy"] -= cost
            sent += 1
            if draw < probability:
                success = True
                break
        delivered += int(success)
        failures = 0 if success else failures + 1
        successes = successes + 1 if success else 0
        events.append(dict(time=now, event="delivered" if success else "failed",
                           mode=mode, relay=forwarder["id"], clock_error_s=corrected-(now+.1),
                           position_error_m=math.dist(fix, position)))
    return dict(seed=seed, offered=count, delivered=delivered, attempts=sent,
                remaining_energy_j={n["id"]: round(n["energy"], 6) for n in neighbors}, events=events)


class Neighbors:
    """Keep the last received beacon for each identity, with half-open validity."""
    def __init__(self, lifetime):
        if not math.isfinite(lifetime) or lifetime <= 0:
            raise ValueError("neighbor lifetime must be finite and positive")
        self.lifetime = lifetime
        self.latest = {}

    def beacon(self, identity, timestamp):
        if not identity or not math.isfinite(timestamp) or timestamp < 0:
            raise ValueError("invalid beacon")
        if identity in self.latest and timestamp < self.latest[identity]:
            raise ValueError("beacon time moved backwards")
        self.latest[identity] = timestamp

    def available(self, timestamp):
        if not math.isfinite(timestamp) or timestamp < 0:
            raise ValueError("invalid query time")
        return sorted(identity for identity, last in self.latest.items()
                      if last <= timestamp < last + self.lifetime)


def forward(record, now, table, relays, outcomes, delivered, reserved=False):
    """Try eligible live relays in order and stop after the first delivery."""
    if record in delivered:
        return []
    events = []
    available = table.available(now)
    remaining = [relay for relay in relays if relay["id"] in available]
    multiplier = 1.3 if reserved else 1
    while remaining:
        relay = choose_relay(remaining, 5, multiplier)
        if relay is None:
            break
        if relay["id"] not in outcomes or not isinstance(outcomes[relay["id"]], bool):
            raise ValueError("each attempted relay needs a Boolean delivery outcome")
        cost = relay["cost"] * multiplier
        relay["energy"] -= cost
        success = outcomes[relay["id"]]
        events.append({"relay": relay["id"], "success": success, "energy_j": relay["energy"]})
        if success:
            delivered.add(record)
            break
        remaining.remove(relay)
    return events


def cooperative_example():
    """A discovered relay fails, its peer succeeds, then supplies a position fix."""
    table = Neighbors(5)
    table.beacon("east", 0)
    table.beacon("west", 0)
    table.beacon("west", 4)
    relays = [dict(id="east", depth=35, uncertainty=2, energy=3., cost=1., probability=.75),
              dict(id="west", depth=45, uncertainty=2, energy=3., cost=1., probability=.9)]
    delivered = set()
    events = forward((42, 0), 4, table, relays, {"east": False, "west": True}, delivered, True)
    # First node obtains its own fix from three fixed anchors.
    first_position = (0., 100.)
    fixed_anchors = [(0., 0.), (100., 0.), (100., 100.)]
    first_fix = position_from_ranges([(x, y, math.dist((x, y), first_position))
                                      for x, y in fixed_anchors])
    # A peer combines two fixed anchors with that previously computed fix.
    target = (30., 40.)
    anchors = [(0., 0.), (100., 0.), first_fix]
    physical_anchors = [(0., 0.), (100., 0.), first_position]
    measurements = [(x, y, math.dist(actual, target))
                    for (x, y), actual in zip(anchors, physical_anchors)]
    fix = position_from_ranges(measurements)
    return dict(beacons_at_4=table.available(4), beacons_at_5=table.available(5),
                attempts=events, delivered=len(delivered), first_fix=list(first_fix), peer_fix=list(fix))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--seed", type=int, default=0)
    parser.add_argument("--count", type=int, default=30)
    args = parser.parse_args()
    result = {policy: run(args.seed, policy == "adaptive", args.count)
              for policy in ("fixed", "adaptive")}
    result["cooperative"] = cooperative_example()
    print(json.dumps(result, indent=2, allow_nan=False))


if __name__ == "__main__":
    main()
