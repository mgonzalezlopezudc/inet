# SPDX-License-Identifier: LGPL-3.0-or-later
"""Independently replay the fleet task and formation showcase decisions."""

from collections import Counter
from itertools import product
import json
import math
from pathlib import Path
import sys

from check_cooperation import NANO, Trajectory, read


def signal(data, module, name):
    # OMNeT++ omits the vector declaration when a signal never occurs.
    return data.get((module, name + ":vector"), [])


def between(events, start, end):
    return [(t, v) for t, v in events if start <= t < end]


def optimal_assignment(positions, tasks, budgets):
    """Exhaustive oracle: maximize cardinality, minimize cost, then ranks."""
    distances = [[math.dist(position, task) for task in tasks] for position in positions]
    unassigned = len(tasks)
    options = [[j for j, distance in enumerate(row) if budget < 0 or distance <= budget] + [unassigned]
               for row, budget in zip(distances, budgets)]
    candidates = []
    for assignments in product(*options):
        assigned = [task for task in assignments if task != unassigned]
        if len(assigned) != len(set(assigned)):
            continue
        # The wire format expresses nonnegative distances in integer millimetres.
        cost = sum(math.floor(distances[i][task] * 1000 + 0.5)
                   for i, task in enumerate(assignments) if task != unassigned)
        candidates.append((-len(assigned), cost, assignments))
    cardinality, cost, assignment = min(candidates)
    return tuple(task if task != unassigned else -1 for task in assignment), -cardinality, cost / 1000


def majority(votes, roster_size):
    candidates = Counter(votes)
    return next((candidate for candidate, number in candidates.items()
                 if candidate >= 0 and number > roster_size / 2), -1)


def validate_reception(events, sends, own_rank, start, deadline, positions, byte_count):
    """For each accepted peer report find exactly one earlier source departure."""
    reports = {}
    for time, rank in events:
        assert rank == int(rank) and rank in sends and rank != own_rank, (time, rank)
        assert rank not in reports, ("duplicate acceptance", own_rank, time, rank)
        departure = [(t, value) for t, value in sends[rank] if start <= t < time]
        assert len(departure) == 1 and time < deadline, (time, rank, departure)
        # 150.4 ms deterministic radio/stack overhead plus payload airtime,
        # and acoustic propagation at 1500 m/s. Vehicles hold during exchange.
        expected = departure[0][0] + 150400000 + byte_count * 800000 + round(
            math.dist(positions[own_rank], positions[int(rank)]) / 1500 * NANO)
        assert abs(time - expected) <= 1, (own_rank, rank, time, expected)
        reports[int(rank)] = time
    return reports


def waypoint_step(position, destination, distance):
    remaining = math.dist(position, destination)
    if remaining <= distance:
        return destination
    return tuple(origin + (target - origin) * distance / remaining
                 for origin, target in zip(position, destination))


def verify_samples(data, paths, pairs, sample_interval, end):
    """Compare independent constant-speed trajectories to probe samples."""
    minimum_separation = math.inf
    sample_times = list(range(0, end + 1, sample_interval))
    for module, first, second in pairs:
        for prefix, rank in (("first", first), ("second", second)):
            path = paths[rank]
            for axis, coordinate in enumerate("XY"):
                actual = signal(data, module, prefix + coordinate)
                assert [t for t, _ in actual] == sample_times, (module, prefix, coordinate)
                for t, value in actual:
                    expected = path.state(t)[0][axis]
                    assert math.isclose(value, expected, abs_tol=1e-7), (module, prefix, coordinate, t, value, expected)
        actual = signal(data, module, "separation")
        assert [t for t, _ in actual] == sample_times, module
        for t, value in actual:
            expected = math.dist(paths[first].state(t)[0], paths[second].state(t)[0])
            assert math.isclose(value, expected, abs_tol=1e-7), (module, t, value, expected)
            minimum_separation = min(minimum_separation, value)
    return minimum_separation


