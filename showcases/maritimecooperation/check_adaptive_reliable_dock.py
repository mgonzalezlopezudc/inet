# SPDX-License-Identifier: LGPL-3.0-or-later
"""Check adaptive charging decisions, energy integration and reliable dock exchanges."""

from collections import Counter
import json
import math
from pathlib import Path
import sys

from check_cooperation import NANO, Trajectory
from check_energy_shared_dock import duration, steps, energy_case, shared_case
from check_fleet import signal
from check_cooperation import read


REQUEST, GRANT, ARRIVAL, CONFIRMATION, RELEASE, CANCEL, QUEUED, GRANT_ACK, RELEASE_ACK, CANCEL_ACK = range(1, 11)
IDLE, REQUESTED, APPROACHING, ALIGNING, AWAITING_CONFIRMATION, CHARGING, DEPARTING, COMPLETE, TIMED_OUT, CLEARING, MISSION_OUTBOUND, MISSION_RETURN, MISSION_COMPLETE, MISSION_REFUSED = range(14)
ADAPTIVE = {"AdaptiveFixed", "AdaptiveCharge", "AdaptivePartial", "AdaptiveInsufficientClearance", "AdaptiveNoNeed", "AdaptiveSufficient",
            "AdaptivePriorityFixed", "AdaptivePriority", "AdaptivePriorityMargin", "AdaptivePriorityQueueCap",
            "AdaptiveRoundingGuard", "AdaptiveExactEnergyGuard", "AdaptivePositiveRemainder"}
RELIABLE = {"ReliableGrantOff", "ReliableGrantOn", "ReliableConfirmationOff", "ReliableConfirmationOn",
            "ReliableReleaseOff", "ReliableReleaseOn", "ReliableTerminalAckLoss", "ReliableExhaustion",
            "ReliableCrash", "ReliablePriorityCancel", "ReliablePriorityCancelOff", "ReliablePrioritySynchronizedRetries", "ReliableStationRestart"}


def near(actual, expected, tolerance=1e-7):
    assert math.isclose(actual, expected, rel_tol=0, abs_tol=tolerance), (actual, expected)


def packets(data, host, direction):
    module = host + ".app[0]"
    kinds = signal(data, module, "dockMessage" + direction)
    raw = data.get((module, "packet" + direction + ":vector(packetBytes)"), [])
    assert len(kinds) == len(raw), (module, direction, kinds, raw)
    result = []
    for (time, kind), (raw_time, size) in zip(kinds, raw):
        assert time == raw_time and (size == 65 or kind == CONFIRMATION and size == 73), (module, time, kind, size)
        result.append((time, int(kind), int(size)))
    return result


def state_times(states, value):
    return [time for time, state in states if state == value]


def build_path(data, host, origin, berth, approach, departure, mission, home, end, crash=None):
    module = host + ".app[0]"
    states = signal(data, module, "dockState")
    sends, receives = packets(data, host, "Sent"), packets(data, host, "Received")
    destinations = {APPROACHING: approach, ALIGNING: berth, DEPARTING: approach,
                    CLEARING: departure, MISSION_OUTBOUND: mission, MISSION_RETURN: home}
    commands = []
    for time, state in states:
        if state in destinations:
            assert destinations[state] is not None, (host, time, state)
            prior = Trajectory(origin, 2, commands, end)
            if state == APPROACHING:
                assert any(t == time and kind == GRANT for t, kind, _ in receives)
            elif state in (ALIGNING, CLEARING, MISSION_RETURN):
                assert prior.reached and abs(prior.reached[-1] - time) <= 1, (host, time, state, prior.reached)
            commands.append((time, destinations[state]))
        elif state in (AWAITING_CONFIRMATION, COMPLETE, MISSION_COMPLETE):
            prior = Trajectory(origin, 2, commands, end)
            assert prior.reached and abs(prior.reached[-1] - time) <= 1, (host, time, state, prior.reached)
            if state in (AWAITING_CONFIRMATION, COMPLETE):
                expected_kind = ARRIVAL if state == AWAITING_CONFIRMATION else RELEASE
                assert any(t == time and kind == expected_kind for t, kind, _ in sends)
        elif state == CHARGING:
            assert any(t == time and kind == CONFIRMATION for t, kind, _ in receives)
        elif state in (TIMED_OUT, IDLE):
            commands.append((time, None))
    if crash is not None:
        commands.append((crash, None))
    return Trajectory(origin, 2, commands, end), states


