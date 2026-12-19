#!/usr/bin/env python3
"""Compare simple constellation and ground-station populations."""
# SPDX-License-Identifier: LGPL-3.0-or-later
import argparse
import json

from network_study import simulate


def scenario(satellites, stations, horizon=240):
    if not 1 <= satellites <= 32 or not 1 <= stations <= 8 or horizon < 70:
        raise ValueError("use 1–32 satellites, 1–8 ground stations and at least 70 s")
    nodes = {
        "shore": dict(type="ground", latitude_deg=0, longitude_deg=0),
    }
    for i, longitude in enumerate((0, 10, 25, 85)):
        nodes[f"ship{i}"] = dict(type="surface", latitude_deg=0, longitude_deg=longitude)
    resources, links = {}, []
    def link(source, destination, name, frequency, gain, resource):
        return dict(from_=source, to=destination, technology=name, windows=[[0, horizon]],
                    frequency_hz=frequency, power_dbm=40, antenna_gain_db=gain,
                    sensitivity_dbm=-130, min_elevation_deg=10, bytes_per_slot=256,
                    resources=[resource])
    for i in range(satellites):
        name, beam = f"sat{i}", f"beam{i}"
        nodes[name] = dict(type="satellite", altitude_km=600, inclination_deg=0,
                           raan_deg=0, phase_deg=i * 360 / satellites)
        resources[beam] = 1
        for ship, longitude in enumerate((0, 10, 25, 85)):
            edge = link(f"ship{ship}", name, "VDE-SAT", 157e6, 10, beam)
            edge["from"] = edge.pop("from_")
            edge["beam"] = dict(latitude_deg=0, longitude_deg=longitude, half_angle_deg=25,
                                interference_radius_deg=5, channel=f"uplink{i % 2}")
            links.append(edge)
    for i in range(stations):
        station, resource = f"ground{i}", f"ground-radio{i}"
        nodes[station] = dict(type="ground", latitude_deg=0, longitude_deg=i * 85)
        resources[resource] = 1
        edge = link(station, "shore", "ground-backhaul", 2.4e9, 40, resource)
        edge["from"] = edge.pop("from_")
        links.append(edge)
        for j in range(satellites):
            beam = f"beam{j}"
            edge = link(f"sat{j}", station, "satellite-ground", 2.2e9, 40, beam)
            edge["from"] = edge.pop("from_")
            edge["resources"].append(resource)
            links.append(edge)
    packets = []
    for ship in range(4):
        routes = [[f"ship{ship}", f"sat{i}", f"ground{j}", "shore"]
                  for i in range(satellites) for j in range(stations)]
        for sequence in range(3):
            time = 60 + 15 * ship + 30 * sequence
            if time < horizon:
                packets.append(dict(id=f"ship{ship}-{sequence}", **{"class": "observation"},
                                    created_s=time, deadline_s=horizon, bytes=128, routes=routes))
    return dict(duration_s=horizon, nodes=nodes, links=links, resource_capacity=resources,
                priorities={"observation": 1}, packets=packets)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--satellites", nargs="+", type=int, default=[2, 4])
    parser.add_argument("--stations", nargs="+", type=int, default=[1, 2])
    parser.add_argument("--horizon-s", type=int, default=240)
    args = parser.parse_args()
    rows = []
    for n in args.satellites:
        for m in args.stations:
            setup = scenario(n, m, args.horizon_s)
            result = simulate(setup)
            created = {p["id"]: p["created_s"] for p in setup["packets"]}
            rows.append(dict(satellites=n, ground_stations=m, offered=result["offered"],
                             delivered=len(result["delivered"]),
                             delay_s=[time - created[identity]
                                      for identity, time in result["delivered"].items()]))
    print(json.dumps(rows, indent=2))


if __name__ == "__main__":
    main()