def verify_arrivals(data, hosts, paths):
    for host, path in zip(hosts, paths):
        actual = signal(data, host + ".mobility", "waypointReached")
        assert len(actual) == len(path.reached), (host, actual, path.reached)
        assert all(abs(time - expected) <= 1 and value == 1
                   for (time, value), expected in zip(actual, path.reached)), (host, actual, path.reached)


def packets(data, module, direction):
    return data.get((module, "packet" + direction + ":vector(packetBytes)"), [])


def check_packet_acceptance(data, module, events, byte_count):
    received = Counter(packets(data, module, "Received"))
    accepted = Counter((time, byte_count) for time, _ in events)
    assert accepted <= received, (module, accepted, received)


def replay_task(data, hosts, positions, speeds, tasks, budgets, epochs, slot,
                deadline, end, active, interruptions):
    modules = [host + ".app[0]" for host in hosts]
    count = len(hosts)
    commands = [[(t, None) for t in interruptions[i]] for i in range(count)]
    sends = {i: packets(data, module, "Sent") for i, module in enumerate(modules)}
    expected_sends = [[] for _ in hosts]
    expected_decisions = [[] for _ in hosts]
    metrics = []
    for round_index, start in enumerate(epochs):
        finish = start + deadline
        origins = [Trajectory(p, s, c, end).state(start)[0] for p, s, c in zip(positions, speeds, commands)]
        optimal, cardinality, cost = optimal_assignment(origins, tasks, budgets)
        selected = []
        selected_cost = 0
        arrivals = 0
        for i, module in enumerate(modules):
            if active(i, start):
                commands[i].append((start, None))
                for axis, coordinate in enumerate("XYZ"):
                    samples = between(signal(data, module, "round" + coordinate), start, start + 1)
                    assert len(samples) == 1 and math.isclose(samples[0][1], origins[i][axis], abs_tol=1e-7), (module, coordinate, samples, origins[i])
                send = start + slot * i
                if active(i, send):
                    expected_sends[i].append((send, 29))
                events = between(signal(data, module, "bidReceived"), start, finish)
                peers = validate_reception(events, sends, i, start, finish, origins, 29)
                check_packet_acceptance(data, module, events, 29)
                arrivals += len(peers)
                if active(i, finish):
                    choice = optimal[i] if len(peers) == count - 1 else -1
                    expected_decisions[i].append((finish, choice))
                    if choice >= 0:
                        commands[i].append((finish, tasks[choice]))
                        selected.append(choice)
                        selected_cost += math.dist(origins[i], tasks[choice])
        assert len(selected) == len(set(selected)), (round_index, selected)
        metrics.append((len(selected), cardinality, cost, arrivals, round(selected_cost, 6)))
    for i, module in enumerate(modules):
        assert sends[i] == expected_sends[i], (module, sends[i], expected_sends[i])
        assert signal(data, module, "taskSelected") == expected_decisions[i], (module, expected_decisions[i])
        assert Counter(packets(data, module, "Received")) == Counter(sends[i] + [
            (t, 29) for t, _ in signal(data, module, "bidReceived")]), module
    return [Trajectory(p, s, c, end) for p, s, c in zip(positions, speeds, commands)], metrics


