# SPDX-License-Identifier: LGPL-3.0-or-later
"""Verify the dock schedule, survey trajectories and electrical energy balance."""
from bisect import bisect_right
import json
import math
from pathlib import Path
import sys

from check_cooperation import NANO, Trajectory, check_samples, read
from check_formation_docking import equal_timed
from check_observations import vector


ENERGY = {"EnergyMission", "EnergyMissionUnaware", "EnergyMissionSufficient",
          "EnergyMissionRefused", "EnergyMissionInsufficientCharge"}
SHARED = {"SharedDockFifo", "SharedDockPriority", "SharedDockQueueExpiry",
          "SharedDockQueueOverflow", "SharedDockLostGrant", "SharedDockEnergyMissions",
          "SharedDockEnergyPriority", "SharedDockEnergyLongChargeFifo", "SharedDockEnergyLongChargePriority"}
BERTH = (10, 0)
APPROACH = (7, 0)
AIRTIME = 202400000
GUARD = 20000000


def delay(position):
    return AIRTIME + round(math.dist(position, BERTH) / 1500 * NANO)


def duration(a, b):
    return math.ceil(math.dist(a, b) / 2 * NANO)


def maneuver(origin, grant, charge_seconds):
    """Derive the complete exchange from grant departure and geometry."""
    received = grant + delay(origin)
    entry = received + duration(origin, APPROACH)
    arrival = entry + duration(APPROACH, BERTH)
    confirmed = arrival + 2 * AIRTIME
    charge_end = confirmed + charge_seconds * NANO
    clear = charge_end + duration(BERTH, APPROACH)
    departure = (7, origin[1])
    complete = clear + duration(APPROACH, departure)
    states = [(received, 2), (entry, 3), (arrival, 4), (confirmed, 5),
              (charge_end, 6), (clear, 9), (complete, 7)]
    commands = [(received, APPROACH), (entry, BERTH), (charge_end, APPROACH), (clear, departure)]
    return states, commands, confirmed, charge_end, complete, arrival


def survey(commands, states, origin, start, from_position):
    target = (20, origin[1])
    reached = start + duration(from_position, target)
    finished = reached + duration(target, origin)
    states.extend([(start, 10), (reached, 11), (finished, 12)])
    commands.extend([(start, target), (reached, origin)])
    return finished


def steps(samples, initial=0):
    values = {0: initial}
    values.update(samples)
    return values


def energy_balance(data, host, initial, hotel, propulsion, trajectory, charge, end, crash=None):
    """Integrate independent motion plus recorded radio consumption and confirmed charge."""
    storage = host + ".energyStorage"
    module = host + ".app[0]"
    capacity = 100 if initial != 25 else 50
    radio = steps(data.get((host + ".wlan[0].radio.energyConsumer", "powerConsumption:vector"), []))
    vehicle = steps(vector(data, module, "vehiclePower"), hotel)
    expected_vehicle = {0: hotel}
    for i, (start, origin, destination, length) in enumerate(trajectory.segments):
        if length:
            finish = min(start + length, trajectory.segments[i + 1][0] if i + 1 < len(trajectory.segments) else end)
            expected_vehicle[start] = hotel + propulsion
            expected_vehicle[finish] = hotel
    if crash is not None:
        expected_vehicle[crash] = 0
    generation = steps(charge)
    actual_total = steps(vector(data, storage, "powerConsumption"))
    actual_generation = steps(vector(data, storage, "powerGeneration"))
    battery = vector(data, storage, "residualEnergyCapacity")
    timestamps = sorted(set(radio) | set(vehicle) | set(expected_vehicle) | set(generation) |
                        set(actual_total) | set(actual_generation) | {t for t, _ in battery} | {end})
    def at(series, time):
        keys = sorted(series)
        return series[keys[bisect_right(keys, time) - 1]]
    energy, previous, used, radio_used, produced = initial, 0, 0, 0, 0
    trace = {}
    for t in timestamps:
        span = (t - previous) / NANO
        consumed = at(expected_vehicle, previous) + at(radio, previous)
        generated = at(generation, previous)
        energy = min(capacity, max(0, energy + span * (generated - consumed)))
        used += span * consumed
        radio_used += span * at(radio, previous)
        produced += span * generated
        trace[t] = energy
        assert math.isclose(at(vehicle, t), at(expected_vehicle, t), abs_tol=1e-8), (host, t, vehicle, expected_vehicle)
        assert math.isclose(at(actual_total, t), at(expected_vehicle, t) + at(radio, t), abs_tol=1e-8)
        assert math.isclose(at(actual_generation, t), at(generation, t), abs_tol=1e-8)
        previous = t
    for t, value in battery:
        assert abs(value - trace[t]) < 2e-6, (host, t, value, trace[t])
    return trace, used, radio_used, produced


def trajectory_check(data, host, probe, path, end, station):
    pair = {}
    for label, node in (("first", station), ("second", host)):
        for axis in "XY":
            key = f"{label}{axis}:vector"
            pair["probe", key] = data[probe, key]
        pair[f"{label}.mobility", "waypointReached:vector"] = data.get((node + ".mobility", "waypointReached:vector"), [])
    pair["probe", "separation:vector"] = data[probe, "separation:vector"]
    check_samples(pair, [Trajectory(BERTH, 2, [], end), path], end)


