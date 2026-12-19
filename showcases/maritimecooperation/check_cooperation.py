# SPDX-License-Identifier: LGPL-3.0-or-later
"""Verify packet decisions and sampled trajectories against independent geometry."""
from decimal import Decimal
import json
import math
from pathlib import Path
import sys


NANO = 10**9
HOSTS = ("first", "second")
TASKS = {
    "TaskMatched": ((0, 0), (1, 1)),
    "TaskSwap": ((1, 1), (0, 0)),
    "TaskTie": ((0, 0), (1, 1)),
    "TaskCollision": ((-1, -1), (-1, -1)),
    "TaskLoss": ((0, 0), (-1, 1)),
    "TaskDeadline": ((-1,), (1,)),
    "TaskTick": ((0,), (1,)),
    "TaskCrashBeforeBid": ((-1, 0), (1,)),
    "TaskCrashMoving": ((0, 0), (1, 1)),
}
AVOIDANCE = {
    "AvoidanceYield", "AvoidanceDisabled", "AvoidanceStale", "AvoidanceParallel",
    "AvoidanceNoResume", "AvoidanceResumeAfterLoss",
}


def read(directory):
    vectors, ids = {}, {}
    for line in next(directory.glob("*.vec")).read_text().splitlines():
        fields = line.split()
        if not fields:
            continue
        if fields[0] == "vector":
            key = fields[2].split(".", 1)[1], fields[3]
            vectors[key] = []
            ids[fields[1]] = key
        elif fields[0] in ids:
            vectors[ids[fields[0]]].append((int(Decimal(fields[2]) * NANO), float(fields[3])))
    return vectors


class Trajectory:
    """Independent planar constant-speed command integration."""
    def __init__(self, initial, speed, commands, end):
        self.segments = [(0, initial, initial, 0)]
        self.reached = []
        self.pending = None
        for time, target in sorted(commands, key=lambda command: command[0]):
            self._finish_before(time)
            origin, _ = self.state(time)
            destination = origin if target is None else target
            duration = math.ceil(math.dist(origin, destination) / speed * NANO)
            self.segments.append((time, origin, destination, duration))
            if target is not None:
                # This time stays provisional until a later command interrupts it.
                self.pending = time + duration
        self._finish_before(end)

    def _finish_before(self, time):
        if self.pending is not None and self.pending <= time:
            self.reached.append(self.pending)
        self.pending = None

    def state(self, time):
        start, origin, target, duration = next(s for s in reversed(self.segments) if s[0] <= time)
        if duration == 0 or time >= start + duration:
            return target, (0, 0)
        fraction = (time - start) / duration
        return (tuple(a + (b - a) * fraction for a, b in zip(origin, target)),
                tuple((b - a) * NANO / duration for a, b in zip(origin, target)))


def check_samples(data, paths, end):
    sample_times = list(range(0, end + 1, 50000000))
    for host, path in zip(HOSTS, paths):
        expected = [path.state(t)[0] for t in sample_times]
        for i, axis in enumerate("XY"):
            actual = data["probe", f"{host}{axis}:vector"]
            if [t for t, _ in actual] != sample_times or any(
                    abs(v - p[i]) > 1e-7 for (_, v), p in zip(actual, expected)):
                raise ValueError(f"{host} {axis} trajectory mismatch")
        reached = data.get((f"{host}.mobility", "waypointReached:vector"), [])
        if len(reached) != len(path.reached) or any(abs(t - expected) > 1 or v != 1
                for (t, v), expected in zip(reached, path.reached)):
            raise ValueError(f"{host} unexpected waypoint times {reached} versus {path.reached}")
    expected_separation = [math.dist(paths[0].state(t)[0], paths[1].state(t)[0]) for t in sample_times]
    samples = data["probe", "separation:vector"]
    if [t for t, _ in samples] != sample_times or any(abs(v - p) > 1e-7 for (_, v), p in zip(samples, expected_separation)):
        raise ValueError("Separation mismatch")
    return min(expected_separation)


