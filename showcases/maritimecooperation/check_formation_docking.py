# SPDX-License-Identifier: LGPL-3.0-or-later
"""Verify formation kinematics, dock packet ordering and battery energy."""
import json
import math
from pathlib import Path
import sys

from check_cooperation import NANO, Trajectory, check_samples, read
from check_observations import estimates, vector


FORMATION = {
    "FormationTriangle", "FormationLine", "FormationSurvey",
    "FormationHoldLast", "FormationBlackout", "FormationStale",
}
DOCKING = {
    "Docking", "DockingCapacity", "DockingShortLease", "DockingLostGrant",
    "DockingLostConfirmation", "DockingDepartureTooLate", "DockingLostRelease",
    "DockingCrashCharging",
}
OFFSETS = {
    "FormationLine": [(-4, 0), (-8, 0)],
    "FormationSurvey": [(0, -5), (0, 5)],
}


def formation(name, data):
    offsets = OFFSETS.get(name, [(-4, -3), (-4, 3)])
    end = 20 * NANO
    leader = Trajectory((0, 0), 1, [(500000000, (30, 0))], end)
    sends = data["leader.app[0]", "packetSent:vector(packetBytes)"]
    assert sends == [(500000000 + 2 * i * NANO, 32) for i in range(10)]
    accepted = [t for t, _ in sends if name != "FormationStale" and
                not (name == "FormationBlackout" and 7 * NANO <= t < 13 * NANO)]
    errors, paths = [], []
    for i, (origin, offset) in enumerate(zip([(-6, -5), (-8, 5)], offsets)):
        host = f"follower[{i}]"
        module = f"{host}.app[0]"
        ages = vector(data, module, "reportAge")
        fixes = estimates(data, module)
        assert len(ages) == len(fixes) == len(accepted)
        assert not data[module, "packetSent:vector(packetBytes)"]
        previous = None
        commands, validity = [], []
        for sent, (received, age), (fix_time, fix) in zip(accepted, ages, fixes):
            assert received == fix_time and abs(age - (received - sent) / NANO) < 1e-12
            position, _ = leader.state(sent)
            if previous is None or received - previous >= 3 * NANO:
                if previous is not None:
                    commands.append((previous + 3 * NANO, None))
                    validity.append((previous + 3 * NANO, 0))
                validity.append((received, 1))
                velocity = 0
            else:
                velocity = 0 if name == "FormationHoldLast" else 1
            estimate = (position[0] + velocity * age, position[1], -10)
            assert math.dist(fix, estimate) < 1e-7
            commands.append((received, (estimate[0] + velocity + offset[0], estimate[1] + offset[1])))
            previous = sent
        assert vector(data, module, "estimateValid") == validity
        follower = Trajectory(origin, 2, commands, end)
        for sent, (received, _) in zip(accepted, ages):
            distance = math.dist(leader.state(sent)[0], follower.state(sent)[0])
            assert abs(received - sent - 176000000 - round(distance / 1500 * NANO)) <= 1
        # Reuse the two-vehicle trajectory checker with the matching probe.
        pair = {}
        for axis in "XY":
            for vehicle in ("first", "second"):
                signal = f"{vehicle}{axis}:vector"
                pair["probe", signal] = data[f"probe[{i}]", signal]
        pair["probe", "separation:vector"] = data[f"probe[{i}]", "separation:vector"]
        for role, name_in_network in (("first", "leader"), ("second", host)):
            pair[f"{role}.mobility", "waypointReached:vector"] = data.get(
                (f"{name_in_network}.mobility", "waypointReached:vector"), [])
        check_samples(pair, [leader, follower], end)
        for t, _ in data[f"probe[{i}]", "secondX:vector"]:
            leader_position, _ = leader.state(t)
            position, _ = follower.state(t)
            errors.append(math.dist(position, tuple(a + b for a, b in zip(leader_position, offset))))
        paths.append(follower)
    rmse = math.sqrt(sum(e * e for e in errors) / len(errors))
    separation = min(math.dist(paths[0].state(t)[0], paths[1].state(t)[0])
                     for t in range(0, end + 1, 50000000))
    print(name, "slot RMSE (m)", f"{rmse:.6f}", "min follower separation (m)", f"{separation:.6f}")
    return rmse


def equal_timed(actual, expected):
    assert len(actual) == len(expected), (actual, expected)
    assert all(abs(t - u) <= 1 and v == w for (t, v), (u, w) in zip(actual, expected)), (actual, expected)


