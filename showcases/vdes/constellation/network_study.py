#!/usr/bin/env python3
"""Explore queued maritime traffic over sampled, shared contact resources."""
# SPDX-License-Identifier: LGPL-3.0-or-later

import argparse
from collections import defaultdict
import json
import math
from pathlib import Path

from generate_leo_pass import RE_KM, elevation_deg, ground_ecef_m, sat_ecef_m


def received_power_dbm(distance_m, frequency_hz, power_dbm, gains_db=0, loss_db=0):
    """Free-space path loss with experiment-supplied gain and excess loss."""
    if distance_m <= 0 or frequency_hz <= 0:
        raise ValueError("distance and frequency must be positive")
    return power_dbm + gains_db - loss_db - 20 * math.log10(
        4 * math.pi * distance_m * frequency_hz / 299792458)


def distance(a, b):
    return math.dist(a, b)


def earth_clear(a, b):
    """Test whether a satellite-to-satellite segment clears the spherical Earth."""
    direction = [y - x for x, y in zip(a, b)]
    length_squared = sum(d * d for d in direction)
    if length_squared == 0:
        return False
    fraction = max(0, min(1, -sum(x * d for x, d in zip(a, direction)) / length_squared))
    closest = [x + fraction * d for x, d in zip(a, direction)]
    return math.hypot(*closest) > RE_KM * 1000


def position(node, time):
    if node["type"] == "satellite":
        return sat_ecef_m(time, node["altitude_km"], node["inclination_deg"],
                          node["raan_deg"], node["phase_deg"])
    return ground_ecef_m(node["latitude_deg"], node["longitude_deg"])


def angular_separation(a, b):
    denominator = math.hypot(*a) * math.hypot(*b)
    if not denominator:
        raise ValueError("zero-length direction")
    return math.degrees(math.acos(max(-1, min(1, sum(x*y for x, y in zip(a, b)) / denominator))))


def available(link, nodes, time, positions):
    """Return whether a configured contact and its instantaneous budget permit a transfer."""
    if not any(start <= time < end for start, end in link["windows"]):
        return False
    src, dst = nodes[link["from"]], nodes[link["to"]]
    a, b = positions[link["from"]], positions[link["to"]]
    if src["type"] == dst["type"] == "satellite" and not earth_clear(a, b):
        return False
    if src["type"] == "satellite" and dst["type"] != "satellite":
        if elevation_deg(b, a) < link.get("min_elevation_deg", 0):
            return False
    if dst["type"] == "satellite" and src["type"] != "satellite":
        if elevation_deg(a, b) < link.get("min_elevation_deg", 0):
            return False
    beam = link.get("beam")
    if beam:
        if (src["type"] == "satellite") == (dst["type"] == "satellite"):
            raise ValueError("beam requires one satellite and one surface endpoint")
        satellite, ground = (a, b) if src["type"] == "satellite" else (b, a)
        center = ground_ecef_m(beam["latitude_deg"], beam["longitude_deg"])
        boresight = [x-y for x, y in zip(center, satellite)]
        direction = [x-y for x, y in zip(ground, satellite)]
        if angular_separation(boresight, direction) > beam["half_angle_deg"]:
            return False
    length = max(1.0, distance(a, b))
    if length > link.get("max_distance_m", float("inf")):
        return False
    # The sea contribution and terrain loss are declared link-budget inputs.
    gain = link.get("antenna_gain_db", 0) + link.get("sea_gain_db", 0)
    power = received_power_dbm(length, link["frequency_hz"], link["power_dbm"],
                               gain, link.get("terrain_loss_db", 0))
    return power >= link["sensitivity_dbm"]


def forecast(route, packet, lookup, nodes, duration):
    """Earliest arrival on an explicit route, ignoring contention and queueing."""
    time = packet["created_s"]
    for source, target in zip(route, route[1:]):
        edge = lookup[source, target]
        if packet["bytes"] > edge["bytes_per_slot"]:
            return None
        while time < min(duration, packet["deadline_s"]):
            pos = {name: position(node, time) for name, node in nodes.items()}
            if available(edge, nodes, time, pos):
                time += 1
                break
            time += 1
        else:
            return None
    return time if time < packet["deadline_s"] and time < duration else None