def replay_formation(data, hosts, positions, speeds, offsets, objective, step, epochs,
                     slot, vote_phase, deadline, end, active, interruptions):
    modules = [host + ".app[0]" for host in hosts]
    count = len(hosts)
    commands = [[(t, None) for t in interruptions[i]] for i in range(count)]
    packets_sent = [packets(data, module, "Sent") for module in modules]
    heartbeats_sent = {i: [(t, v) for t, v in events if v == 30] for i, events in enumerate(packets_sent)}
    votes_sent = {i: signal(data, module, "voteSent") for i, module in enumerate(modules)}
    expected_sends = [[] for _ in hosts]
    expected_rounds = [[] for _ in hosts]
    expected_votes = [[] for _ in hosts]
    expected_decisions = [[] for _ in hosts]
    expected_commands = [[] for _ in hosts]
    metrics = []
    for round_index, start in enumerate(epochs):
        phase = start + vote_phase
        finish = start + deadline
        origins = [Trajectory(p, s, c, end).state(start)[0] for p, s, c in zip(positions, speeds, commands)]
        seen_heartbeats = {}
        ballots = {}
        leaders = []
        for i, module in enumerate(modules):
            if not active(i, start):
                continue
            commands[i].append((start, None))
            expected_rounds[i].append((start, round_index))
            for axis, coordinate in enumerate("XYZ"):
                samples = between(signal(data, module, "position" + coordinate), start, start + 1)
                assert len(samples) == 1 and math.isclose(samples[0][1], origins[i][axis], abs_tol=1e-7), (module, coordinate, samples, origins[i])
            heartbeat = start + slot * i
            vote = phase + slot * i
            if active(i, heartbeat):
                expected_sends[i].append((heartbeat, 30))
            events = between(signal(data, module, "heartbeatReceived"), start, phase)
            peers = validate_reception(events, heartbeats_sent, i, start, phase, origins, 30)
            check_packet_acceptance(data, module, events, 30)
            seen_heartbeats[i] = {i, *peers}
            if active(i, vote):
                candidate = min(seen_heartbeats[i])
                expected_votes[i].append((vote, candidate))
                expected_sends[i].append((vote, 7))
                ballots[i] = candidate
        for i, heartbeats in seen_heartbeats.items():
            module = modules[i]
            events = between(signal(data, module, "voteReceived"), phase, finish)
            peers = validate_reception(events, votes_sent, i, phase, finish, origins, 7)
            check_packet_acceptance(data, module, events, 7)
            assert set(peers) <= ballots.keys()
            if not active(i, finish):
                continue
            received_votes = [ballots[sender] for sender in peers] + [ballots[i]]
            chosen = majority(received_votes, count)
            if chosen not in heartbeats:
                chosen = -1
            expected_decisions[i].append((finish, chosen))
            leaders.append(chosen)
            if chosen >= 0:
                waypoint = waypoint_step(origins[chosen], objective, step)
                target = tuple(w + a - b for w, a, b in zip(waypoint, offsets[i], offsets[chosen]))
                expected_commands[i].append((finish, target))
                commands[i].append((finish, target))
        assert len({leader for leader in leaders if leader >= 0}) <= 1, (round_index, leaders)
        metrics.append((tuple(leaders), len(ballots), sum(len(p) - 1 for p in seen_heartbeats.values())))
    for i, module in enumerate(modules):
        assert packets_sent[i] == expected_sends[i], (module, packets_sent[i], expected_sends[i])
        assert votes_sent[i] == expected_votes[i], (module, votes_sent[i], expected_votes[i])
        assert signal(data, module, "roundStarted") == expected_rounds[i], (module, expected_rounds[i])
        assert signal(data, module, "leaderSelected") == expected_decisions[i], (module, expected_decisions[i])
        assert Counter(packets(data, module, "Received")) == Counter(packets_sent[i] + [
            (t, 30) for t, _ in signal(data, module, "heartbeatReceived")] + [
            (t, 7) for t, _ in signal(data, module, "voteReceived")]), module
        for axis, coordinate in enumerate("XYZ"):
            samples = signal(data, module, "commanded" + coordinate)
            assert [t for t, _ in samples] == [t for t, _ in expected_commands[i]], (module, coordinate)
            assert all(math.isclose(v, p[axis], abs_tol=1e-7) for (_, v), (_, p) in zip(samples, expected_commands[i]))
    return [Trajectory(p, s, c, end) for p, s, c in zip(positions, speeds, commands)], metrics


def all_pairs(count):
    return [(f"probe[{index}]", i, j) for index, (i, j) in enumerate(
        (i, j) for j in range(count) for i in range(j))]