def energy_case(name, data):
    host, module = "second", "second.app[0]"
    origin, start, end = (0, 4), 500000000, 40 * NANO
    initial = 70 if name == "EnergyMissionSufficient" else 16 if name == "EnergyMissionRefused" else 30
    states, commands, charge, crash = [], [], [], None
    requests, arrivals, station_states = [], [], []
    required = [(start, 55)]
    complete = None
    if name == "EnergyMissionRefused":
        states.append((start, 13))
    elif name in ("EnergyMissionSufficient", "EnergyMissionUnaware"):
        complete = survey(commands, states, origin, start, origin)
        if name == "EnergyMissionUnaware":
            crash = vector(data, module, "dockState")[-1][0]
            assert abs(crash - (start + (initial - 0.125) / 2.25 * NANO)) < 30
            states[-1] = (crash, 0)
            commands.append((crash, None))
            complete = None
    else:
        grant = start + delay(origin)
        charge_seconds = 2 if name == "EnergyMissionInsufficientCharge" else 6
        states, commands, charge_start, charge_end, cleared, arrival = maneuver(origin, grant, charge_seconds)
        states.insert(0, (start, 1))
        charge = [(charge_start, 8), (charge_end, 0)]
        requests = [(start, 65), (arrival, 65), (cleared, 65)]
        arrivals = [(grant + delay(origin), 65), (charge_start, 65)]
        station_states = [(grant, 1), (arrival + AIRTIME, 2), (cleared + delay((7, 4)), 0)]
        required.append((cleared, 46.775))
        if name == "EnergyMission":
            complete = survey(commands, states, origin, cleared, (7, 4))
        else:
            states.append((cleared, 13))
    equal_timed(vector(data, module, "dockState"), states)
    equal_timed(vector(data, module, "chargingPower"), charge)
    equal_timed(data[module, "packetSent:vector(packetBytes)"], requests)
    equal_timed(data[module, "packetReceived:vector(packetBytes)"], arrivals)
    equal_timed(vector(data, "first.app[0]", "dockState"), station_states)
    equal_timed(data["first.app[0]", "packetSent:vector(packetBytes)"],
                [(t, 65) for t, state in station_states if state in (1, 2)])
    equal_timed(data["first.app[0]", "packetReceived:vector(packetBytes)"], [(t, 65) for t, _ in station_states])
    equal_timed(vector(data, module, "missionEnergyRequired"), required)
    path = Trajectory(origin, 2, commands, end)
    trajectory_check(data, host, "probe", path, end, "first")
    trace, used, radio_used, produced = energy_balance(data, host, initial, 0.2, 2, path, charge, end, crash)
    for t, available in vector(data, module, "missionEnergyAvailable"):
        assert abs(available - trace[t]) < 2e-6
    if complete is not None:
        assert trace[complete] >= 8
    print(name, "complete (s)", complete / NANO if complete else None, "consumed (J)", round(used, 6),
          "radio (J)", round(radio_used, 6), "charged (J)", round(produced, 6), "final (J)", round(trace[end], 6))
    return complete, used, radio_used, produced, trace[end], trace.get(complete)


