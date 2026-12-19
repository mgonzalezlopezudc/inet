"""Compare travel paths and model a small docking handshake.

All path costs and link windows are scenario inputs. This is a deterministic
planning study independent of a live INET radio or battery.
"""
import json
import math


def choose_path(paths, start, deadline, energy, reserve, propulsion_w, hotel_w,
                drag_w_per_mps3, through_water_speed, current):
    """Select an offload path by earliest completion, then consumed energy.

    Each straight leg steers to counter cross-current with fixed through-water
    speed. Path windows are half-open and offload takes a supplied duration.
    Energy includes idle hotel power while waiting for an open contact.
    """
    values = (start, deadline, energy, reserve, propulsion_w, hotel_w,
              drag_w_per_mps3, through_water_speed, *current)
    if not all(math.isfinite(x) for x in values) or min(start, energy, reserve, propulsion_w,
            hotel_w, drag_w_per_mps3) < 0 or deadline < start or through_water_speed <= 0:
        raise ValueError("invalid planning parameters")
    if len(current) not in (2, 3):
        raise ValueError("current must be two or three dimensional")
    results = []
    seen = set()
    for path in paths:
        points, duration = path["points"], path["offload_s"]
        if not isinstance(path["id"], str) or not path["id"] or path["id"] in seen or len(points) < 2:
            raise ValueError("path needs an identifier and two points")
        seen.add(path["id"])
        if not math.isfinite(duration) or duration <= 0:
            raise ValueError("offload duration must be positive")
        travel = 0.0
        feasible = True
        for a, b in zip(points, points[1:]):
            if len(a) != len(current) or len(b) != len(current) or not all(math.isfinite(x) for x in (*a, *b)):
                raise ValueError("invalid waypoint")
            distance = math.dist(a, b)
            if not distance:
                continue
            along = sum(flow * (y-x)/distance for flow, x, y in zip(current, a, b))
            cross2 = max(0.0, sum(flow*flow for flow in current) - along*along)
            if cross2 >= through_water_speed ** 2:
                feasible = False
                break
            ground_speed = math.sqrt(through_water_speed ** 2 - cross2) + along
            if ground_speed <= 0:
                feasible = False
                break
            travel += distance / ground_speed
        windows = path["contacts"]
        if any(len(window) != 2 or not all(math.isfinite(x) for x in window)
               or window[0] < 0 or window[0] >= window[1] for window in windows):
            raise ValueError("invalid contact")
        arrival = start + travel
        options = [(max(arrival, a), b) for a, b in windows if max(arrival, a) + duration <= b]
        if not feasible or not options:
            results.append(dict(id=path["id"], feasible=False))
            continue
        offload, _ = min(options)
        completion = offload + duration
        power = propulsion_w + hotel_w + drag_w_per_mps3 * through_water_speed ** 3
        used = power * travel + hotel_w * (completion-arrival)
        feasible = completion <= deadline and energy - used >= reserve
        results.append(dict(id=path["id"], feasible=feasible, arrival=arrival,
                            offload=offload, completion=completion, energy_used=used,
                            remaining_energy=energy-used))
    candidates = [r for r in results if r["feasible"]]
    return {"selected": min(candidates, key=lambda x: (x["completion"], x["energy_used"], x["id"]))["id"]
            if candidates else None, "paths": results}


class Dock:
    """One vehicle, one dock, explicit request, grant, arrival and timeout."""

    def __init__(self, capacity, initial):
        if not all(math.isfinite(x) for x in (capacity, initial)) or capacity <= 0 or not 0 <= initial <= capacity:
            raise ValueError("invalid battery")
        self.capacity, self.energy, self.state = capacity, initial, "idle"
        self.expiry, self.charging_since = None, None
        self.time = 0.0

    def advance(self, now):
        if not math.isfinite(now) or now < self.time:
            raise ValueError("time must be finite and monotonic")
        self.time = now
        if self.state in ("requested", "granted") and now >= self.expiry:
            self.state = "timed_out"

    def request(self, now, timeout):
        self.advance(now)
        if self.state not in ("idle", "timed_out") or not math.isfinite(timeout) or timeout <= 0 or not math.isfinite(now + timeout):
            raise ValueError("request unavailable")
        self.expiry, self.state = now + timeout, "requested"

    def grant(self, now):
        self.advance(now)
        if self.state != "requested":
            raise ValueError("no live request")
        self.state = "granted"

    def arrive(self, now):
        self.advance(now)
        if self.state != "granted":
            raise ValueError("no live grant")
        self.state, self.charging_since = "charging", now

    def undock(self, now, power_w):
        self.advance(now)
        if self.state != "charging" or not math.isfinite(power_w) or power_w < 0:
            raise ValueError("not charging or invalid power")
        self.energy = min(self.capacity, self.energy + (now-self.charging_since)*power_w)
        self.state = "idle"
        return self.energy


def example():
    paths = [
        dict(id="short-late", points=[[0, 0], [8, 0]], offload_s=2, contacts=[[8, 12]]),
        dict(id="long-early", points=[[0, 0], [0, 12]], offload_s=2, contacts=[[7, 11]])]
    params = dict(start=0, deadline=15, energy=100, reserve=10, propulsion_w=2, hotel_w=1,
                  drag_w_per_mps3=0, through_water_speed=2, current=[0, 0])
    dock = Dock(100, 25)
    dock.request(0, 5)
    dock.grant(1)
    dock.arrive(2)
    return {"base": choose_path(paths, **params),
            "limited_energy": choose_path(paths, **dict(params, energy=20, reserve=0)),
            "dock_remaining_j": dock.undock(7, 3)}


if __name__ == "__main__":
    print(json.dumps(example(), indent=2, allow_nan=False))