def check_path(data, host, station, probe, path, berth, end):
    expected_time = list(range(0, end+1, 50_000_000))
    for prefix, trajectory in (("first", Trajectory(berth, 2, [], end)), ("second", path)):
        for axis, coordinate in enumerate("XY"):
            actual = signal(data, probe, prefix + coordinate)
            assert [t for t, _ in actual] == expected_time, (host, coordinate)
            for time, value in actual:
                near(value, trajectory.state(time)[0][axis])
    actual = signal(data, probe, "separation")
    assert [t for t, _ in actual] == expected_time
    for time, value in actual:
        near(value, math.dist(berth, path.state(time)[0]))
    actual = signal(data, host + ".mobility", "waypointReached")
    assert len(actual) == len(path.reached), (host, actual, path.reached)
    assert all(abs(t-u) <= 1 and value == 1 for (t, value), u in zip(actual, path.reached))


def integrate_energy(data, host, path, initial, capacity, hotel, propulsion, end, extra_times):
    module, storage = host + ".app[0]", host + ".energyStorage"
    charge = signal(data, module, "chargingPower")
    generated = steps(charge)
    radio = steps(signal(data, host + ".wlan[0].radio.energyConsumer", "powerConsumption"))
    expected_vehicle = {0: hotel}
    for i, (start, _, _, length) in enumerate(path.segments):
        if length:
            finish = min(start + length, path.segments[i+1][0] if i+1 < len(path.segments) else end)
            expected_vehicle[start] = hotel + propulsion
            expected_vehicle[finish] = hotel
    shutdown = state_times(signal(data, module, "dockState"), IDLE)
    for time in shutdown:
        expected_vehicle[time] = 0
    vehicle = steps(signal(data, module, "vehiclePower"), hotel)
    total = steps(signal(data, storage, "powerConsumption"))
    actual_generated = steps(signal(data, storage, "powerGeneration"))
    battery = signal(data, storage, "residualEnergyCapacity")
    times = sorted(set(radio) | set(generated) | set(expected_vehicle) | set(vehicle) | set(total) |
                   set(actual_generated) | {t for t, _ in battery} | set(extra_times) | {end})
    def at(series, time):
        return series[max(t for t in series if t <= time)]
    trace = {}
    energy, consumed, produced, previous = initial, 0, 0, 0
    for t in times:
        span = (t-previous)/NANO
        used = (at(radio, previous) + at(expected_vehicle, previous))*span
        added = at(generated, previous)*span
        energy = min(capacity, max(0, energy + added - used))
        trace[t] = energy
        consumed += used
        produced += added
        near(at(vehicle, t), at(expected_vehicle, t), 1e-8)
        near(at(total, t), at(expected_vehicle, t) + at(radio, t), 1e-8)
        near(at(actual_generated, t), at(generated, t), 1e-8)
        previous = t
    for t, value in battery:
        near(value, trace[t], 2e-6)
    for time in shutdown:
        near(trace[time], 0, 2e-6)
    return trace, consumed, produced