def shared_case(name, data):
    integrated = name.startswith("SharedDockEnergy")
    priority = "Priority" in name
    long_charge = "LongCharge" in name
    charge_seconds = 8 if long_charge else 6 if integrated else 3
    charge_power = 8 if integrated else 3
    end = (80 if integrated else 65) * NANO
    origins = [(0, 4), (0, -4), (0, -8)]
    starts = [500000000, 1500000000, 2500000000]
    request_arrivals = [start + delay(origin) for start, origin in zip(starts, origins)]
    order = [0, 2, 1] if priority else [0, 1, 2]
    if integrated or name in ("SharedDockQueueExpiry", "SharedDockQueueOverflow"):
        order = order[:2]
    aborted = set(range(3)) - set(order)
    pending_cancel = {}
    if integrated:
        pending_cancel[1 if priority else 2] = 35500000000 if priority else 23500000000
    timed_out = {2: starts[2] + (5 if name == "SharedDockQueueExpiry" else 35) * NANO} if aborted and not integrated else {}
    if name == "SharedDockLostGrant":
        timed_out[0] = starts[0] + 14 * NANO
    station_states, station_sends, station_receives = [], [], [(t, 65) for t in request_arrivals]
    waits, queue = [], [(request_arrivals[1], 1)]
    if name != "SharedDockQueueOverflow":
        queue.append((request_arrivals[2], 2))
    pending = 1 if name == "SharedDockQueueOverflow" else 2
    clients = {}
    grant = request_arrivals[0]
    for i in order:
        station_states.append((grant, 1))
        station_sends.append((grant, 65))
        waits.append((grant, (grant - request_arrivals[i]) / NANO))
        if i != 0:
            if name == "SharedDockQueueExpiry" and pending == 2:
                pending -= 1
                queue.append((timed_out[2], pending))
            pending -= 1
            queue.append((grant, pending))
        if i == 0 and name == "SharedDockLostGrant":
            release = timed_out[0]
            station_states.append((release, 0))
            grant = release + GUARD
            continue
        states, commands, charge_start, charge_end, cleared, arrival = maneuver(origins[i], grant, charge_seconds)
        states.insert(0, (starts[i], 1))
        charge = [(charge_start, charge_power), (charge_end, 0)]
        sends = [(starts[i], 65), (arrival, 65), (cleared, 65)]
        receives = [(grant + delay(origins[i]), 65), (charge_start, 65)]
        station_states.append((arrival + AIRTIME, 2))
        station_receives.append((arrival + AIRTIME, 65))
        station_sends.append((arrival + AIRTIME, 65))
        collision = integrated and priority and not long_charge and i == 2
        release = starts[i] + 60 * NANO if collision else cleared + delay((7, origins[i][1]))
        if not collision:
            station_receives.append((release, 65))
        station_states.append((release, 0))
        complete = None
        if integrated:
            if collision:
                states.append((cleared, 13))
            else:
                complete = survey(commands, states, origins[i], cleared, (7, origins[i][1]))
        clients[i] = states, commands, charge, sends, receives, complete, cleared
        grant = release + GUARD
    if pending_cancel:
        i, cancel = next(iter(pending_cancel.items()))
        # The six-second priority case has two transmissions 11.6 ms apart.
        # The station loses both and removes the queued request at its deadline.
        if priority and not long_charge:
            queue.append((starts[i] + 60 * NANO, 0))
        else:
            arrival = cancel + delay(origins[i])
            queue.append((arrival, 0))
            station_receives.append((arrival, 65))
    equal_timed(vector(data, "dock.app[0]", "dockState"), station_states)
    equal_timed(data["dock.app[0]", "packetSent:vector(packetBytes)"], station_sends)
    equal_timed(data["dock.app[0]", "packetReceived:vector(packetBytes)"], sorted(station_receives))
    equal_timed(vector(data, "dock.app[0]", "queueLength"), sorted(queue))
    for (t, value), (expected_t, expected) in zip(vector(data, "dock.app[0]", "reservationWait"), waits):
        assert abs(t - expected_t) <= 1 and abs(value - expected) < 1e-9
    assert len(vector(data, "dock.app[0]", "reservationWait")) == len(waits)
    served, completed, energy_results = [], [], []
    for i, origin in enumerate(origins):
        host, module = f"vehicle[{i}]", f"vehicle[{i}].app[0]"
        if i in clients:
            states, commands, charge, sends, receives, complete, cleared = clients[i]
            served.append(i)
            if complete:
                completed.append(i)
        else:
            states, commands, charge, sends, receives, complete, cleared = [(starts[i], 1)], [], [], [(starts[i], 65)], [], None, None
            if i in pending_cancel:
                states.append((pending_cancel[i], 13))
                sends.append((pending_cancel[i], 65))
            else:
                states.append((timed_out[i], 8))
        equal_timed(vector(data, module, "dockState"), states)
        equal_timed(vector(data, module, "chargingPower"), charge)
        equal_timed(data[module, "packetSent:vector(packetBytes)"], sends)
        equal_timed(data[module, "packetReceived:vector(packetBytes)"], receives)
        path = Trajectory(origin, 2, commands, end)
        trajectory_check(data, host, f"probe[{i}]", path, end, "dock")
        trace, used, radio, produced = energy_balance(data, host, 30 if integrated else 25,
                                                       0.2 if integrated else 0.1, 2 if integrated else 0.5,
                                                       path, charge, end)
        if integrated:
            assert trace[end] > 0
            required = [(starts[i], 55)] + ([(cleared, 46.775)] if cleared else [])
            equal_timed(vector(data, module, "missionEnergyRequired"), required)
            for t, value in vector(data, module, "missionEnergyAvailable"):
                assert abs(value - trace[t]) < 2e-6
            if i in pending_cancel:
                assert trace[pending_cancel[i]] < (math.dist(origin, APPROACH) + 3) / 2 * 2.35 + 8
            if complete:
                assert trace[complete] >= 8
            elif cleared:
                assert trace[cleared] < 46.775
        energy_results.append((used, radio, produced, trace[end], trace.get(complete)))
    print(name, "served", served, "completed surveys", completed, "waits (s)", [round(w, 6) for _, w in waits])
    return served, completed, waits, energy_results


def check(*roots):
    data, results = {}, {}
    for root in roots:
        for result in json.loads((root / "results.json").read_text()):
            assert result["status"] == 0 and "error" not in result, result
            name = result["config"]
            assert name not in data
            data[name] = read(root / result["directory"])
    assert set(data) == ENERGY | SHARED, set(data)
    for name in sorted(data):
        results[name] = energy_case(name, data[name]) if name in ENERGY else shared_case(name, data[name])
    return data, results


if __name__ == "__main__":
    check(*(Path(arg) for arg in sys.argv[1:]))