def task_case(name, data):
    assignments = TASKS[name]
    targets = [(10, 0), (10, 10)]
    if name == "TaskSwap":
        targets.reverse()
    if name == "TaskTie":
        targets = [(-10, 1), (10, 1)]
    deadline = 568533333 if name == "TaskDeadline" else 568533334 if name == "TaskTick" else NANO
    horizon = 14 * NANO if name in ("TaskDeadline", "TaskTick") else 28 * NANO
    origins = [NANO] if horizon == 14 * NANO else [NANO, 16 * NANO]
    paths = []
    for i, host in enumerate(HOSTS):
        rounds = origins[1:] if i == 1 and name == "TaskCrashBeforeBid" else origins
        expected = [(t + deadline, value) for t, value in zip(rounds, assignments[i])]
        if data[f"{host}.app[0]", "taskSelected:vector"] != expected:
            raise ValueError(f"{name} {host} wrong assignments")
        sends = data[f"{host}.app[0]", "packetSent:vector(packetBytes)"]
        offset = 0 if i == 0 or name == "TaskCollision" else 400000000
        if sends != [(t + offset, 21) for t in rounds]:
            raise ValueError(f"{name} {host} wrong bid departures")
        received = data.get((f"{host}.app[0]", "bidReceived:vector"), [])
        expected_rounds = [(t - NANO) // (15 * NANO) for t, value in zip(rounds, assignments[i]) if value >= 0]
        if [v for _, v in received] != expected_rounds:
            raise ValueError(f"{name} {host} missing or extra accepted bids")
        commands = [(t, None) for t in rounds]
        commands.extend((t, targets[value]) for t, value in expected if value >= 0)
        if name == "TaskCrashMoving" and i == 1:
            commands.append((4 * NANO, None))
        paths.append(Trajectory((0, 2 * i), 2, commands, horizon))
    # Identity and acceptance alone cannot authorize both vehicles to take
    # the same task within a round.
    for t in origins:
        chosen = [v for i, host in enumerate(HOSTS) for at, v in data[f"{host}.app[0]", "taskSelected:vector"]
                  if at == t + deadline and v >= 0]
        if len(chosen) != len(set(chosen)):
            raise ValueError(f"{name} duplicate task assignment")
    minimum = check_samples(data, paths, horizon)
    print(name, assignments, "min separation", f"{minimum:.6f} m")


def closest(relative, velocity, horizon):
    squared = sum(v * v for v in velocity)
    t = max(0, min(horizon, -sum(p * v for p, v in zip(relative, velocity)) / squared)) if squared else 0
    return math.hypot(*(p + v * t for p, v in zip(relative, velocity)))


def avoidance_case(name, data):
    targets = [(10, 5), (15, 0) if name == "AvoidanceParallel" else (5, 10)]
    initial = [(0, 5), (5, 0)]
    starts = [500000000, 900000000]
    end = (22 if name == "AvoidanceResumeAfterLoss" else 18) * NANO
    hold = 1500000000 + 195200000 + round(math.hypot(4, 4.4) / 1500 * NANO)
    resume = {"AvoidanceYield": hold + 6 * NANO, "AvoidanceResumeAfterLoss": hold + 9 * NANO}
    paths = []
    for i, host in enumerate(HOSTS):
        changes = [(starts[i], 0)]
        commands = [(starts[i], targets[i])]
        if i == 1 and name in ("AvoidanceYield", "AvoidanceNoResume", "AvoidanceResumeAfterLoss"):
            changes.append((hold, 1))
            commands.append((hold, None))
            if name in resume:
                changes.append((resume[name], 0))
                commands.append((resume[name], targets[i]))
        if data[f"{host}.app[0]", "holding:vector"] != changes:
            raise ValueError(f"{name} {host} wrong hold or resume time")
        paths.append(Trajectory(initial[i], 1, commands, end))
    for i, host in enumerate(HOSTS):
        received = data.get((f"{host}.app[0]", "predictedSeparation:vector"), [])
        if name == "AvoidanceStale" and received:
            raise ValueError("Expired pose report was used")
        # Pose reports are one second apart and take under 0.21 s in this
        # geometry. The latest send before each accepted indication identifies its pose.
        peer_sends = [t for t, _ in data[f"{HOSTS[1-i]}.app[0]", "packetSent:vector(packetBytes)"]]
        for t, distance in received:
            sent_at = max(dep for dep in peer_sends if dep < t)
            other, other_velocity = paths[1-i].state(sent_at)
            own, own_velocity = paths[i].state(t)
            relative = tuple(p + v * (t - sent_at) / NANO - q for p, v, q in zip(other, other_velocity, own))
            velocity = tuple(a - b for a, b in zip(other_velocity, own_velocity))
            # At the yield instant the observer sees the newly stopped trajectory;
            # the prediction used the preceding velocity.
            if i == 1 and t == hold and name in ("AvoidanceYield", "AvoidanceNoResume", "AvoidanceResumeAfterLoss"):
                velocity = (other_velocity[0], other_velocity[1] - 1)
            if not math.isclose(distance, closest(relative, velocity, 8), abs_tol=1e-7):
                raise ValueError(f"{name} incorrect closest-approach prediction at {t}")
    minimum = check_samples(data, paths, end)
    print(name, "min separation", f"{minimum:.6f} m")


def check(root):
    results = json.loads((root / "results.json").read_text())
    if sorted(r["config"] for r in results) != sorted(set(TASKS) | AVOIDANCE):
        raise ValueError("Incomplete cooperation campaign")
    data = {}
    for r in results:
        if r["status"] or "error" in r:
            raise ValueError(r)
        name = r["config"]
        data[name] = read(root / r["directory"])
        if name in TASKS:
            task_case(name, data[name])
        else:
            avoidance_case(name, data[name])
    return data


if __name__ == "__main__":
    check(Path(sys.argv[1]))