def simulate(config):
    """Forward whole packets in one-second slots over explicit routes.

    Eligibility, packet order, buffer admission and resource use are logged.
    A transfer reaches its next queue at the following second.
    """
    duration = config["duration_s"]
    if not isinstance(duration, int) or duration <= 0:
        raise ValueError("duration must be a positive whole number of seconds")
    nodes = config["nodes"]
    links = config["links"]
    if not nodes or any(n["type"] not in ("satellite", "surface", "ground") for n in nodes.values()):
        raise ValueError("invalid nodes")
    if any(not isinstance(n.get("queue_packets", 100), int) or n.get("queue_packets", 100) < 0
           for n in nodes.values()):
        raise ValueError("invalid queue capacity")
    if len({(e["from"], e["to"]) for e in links}) != len(links):
        raise ValueError("use distinct node pairs for parallel links")
    lookup = {(e["from"], e["to"]): e for e in links}
    capacities = config["resource_capacity"]
    if any(not isinstance(v, int) or v < 0 for v in capacities.values()):
        raise ValueError("invalid resource capacity")
    for edge in links:
        if edge["from"] not in nodes or edge["to"] not in nodes or edge["from"] == edge["to"]:
            raise ValueError("invalid link endpoint")
        if not isinstance(edge["bytes_per_slot"], int) or edge["bytes_per_slot"] <= 0:
            raise ValueError("invalid link capacity")
        if any(resource not in capacities for resource in edge.get("resources", [])):
            raise ValueError("unknown resource")
        if len(set(edge.get("resources", []))) != len(edge.get("resources", [])):
            raise ValueError("link repeats a resource")
        for field in ("frequency_hz", "power_dbm", "sensitivity_dbm"):
            if not math.isfinite(edge[field]) or (field == "frequency_hz" and edge[field] <= 0):
                raise ValueError("invalid link budget")
        if any(not math.isfinite(edge.get(field, 0)) for field in
               ("antenna_gain_db", "sea_gain_db", "terrain_loss_db", "min_elevation_deg")):
            raise ValueError("invalid link budget")
        if "beam" in edge:
            beam = edge["beam"]
            if not (-90 <= beam["latitude_deg"] <= 90 and -180 <= beam["longitude_deg"] <= 180 and
                    0 < beam["half_angle_deg"] <= 90 and 0 <= beam["interference_radius_deg"] <= 180 and
                    isinstance(beam["channel"], str) and beam["channel"]):
                raise ValueError("invalid beam geometry")
        if any(not (isinstance(start, int) and isinstance(end, int) and 0 <= start < end <= duration)
               for start, end in edge["windows"]):
            raise ValueError("invalid contact window")
    queues = {node: [] for node in nodes}
    arrivals = defaultdict(list)
    events = []
    offered = {}
    for original in config["packets"]:
        packet = dict(original)
        identity = packet["id"]
        routes = packet.get("routes", [packet.get("route", [])])
        if not isinstance(identity, str) or not identity or identity in offered or not routes or any(len(route) < 2 or
                any(n not in nodes for n in route) for route in routes):
            raise ValueError("invalid or duplicate packet identity or route")
        if any(route[0] != routes[0][0] or route[-1] != routes[0][-1] for route in routes):
            raise ValueError("alternative routes must share endpoints")
        if any((a, b) not in lookup for route in routes for a, b in zip(route, route[1:])):
            raise ValueError("packet route has no matching link")
        if not (isinstance(packet["created_s"], int) and 0 <= packet["created_s"] < duration and
                isinstance(packet["deadline_s"], int) and packet["created_s"] < packet["deadline_s"] and
                isinstance(packet["bytes"], int) and packet["bytes"] > 0):
            raise ValueError("invalid packet times or size")
        forecasts = [(value, index, route) for index, route in enumerate(routes)
                     if (value := forecast(route, packet, lookup, nodes, duration)) is not None]
        # Keep the first route as a control even if the forecast sees no contact.
        packet["route"] = min(forecasts)[2] if forecasts else routes[0]
        events.append(dict(time_s=packet["created_s"], packet=identity, event="route_selected",
                           route=packet["route"], forecast_arrival_s=min(forecasts)[0] if forecasts else None))
        offered[identity] = packet
        arrivals[packet["created_s"]].append((packet, 0))

    delivered, discarded = {}, {}
    for time in range(duration):
        for packet, hop in arrivals[time]:
            identity, node = packet["id"], packet["route"][hop]
            if time >= packet["deadline_s"]:
                discarded[identity] = "expired"
                events.append(dict(time_s=time, packet=identity, event="expired", node=node))
            elif hop == len(packet["route"]) - 1:
                delivered[identity] = time
                events.append(dict(time_s=time, packet=identity, event="delivered", node=node))
            elif len(queues[node]) >= nodes[node].get("queue_packets", 100):
                discarded[identity] = "queue_full"
                events.append(dict(time_s=time, packet=identity, event="queue_full", node=node))
            else:
                queues[node].append((packet, hop))
                events.append(dict(time_s=time, packet=identity, event="queued", node=node))
        for node, queue in queues.items():
            alive = []
            for packet, hop in queue:
                if time >= packet["deadline_s"]:
                    discarded[packet["id"]] = "expired"
                    events.append(dict(time_s=time, packet=packet["id"], event="expired", node=node))
                else:
                    alive.append((packet, hop))
            queues[node] = alive
        pos = {name: position(node, time) for name, node in nodes.items()}
        remaining = dict(capacities)
        used_links = set()
        candidates = []
        for node, queue in queues.items():
            for packet, hop in queue:
                edge = lookup[node, packet["route"][hop + 1]]
                if packet["bytes"] <= edge["bytes_per_slot"] and available(edge, nodes, time, pos):
                    priority = config.get("priorities", {}).get(packet["class"], 0)
                    candidates.append((-priority, packet["created_s"], packet["id"], node, packet, hop, edge))
        selected = []
        for _, _, identity, node, packet, hop, edge in sorted(candidates):
            key = edge["from"], edge["to"]
            resources = edge.get("resources", [])
            if key in used_links or any(remaining[r] <= 0 for r in resources):
                continue
            used_links.add(key)
            for resource in resources:
                remaining[resource] -= 1
            selected.append((identity, node, packet, hop, edge))
        collisions = set()
        for i, first in enumerate(selected):
            beam = first[4].get("beam")
            if not beam:
                continue
            for j in range(i + 1, len(selected)):
                other = selected[j][4].get("beam")
                if not other or beam["channel"] != other["channel"]:
                    continue
                p = ground_ecef_m(beam["latitude_deg"], beam["longitude_deg"])
                q = ground_ecef_m(other["latitude_deg"], other["longitude_deg"])
                if angular_separation(p, q) <= max(beam["interference_radius_deg"], other["interference_radius_deg"]):
                    collisions.update((i, j))
        for i, (identity, node, packet, hop, edge) in enumerate(selected):
            if i in collisions:
                events.append(dict(time_s=time, packet=identity, event="interference",
                                   node=node, destination=edge["to"]))
                continue
            queues[node].remove((packet, hop))
            events.append(dict(time_s=time, packet=identity, event="transmitted",
                               node=node, destination=edge["to"], technology=edge["technology"]))
            arrivals[time + 1].append((packet, hop + 1))
    events.sort(key=lambda event: event["time_s"])
    return dict(delivered=delivered, discarded=discarded,
                retained=sorted(p["id"] for q in queues.values() for p, _ in q),
                in_flight=sorted(p["id"] for p, _ in arrivals[duration]),
                offered=len(offered), events=events)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("scenario", type=Path)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    result = simulate(json.loads(args.scenario.read_text()))
    args.output.write_text(json.dumps(result, indent=2, allow_nan=False) + "\n")
    print(f"{len(result['delivered'])}/{result['offered']} packets delivered")


if __name__ == "__main__":
    main()