def verify_transmissions(data, station, hosts, paths, berth):
    """Every receipt corresponds to an earlier same-kind packet and geometric propagation."""
    sent = {host: packets(data, host, "Sent") for host in (station, *hosts)}
    received = {host: packets(data, host, "Received") for host in (station, *hosts)}
    sources = {}
    for receiver, events in received.items():
        candidates = hosts if receiver == station else [station]
        used = Counter()
        for time, kind, size in events:
            matching = Counter()
            for sender in candidates:
                mobile = receiver if sender == station else sender
                for t, sent_kind, sent_size in sent[sender]:
                    if sent_kind != kind or sent_size != size or t >= time:
                        continue
                    position = paths[mobile].state(t)[0]
                    # Constant propagation plus serialization at 10 kbit/s.
                    expected = t + 150_400_000 + size*800_000 + round(math.dist(position, berth)/1500*NANO)
                    if abs(time-expected) <= 2:
                        matching[(sender, t, kind, size)] += 1
            assert len(matching) == 1, (receiver, time, kind, matching)
            match, count = next(iter(matching.items()))
            used[match] += 1
            assert used[match] <= count, (receiver, time, match)
            sources[receiver, time, kind, size] = match[0]
    return sent, received, sources


def verify_retries(data, host, retry_interval=NANO):
    module = host + ".app[0]"
    events = packets(data, host, "Sent")
    previous_retry = None
    for time, ordinal in signal(data, module, "dockRetry"):
        assert ordinal in (1, 2)
        kinds = {kind for t, kind, _ in events if t == time}
        assert len(kinds) == 1, (host, time, kinds)
        kind = next(iter(kinds))
        assert any(t == time-retry_interval and previous == kind for t, previous, _ in events), (host, time, kind)
        consecutive = previous_retry is not None and previous_retry[0] == time-retry_interval and previous_retry[2] == kind
        assert ordinal == (previous_retry[1]+1 if consecutive else 1), (host, time, ordinal, previous_retry)
        previous_retry = (time, ordinal, kind)


def adaptive_measure(data, host, station, probe, origin, berth, approach, departure,
                     initial, capacity, start, lease, end, radio_budget, max_charge, queue_cap, margin):
    mission, home = (20, origin[1]), origin
    path, states = build_path(data, host, origin, berth, approach, departure, mission, home, end)
    check_path(data, host, station, probe, path, berth, end)
    module = host + ".app[0]"
    available = signal(data, module, "chargeAvailableEnergy")
    target = signal(data, module, "chargeTargetEnergy")
    chosen = signal(data, module, "selectedChargeDuration")
    limits = signal(data, module, "chargeTimeLimit")
    mission_available = signal(data, module, "missionEnergyAvailable")
    trace, consumed, produced = integrate_energy(data, host, path, initial, capacity, 0.2, 2, end,
                                                [t for t, _ in available + mission_available])
    for time, value in mission_available:
        near(value, trace[time], 2e-6)
    required_samples = signal(data, module, "missionEnergyRequired")
    assert [t for t, _ in required_samples] == [t for t, _ in mission_available]
    for (time, required), (_, remaining) in zip(required_samples, mission_available):
        position = path.state(time)[0]
        travel_time = duration(position, mission) + duration(mission, home)
        near(required, travel_time/NANO*(2+0.2+radio_budget)+8)
        if time in state_times(states, MISSION_OUTBOUND):
            assert remaining >= required
    assert [t for t, _ in available] == [t for t, _ in target] == [t for t, _ in chosen] == [t for t, _ in limits]
    assert len(available) <= 1, (host, available)
    if available:
        confirmed, current = available[0]
        near(current, trace[confirmed], 2e-6)
        received = packets(data, host, "Received")
        confirmation = [size for t, kind, size in received if t == confirmed and kind == CONFIRMATION]
        assert len(confirmation) == 1, (host, confirmed, confirmation)
        travel_time = duration(berth, approach) + duration(approach, departure) + duration(departure, mission) + duration(mission, home)
        required = travel_time/NANO*(2+0.2+radio_budget) + 8 + margin
        near(target[0][1], required)
        net = 8-0.2-radio_budget
        clearance = duration(berth, approach) + duration(approach, departure)
        lease_limit = (start+lease-confirmed-clearance-1)/NANO
        allowed = min(max_charge, lease_limit, queue_cap if confirmation[0] == 73 else math.inf)
        near(limits[0][1], allowed, 2e-9)
        deficit = max(0, min(required, capacity)-current)
        expected = min(math.ceil(deficit/net*NANO)/NANO, allowed)
        near(chosen[0][1], max(0, expected), 2e-9)
        power = signal(data, module, "chargingPower")
        if expected > 0:
            assert len(power) == 2 and power[0] == (confirmed, 8) and power[1][1] == 0, (host, power)
            near((power[1][0]-confirmed)/NANO, expected, 2e-9)
            assert state_times(states, CHARGING) == [confirmed]
            assert state_times(states, DEPARTING) == [power[1][0]] or state_times(states, MISSION_REFUSED)
        else:
            assert not power and not state_times(states, CHARGING)
            assert state_times(states, DEPARTING) == [confirmed]
    else:
        assert not signal(data, module, "chargingPower"), (host, states)
    completed = state_times(states, MISSION_COMPLETE)
    for time in completed:
        assert trace[time] >= 8, (host, time, trace[time])
    print(host, "charge duration (s)", [round(v, 9) for _, v in chosen], "completed (s)",
          [t/NANO for t in completed], "charged (J)", round(produced, 6), "final (J)", round(trace[end], 6))
    return path, states, chosen, produced, trace[end]