TASK_CASES = {"FleetTaskNominal", "FleetTaskTie", "FleetTaskInfeasible", "FleetTaskCollision", "FleetTaskRecovery",
              "FleetTaskSurplus", "FleetTaskAsymmetricLoss", "FleetTaskCrashMoving", "FleetTaskBattery", "FleetTaskBatteryNoReserve"}
FORMATION_CASES = {"FleetFormationNominal", "FleetFormationLeaderCrash", "FleetFormationRejoin",
                   "FleetFormationMinority", "FleetFormationBlackout", "FleetFormationSplitVote"}


def task_case(name, data):
    count = 4 if name == "FleetTaskSurplus" else 3
    hosts = [f"vehicle[{i}]" for i in range(count)]
    positions = [(0, 0 if name == "FleetTaskTie" else 2*i, -10) for i in range(count)]
    tasks = [(10, 10*i, -10) for i in range(3)]
    budgets = [-1] * count
    if name == "FleetTaskInfeasible":
        budgets[2] = 1
    elif name in {"FleetTaskBattery", "FleetTaskBatteryNoReserve"}:
        energy = signal(data, "vehicle[2].energyStorage", "residualEnergyCapacity")
        assert energy and all(math.isclose(value, 20, abs_tol=1e-8) for _, value in energy), energy
        reserve = 5 if name == "FleetTaskBattery" else 0
        budgets[2] = (energy[0][1] - reserve) / 1  # 1 J/m estimated travel energy
    end = 28*NANO
    crash = name == "FleetTaskCrashMoving"
    paths, metrics = replay_task(data, hosts, positions, [2]*count, tasks, budgets,
                                 [NANO, 16*NANO], 0 if name == "FleetTaskCollision" else NANO//2,
                                 5*NANO//2 if count == 4 else 2*NANO, end,
                                 lambda i, t: not crash or i != 1 or t < 4*NANO or t >= 16*NANO,
                                 [[4*NANO] if crash and i == 1 else [] for i in range(count)])
    counts = [metric[0] for metric in metrics]
    expected = {"FleetTaskInfeasible": [2, 2], "FleetTaskCollision": [0, 0], "FleetTaskRecovery": [0, 3],
                "FleetTaskAsymmetricLoss": [1, 3]}
    assert counts == expected.get(name, [3, 3]), (name, counts)
    expected_arrivals = {"FleetTaskCollision": [0, 0], "FleetTaskRecovery": [0, 6], "FleetTaskAsymmetricLoss": [4, 6]}
    assert [metric[3] for metric in metrics] == expected_arrivals.get(name, [count*(count-1)]*2), (name, metrics)
    if name == "FleetTaskTie":
        assert [signal(data, host + ".app[0]", "taskSelected")[0][1] for host in hosts] == [0, 1, 2]
    if name in {"FleetTaskBattery", "FleetTaskBatteryNoReserve"}:
        expected_first = [0, 2, 1] if name == "FleetTaskBattery" else [0, 1, 2]
        assert [signal(data, host + ".app[0]", "taskSelected")[0][1] for host in hosts] == expected_first
    minimum = verify_samples(data, paths, all_pairs(count), NANO//20, end)
    verify_arrivals(data, hosts, paths)
    print(name, "per round (committed, optimal cardinality, rounded optimal cost m, accepted rows, committed distance m)", metrics,
          "minimum sampled separation (m)", f"{minimum:.6f}")
    return metrics


def formation_case(name, data):
    hosts = [f"node[{i}]" for i in range(3)]
    positions = [(0, 0, -10), (-4, -3, -10), (-4, 3, -10)]
    offsets = [(0, 0, 0), (-4, -3, 0), (-4, 3, 0)]
    crashed = {0, 1} if name == "FleetFormationMinority" else {0} if name in {"FleetFormationLeaderCrash", "FleetFormationRejoin"} else set()
    def active(i, t):
        return i not in crashed or t < 15*NANO or name == "FleetFormationRejoin" and t >= 36*NANO
    end = 50*NANO
    epochs = [t*NANO for t in range(1, 50, 10)]
    paths, metrics = replay_formation(data, hosts, positions, [2]*3, offsets, (50, 0, -10), 3,
                                     epochs, NANO, 4*NANO, 8*NANO, end, active,
                                     [[15*NANO] if i in crashed else [] for i in range(3)])
    decisions = [metric[0] for metric in metrics]
    assert decisions[0] == ((1, 1, 1) if name == "FleetFormationSplitVote" else (0, 0, 0)), (name, decisions)
    expected_heartbeats = {
        "FleetFormationLeaderCrash": [6, 6, 2, 2, 2],
        "FleetFormationRejoin": [6, 6, 2, 2, 6],
        "FleetFormationMinority": [6, 6, 0, 0, 0],
        "FleetFormationBlackout": [6, 0, 0, 6, 6],
        "FleetFormationSplitVote": [4, 6, 6, 6, 6],
    }
    assert [metric[2] for metric in metrics] == expected_heartbeats.get(name, [6]*5), (name, metrics)
    if name == "FleetFormationNominal":
        assert all(d == (0, 0, 0) for d in decisions), decisions
    elif name == "FleetFormationBlackout":
        assert decisions[1:3] == [(-1, -1, -1)]*2 and all(d == (0, 0, 0) for d in decisions[3:]), decisions
    elif name == "FleetFormationMinority":
        assert all(d == (-1,) for d in decisions[2:]), decisions
    elif name == "FleetFormationLeaderCrash":
        assert all(d == (1, 1) for d in decisions[2:]), decisions
    elif name == "FleetFormationRejoin":
        assert decisions[2] == (1, 1) and all(d == (0, 0, 0) for d in decisions[4:]), decisions
    elif name == "FleetFormationSplitVote":
        assert all(d == (0, 0, 0) for d in decisions[1:]), decisions
        assert metrics[0][2] == 4, metrics
        assert [signal(data, host + ".app[0]", "voteSent")[0][1] for host in hosts] == [0, 1, 1]
    minimum = verify_samples(data, paths, all_pairs(3), NANO//20, end)
    verify_arrivals(data, hosts, paths)
    # Relative slot error over cooperating pairs within a decision period.
    # Compare only peers who accepted the same nonnegative leader, and only
    # while both are operational. The error includes movement transients.
    square_errors = []
    for start in epochs:
        finish = start + 8*NANO
        for i in range(3):
            for j in range(i+1, 3):
                leader_i = dict(signal(data, hosts[i] + ".app[0]", "leaderSelected")).get(finish, -1)
                leader_j = dict(signal(data, hosts[j] + ".app[0]", "leaderSelected")).get(finish, -1)
                if leader_i < 0 or leader_i != leader_j:
                    continue
                for t in range(finish, min(start + 10*NANO, end) + 1, NANO//20):
                    if active(i, t) and active(j, t):
                        relative = tuple(a-b for a, b in zip(paths[i].state(t)[0], paths[j].state(t)[0]))
                        desired = tuple(a-b for a, b in zip(offsets[i], offsets[j]))
                        square_errors.append(math.dist(relative, desired)**2)
    rmse = math.sqrt(sum(square_errors) / len(square_errors)) if square_errors else 0
    print(name, "local decisions, voters and heartbeat acceptances per round", metrics,
          "minimum sampled separation (m)", f"{minimum:.6f}", "cooperating pair slot RMSE (m)", f"{rmse:.6f}")
    return metrics


def check(root):
    results = json.loads((root / "results.json").read_text())
    names = {r["config"] for r in results}
    assert names in (TASK_CASES, FORMATION_CASES, TASK_CASES | FORMATION_CASES), names
    assert len(names) == len(results), "Duplicate campaign configurations"
    data = {}
    for result in results:
        assert result["status"] == 0 and "error" not in result, result
        name = result["config"]
        data[name] = read(root / result["directory"])
        if name in TASK_CASES:
            task_case(name, data[name])
        else:
            formation_case(name, data[name])
    return data


if __name__ == "__main__":
    for argument in sys.argv[1:]:
        check(Path(argument))