def docking(name, data):
    station, vehicle = "first.app[0]", "second.app[0]"
    end = (40 if name == "DockingLostGrant" else 25) * NANO
    request = 500000000
    initial, berth, approach = (0, 4), (10, 0), (7, 0)
    airtime = 202400000  # 65-byte packet at 10 kbit/s plus fixed overhead
    initial_delay = airtime + round(math.dist(initial, berth) / 1500 * NANO)
    client_states = [(request, 1)]
    dock_states = [(request + initial_delay, 1)]
    client_sends = [(request, 65)]
    dock_sends = [(request + initial_delay, 65)]
    client_receives = []
    dock_receives = [(request + initial_delay, 65)]
    commands, power = [], []
    if name == "DockingLostGrant":
        request += 20 * NANO
        client_states.extend([(request, 8), (request, 1)])
        dock_states.extend([(request, 0), (request + initial_delay, 1)])
        client_sends.append((request, 65))
        dock_sends.append((request + initial_delay, 65))
        dock_receives.append((request + initial_delay, 65))
    lease = (7 if name == "DockingShortLease" else 12 if name == "DockingDepartureTooLate" else 20) * NANO
    deadline = request + lease
    grant = request + 2 * initial_delay
    approach_arrival = grant + math.ceil(math.dist(initial, approach) / 2 * NANO)
    berth_arrival = approach_arrival + 1500000000
    arrival_report = berth_arrival + airtime
    confirmation = arrival_report + airtime
    client_receives.append((grant, 65))
    client_states.extend([(grant, 2), (approach_arrival, 3), (berth_arrival, 4)])
    dock_states.append((arrival_report, 2))
    commands.extend([(grant, approach), (approach_arrival, berth)])
    client_sends.append((berth_arrival, 65))
    dock_receives.append((arrival_report, 65))
    dock_sends.append((arrival_report, 65))
    charge_end = confirmation + 5 * NANO
    depart_end = charge_end + 1500000000
    final_energy = 25
    if name == "DockingLostConfirmation":
        client_states.append((deadline, 8))
        dock_states.append((deadline, 0))
    elif name in ("DockingShortLease", "DockingDepartureTooLate"):
        client_receives.append((confirmation, 65))
        client_states.append((confirmation, 8))
        dock_states.append((deadline, 0))
    elif name == "DockingCrashCharging":
        client_receives.append((confirmation, 65))
        client_states.extend([(confirmation, 5), (9 * NANO, 0)])
        power = [(confirmation, 3), (9 * NANO, 0)]
        final_energy += 3 * (9 * NANO - confirmation) / NANO
        dock_states.append((deadline, 0))
    else:
        client_receives.append((confirmation, 65))
        client_states.extend([(confirmation, 5), (charge_end, 6), (depart_end, 7)])
        power = [(confirmation, 3), (charge_end, 0)]
        commands.append((charge_end, approach))
        client_sends.append((depart_end, 65))
        if name == "DockingLostRelease":
            dock_states.append((deadline, 0))
        else:
            release = depart_end + airtime + 2000000
            dock_states.append((release, 0))
            dock_receives.append((release, 65))
        final_energy = 30 if name == "DockingCapacity" else 40
    for actual, expected in (
        (vector(data, station, "dockState"), dock_states),
        (vector(data, vehicle, "dockState"), client_states),
        (vector(data, vehicle, "chargingPower"), power),
        (data[station, "packetSent:vector(packetBytes)"], dock_sends),
        (data[vehicle, "packetSent:vector(packetBytes)"], client_sends),
        (data[station, "packetReceived:vector(packetBytes)"], dock_receives),
        (data[vehicle, "packetReceived:vector(packetBytes)"], client_receives),
    ):
        equal_timed(actual, expected)
    check_samples(data, [Trajectory(berth, 2, [], end), Trajectory(initial, 2, commands, end)], end)
    energy = vector(data, "second.energyStorage", "residualEnergyCapacity")
    assert energy and abs(energy[-1][1] - final_energy) < 1e-6
    capacity = 30 if name == "DockingCapacity" else 50
    for time, value in energy:
        charged = 3 * max(0, min(time, power[-1][0]) - power[0][0]) / NANO if power else 0
        assert abs(value - min(capacity, 25 + charged)) < 1e-6
    print(name, "last vehicle state", client_states[-1][1], "energy (J)", f"{final_energy:.6f}")


def check(root):
    results = json.loads((root / "results.json").read_text())
    assert sorted(result["config"] for result in results) == sorted(FORMATION | DOCKING)
    data, rmse = {}, {}
    for result in results:
        assert result["status"] == 0 and "error" not in result, result
        name = result["config"]
        data[name] = read(root / result["directory"])
        if name in FORMATION:
            rmse[name] = formation(name, data[name])
        else:
            docking(name, data[name])
    assert rmse["FormationTriangle"] < rmse["FormationHoldLast"]
    return data


if __name__ == "__main__":
    check(Path(sys.argv[1]))