def adaptive_case(name, data):
    if name in {"AdaptiveRoundingGuard", "AdaptiveExactEnergyGuard", "AdaptivePositiveRemainder"}:
        return rounded_guard_case(name, data)
    if name == "AdaptiveFixed":
        return energy_case("EnergyMission", data)
    if name == "AdaptivePriorityFixed":
        return shared_case("SharedDockEnergyPriority", data)
    shared = name.startswith("AdaptivePriority")
    station = "dock" if shared else "first"
    hosts = [f"vehicle[{i}]" for i in range(3)] if shared else ["second"]
    origins = [(0, 4), (0, -4), (0, -8)] if shared else [(0, 4)]
    berth = (19, 0) if name == "AdaptiveNoNeed" else (10, 0)
    approach = (berth[0]-3, 0)
    initial = 145 if name == "AdaptiveNoNeed" else 70 if name == "AdaptiveSufficient" else 30
    capacity = 200 if name == "AdaptiveNoNeed" else 100
    radio_budget = 5 if name == "AdaptiveNoNeed" else 0.15
    max_charge = 2 if name == "AdaptivePartial" else 1 if name == "AdaptiveInsufficientClearance" else 20
    queue_cap = 2 if name == "AdaptivePriorityQueueCap" else math.inf
    end = (80 if shared else 65 if name == "AdaptiveInsufficientClearance" else 40)*NANO
    results = {}
    print(name)
    for i, (host, origin) in enumerate(zip(hosts, origins)):
        results[host] = adaptive_measure(data, host, station, f"probe[{i}]" if shared else "probe", origin,
                                        berth, approach, (35, 0) if name == "AdaptiveInsufficientClearance" else (approach[0], origin[1]), initial, capacity,
                                        (0.5+i)*NANO, (60 if shared or name == "AdaptiveInsufficientClearance" else 30)*NANO, end, radio_budget, max_charge, queue_cap,
                                        5 if name == "AdaptivePriorityMargin" else 0)
    paths = {host: result[0] for host, result in results.items()}
    sent, received, sources = verify_transmissions(data, station, hosts, paths, berth)
    if not shared:
        verify_station(data, station, hosts, sent, received, sources, (60 if name == "AdaptiveInsufficientClearance" else 30)*NANO)
        states, chosen = results["second"][1:3]
        if name == "AdaptivePartial":
            assert state_times(states, MISSION_REFUSED) and not state_times(states, MISSION_COMPLETE)
            near(chosen[0][1], 2)
        elif name == "AdaptiveInsufficientClearance":
            assert state_times(states, MISSION_REFUSED) and not state_times(states, DEPARTING)
            assert not state_times(states, COMPLETE) and not any(kind == RELEASE for _, kind, _ in sent["second"])
            assert state_times(signal(data, "first.app[0]", "dockState"), 0) == [60_500_000_000]
            near(chosen[0][1], 1)
        elif name == "AdaptiveSufficient":
            assert not sent["second"] and state_times(states, MISSION_COMPLETE)
        else:
            assert state_times(states, MISSION_COMPLETE), states
            if name == "AdaptiveNoNeed":
                assert chosen == [(chosen[0][0], 0)], chosen
            else:
                assert 0 < chosen[0][1] < 6, chosen
    else:
        verify_station(data, station, hosts, sent, received, sources, 60*NANO)
        completed = [i for i, host in enumerate(hosts) if state_times(results[host][1], MISSION_COMPLETE)]
        assert completed == ([1] if name == "AdaptivePriorityQueueCap" else [0, 2]), (name, completed)
        if name == "AdaptivePriorityQueueCap":
            assert any(size == 73 for _, kind, size in sent[station] if kind == CONFIRMATION)
            assert any(result[2] and result[2][0][1] == 2 for result in results.values())
    return results


