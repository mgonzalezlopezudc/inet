"""Replan independent collection trips after commands and vehicle failures.

This companion uses the same trip and energy model as mission_planner.py.
It produces a schedule for later inspection. It does not control an INET run.
"""
import argparse
import copy
import json
import math
from pathlib import Path

from mission_planner import plan


def simulate(scenario, events):
    """Run a deterministic sequence of replanning events.

    A completed job remains complete. An interrupted job becomes available at
    the failure time. The vehicle remains unavailable until a repair event.
    In-flight energy is charged conservatively for the entire planned trip.
    """
    state = copy.deepcopy(scenario)
    mules = {m["id"]: m for m in state["mules"]}
    jobs = {j["id"]: j for j in state["jobs"]}
    # Validate initial model and identifiers using the existing planner.
    plan(state)
    pending = set(jobs)
    active = {}
    available = {name: 0.0 for name in mules}
    disabled = set()
    last_heartbeat = {name: 0.0 for name in mules}
    seen = set()
    log = []
    previous = 0.0
    ordered = sorted(events, key=lambda event: event["time"])
    if any(not math.isfinite(e["time"]) or e["time"] < 0 for e in ordered):
        raise ValueError("event times must be finite and nonnegative")
    for event in ordered:
        now = event["time"]
        for job, trip in list(active.items()):
            if trip["arrival"] <= now:
                pending.discard(job)
                del active[job]
                log.append({"time": trip["arrival"], "event": "collected", "job": job, "mule": trip["mule"]})
        previous = now
        kind = event["type"]
        if kind in ("heartbeat", "heartbeatCheck"):
            mule = event["mule"]
            if mule not in mules:
                raise ValueError("unknown mule")
            if kind == "heartbeat":
                last_heartbeat[mule] = now
                log.append({"time": now, "event": "heartbeat", "mule": mule})
                continue
            timeout = event["timeout"]
            if not math.isfinite(timeout) or timeout <= 0:
                raise ValueError("heartbeat timeout must be positive")
            if now - last_heartbeat[mule] < timeout or mule in disabled:
                log.append({"time": now, "event": "heartbeatOk", "mule": mule})
                continue
            log.append({"time": now, "event": "heartbeatLost", "mule": mule})
            kind = "failure"
        if kind in ("failure", "repair"):
            mule = event["mule"]
            if mule not in mules:
                raise ValueError("unknown mule")
            if kind == "failure":
                disabled.add(mule)
                for job, trip in list(active.items()):
                    if trip["mule"] == mule:
                        mules[mule]["energy"] = max(0, mules[mule]["energy"] - trip["energy_used"])
                        del active[job]
                        log.append({"time": now, "event": "interrupted", "job": job, "mule": mule})
            else:
                disabled.discard(mule)
                available[mule] = now
                last_heartbeat[mule] = now
            log.append({"time": now, "event": kind, "mule": mule})
        elif kind == "command":
            identity = event["id"]
            if not isinstance(identity, str) or not identity:
                raise ValueError("command ID must be nonempty")
            if identity in seen:
                log.append({"time": now, "event": "duplicate", "command": identity})
                continue
            seen.add(identity)
            if not math.isfinite(event["expires"]) or now >= event["expires"]:
                log.append({"time": now, "event": "expired", "command": identity})
                continue
            job = event["job"]
            if job not in jobs or job not in pending or job in active:
                log.append({"time": now, "event": "refused", "command": identity})
                continue
            deadline = event["deadline"]
            if not math.isfinite(deadline) or deadline < now:
                log.append({"time": now, "event": "refused", "command": identity})
                continue
            jobs[job]["deadline"] = deadline
            log.append({"time": now, "event": "acknowledged", "command": identity})
        elif kind != "replan":
            raise ValueError("unknown event type")

        free = [dict(m) for name, m in mules.items()
                if name not in disabled and available[name] <= now
                and all(t["mule"] != name for t in active.values())]
        ready = [dict(jobs[j], release=max(now, jobs[j]["release"])) for j in sorted(pending)
                 if j not in active and jobs[j]["deadline"] >= max(now, jobs[j]["release"])]
        if free and ready:
            proposal = dict(state, mules=free, jobs=ready)
            # Only dispatch the first trip per vehicle. Later assignments are
            # reconsidered when the event loop next receives a replan event.
            dispatched = set()
            for trip in plan(proposal):
                mule = trip["mule"]
                if mule is None or mule in dispatched or trip["start"] > now:
                    continue
                dispatched.add(mule)
                active[trip["job"]] = trip
                available[mule] = trip["ready"]
                log.append({"time": now, "event": "assigned", **trip})
    return {"events": log, "pending": sorted(pending), "active": sorted(active),
            "disabled": sorted(disabled), "horizon": previous}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("scenario", type=Path)
    parser.add_argument("events", type=Path)
    args = parser.parse_args()
    print(json.dumps(simulate(json.loads(args.scenario.read_text()),
                              json.loads(args.events.read_text())), indent=2, allow_nan=False))


if __name__ == "__main__":
    main()