def rounded_guard_case(name, data):
    initial = {"AdaptiveRoundingGuard": 0.667, "AdaptiveExactEnergyGuard": 0.668,
               "AdaptivePositiveRemainder": 0.669}[name]
    module = "second.app[0]"
    start, leg = 500_000_000, 334_000_000
    successful = initial > 0.668
    assert signal(data, module, "missionEnergyRequired") == [(start, 0.668)]
    near(signal(data, module, "missionEnergyAvailable")[0][1], initial)
    assert not packets(data, "second", "Sent") and not packets(data, "first", "Sent")
    assert not signal(data, module, "chargingPower")
    states = [(start, MISSION_OUTBOUND), (start+leg, MISSION_RETURN), (start+2*leg, MISSION_COMPLETE)] if successful else [(start, MISSION_REFUSED)]
    assert signal(data, module, "dockState") == states
    actual = signal(data, "second.mobility", "waypointReached")
    assert actual == ([(start+leg, 1), (start+2*leg, 1)] if successful else [])
    for t, position in signal(data, "probe", "secondX"):
        expected = max(0, 1-abs(t-start-leg)/leg) if successful else 0
        near(position, expected)
    for _, position in signal(data, "probe", "secondY"):
        near(position, 0)
    for t, energy in signal(data, "second.energyStorage", "residualEnergyCapacity"):
        spent = max(0, min(t-start, 2*leg))/NANO if successful else 0
        near(energy, initial-spent, 1e-8)
    print(name, "required (J)", 0.668, "initial (J)", initial, "mission completed", successful,
          "remaining (J)", round(initial-(0.668 if successful else 0), 6))
    return successful, initial-(0.668 if successful else 0)


def verify_station(data, station, hosts, sent, received, sources, lease):
    states = signal(data, station + ".app[0]", "dockState")
    previous = 0
    owner = None
    for index, (time, state) in enumerate(states):
        assert (previous, state) in ((0, 1), (1, 2), (1, 0), (2, 0)), (station, time, previous, state)
        if state == 1:
            assert any(t == time and kind == GRANT for t, kind, _ in sent[station])
            following_releases = [t for t, value in states[index+1:] if value == 0]
            assert following_releases, (station, time, "reservation never released")
            following = following_releases[0]
            grants = {host for host in hosts for t, kind, _ in received[host] if kind == GRANT and time < t < following}
            requests = {sources[station, t, kind, size] for t, kind, size in received[station] if t == time and kind == REQUEST}
            assert len(grants | requests) == 1, (station, time, grants, requests)
            owner = next(iter(grants | requests))
        elif state == 2:
            assert any(t == time and kind == ARRIVAL and sources[station, t, kind, size] == owner
                       for t, kind, size in received[station])
            assert any(t == time and kind == CONFIRMATION for t, kind, _ in sent[station])
        elif state == 0:
            request = next(t for t, kind, _ in sent[owner] if kind == REQUEST)
            released = any(t == time and kind in (RELEASE, CANCEL) and sources[station, t, kind, size] == owner
                           for t, kind, size in received[station])
            assert released or time == request+lease, (station, owner, time, request+lease)
            owner = None
        previous = state
    assert previous == 0, states
    queue = signal(data, station + ".app[0]", "queueLength")
    assert all(0 <= length <= len(hosts)-1 for _, length in queue)
    if queue:
        assert queue[-1][1] == 0
    for time, kind, size in sent[station]:
        if kind == CONFIRMATION and size == 73:
            assert next((length for t, length in reversed(queue) if t <= time), 0) > 0, (time, queue)


def reliable_case(name, data):
    mission = name.startswith("ReliablePriority")
    shared = mission or name == "ReliableStationRestart"
    station = "dock" if shared else "first"
    hosts = [f"vehicle[{i}]" for i in range(3)] if shared else ["second"]
    origins = [(0, 4), (0, -4), (0, -8)] if shared else [(0, 4)]
    berth, approach = (10, 0), (7, 0)
    end = (80 if mission else 65 if shared else 25)*NANO
    crash = 9*NANO if name == "ReliableCrash" else None
    paths, states_by_host, energies = {}, {}, {}
    for i, (host, origin) in enumerate(zip(hosts, origins)):
        path, states = build_path(data, host, origin, berth, approach, (7, origin[1]) if shared else None,
                                  (20, origin[1]) if mission else None, origin if mission else None, end, crash)
        check_path(data, host, station, f"probe[{i}]" if shared else "probe", path, berth, end)
        paths[host] = path
        states_by_host[host] = states
        if shared:
            trace, _, energy = integrate_energy(data, host, path, 30 if mission else 25,
                                                 100 if mission else 50, 0.2 if mission else 0.1,
                                                 2 if mission else 0.5, end, [])
            energies[host] = energy, trace[end]
        else:
            power = signal(data, host + ".app[0]", "chargingPower")
            battery = signal(data, host + ".energyStorage", "residualEnergyCapacity")
            assert len(power) in (0, 2), power
            for time, value in battery:
                charged = 3*max(0, min(time, power[1][0])-power[0][0])/NANO if power else 0
                near(value, min(50, 25+charged), 1e-6)
            energies[host] = 3*(power[1][0]-power[0][0])/NANO if power else 0, battery[-1][1]
    sent, received, sources = verify_transmissions(data, station, hosts, paths, berth)
    for host in (station, *hosts):
        interval = NANO
        if name in {"ReliablePriorityCancel", "ReliablePriorityCancelOff"}:
            interval = {"vehicle[1]": 800_000_000, "vehicle[2]": 1_400_000_000}.get(host, NANO)
        verify_retries(data, host, interval)
    verify_station(data, station, hosts, sent, received, sources, (60 if shared else 20)*NANO)
    station_states = signal(data, station + ".app[0]", "dockState")
    if not shared:
        states = states_by_host["second"]
        charge = state_times(states, CHARGING)
        complete = state_times(states, COMPLETE)
        release = state_times(station_states, 0)
        retries = signal(data, "second.app[0]", "dockRetry") + signal(data, "first.app[0]", "dockRetry")
        assert len(charge) <= 1 and len(complete) <= 1 and len(release) == 1, (name, states, station_states)
        if name.endswith("Off"):
            assert not retries
            if name != "ReliableReleaseOff":
                assert not charge and not complete and state_times(states, TIMED_OUT) == [20_500_000_000]
            else:
                assert complete and release == [20_500_000_000]
        elif name == "ReliableExhaustion":
            assert not charge and not complete and release == [20_500_000_000]
            assert len(signal(data, "first.app[0]", "dockRetry")) == 2
            assert len(signal(data, "second.app[0]", "dockRetry")) == 2
        elif name == "ReliableCrash":
            assert charge and not complete and release == [20_500_000_000]
            assert signal(data, "second.app[0]", "chargingPower")[-1] == (crash, 0)
            assert all(t < crash for t, _, _ in sent["second"])
        else:
            assert len(charge) == len(complete) == 1 and release[0] < 20_500_000_000 and retries
            near(energies["second"][0], 15)
            if name == "ReliableGrantOn":
                assert sum(kind == GRANT for _, kind, _ in sent[station]) >= 2
            elif name == "ReliableConfirmationOn":
                assert sum(kind == ARRIVAL for _, kind, _ in sent["second"]) >= 2
                assert sum(kind == CONFIRMATION for _, kind, _ in sent[station]) >= 2
            elif name == "ReliableReleaseOn":
                assert sum(kind == RELEASE for _, kind, _ in sent["second"]) >= 2
                assert sum(kind == RELEASE for _, kind, _ in received[station]) == 1
            elif name == "ReliableTerminalAckLoss":
                assert sum(kind == RELEASE for _, kind, _ in received[station]) >= 2
                assert sum(kind == RELEASE_ACK for _, kind, _ in sent[station]) >= 2
                assert sum(kind == RELEASE_ACK for _, kind, _ in received["second"]) == 1
    elif name == "ReliableStationRestart":
        grants = state_times(station_states, 1)
        releases = state_times(station_states, 0)
        assert len(grants) == len(releases) == 3 and grants[1] > releases[0] > 10*NANO
        assert all(state_times(states, COMPLETE) for states in states_by_host.values())
    elif name == "ReliablePrioritySynchronizedRetries":
        assert any(kind == CANCEL for _, kind, _ in received[station]), (name, received[station])
        assert any(kind == CANCEL_ACK for _, kind, _ in sent[station]), (name, sent[station])
        assert not any(kind == CANCEL_ACK for _, kind, _ in received["vehicle[1]"])
        assert not any(kind == RELEASE_ACK for _, kind, _ in received["vehicle[2]"])
        assert state_times(station_states, 0)[-1] == 62_500_000_000
    elif name == "ReliablePriorityCancelOff":
        assert not any(kind == CANCEL for _, kind, _ in received[station])
        assert state_times(station_states, 0)[-1] == 62_500_000_000
    else:
        assert any(kind == CANCEL_ACK for _, kind, _ in received["vehicle[1]"])
        assert any(kind == RELEASE_ACK for _, kind, _ in received["vehicle[2]"])
        assert state_times(station_states, 0)[-1] < 62_500_000_000
        assert len(signal(data, "vehicle[1].app[0]", "dockRetry")) >= 1
        assert len(signal(data, "vehicle[2].app[0]", "dockRetry")) >= 1
    print(name, "station state transitions", [(t/NANO, state) for t, state in station_states],
          "client completions", {host: state_times(states, COMPLETE) for host, states in states_by_host.items()},
          "retry counts", {host: len(signal(data, host + ".app[0]", "dockRetry")) for host in (station, *hosts)},
          "charged/final energy (J)", energies)
    return states_by_host, energies


def check(*roots, complete=False):
    data = {}
    for root in roots:
        for result in json.loads((root / "results.json").read_text()):
            assert result["status"] == 0 and "error" not in result, result
            name = result["config"]
            assert name not in data and name in ADAPTIVE | RELIABLE, name
            data[name] = read(root / result["directory"])
    assert data, "No matching result configurations"
    if complete:
        assert data.keys() == ADAPTIVE | RELIABLE, ("Incomplete campaign", (ADAPTIVE | RELIABLE) - data.keys())
    results = {}
    for name, run in data.items():
        results[name] = adaptive_case(name, run) if name in ADAPTIVE else reliable_case(name, run)
    return data, results


if __name__ == "__main__":
    check(*(Path(arg) for arg in sys.argv[1:] if arg != "--complete"), complete="--complete" in sys.argv)
