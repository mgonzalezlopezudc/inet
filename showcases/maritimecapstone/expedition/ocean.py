"""Synthetic vertical-plane propagation and receiver sensitivity experiments."""
from dataclasses import dataclass
import math
import statistics


@dataclass(frozen=True)
class Water:
    temperature: float = 12
    salinity: float = 35
    gradient: float = -0.02
    ship_x: float = 400
    biology: float = 1

    def speed(self, depth):
        t = self.temperature + self.gradient * depth
        if not (0 <= depth <= 500 and -2 <= t <= 35 and 0 <= self.salinity <= 42):
            raise ValueError("Outside scenario water bounds")
        # Local linear sensitivity around 10 C and 35 PSU, in m/s.
        return 1490 + 4 * (t - 10) + 1.3 * (self.salinity - 35) + 0.016 * depth

    def ray(self, depth, angle, distance, bottom=200):
        """Integrate a forward ray with specular surface and bottom reflections."""
        if not 0 <= depth <= bottom <= 500 or bottom < 30 or not 0 < distance <= 100000 or not abs(angle) < 70:
            raise ValueError("Invalid ray geometry")
        theta = math.radians(angle)
        points = [(0, depth, 0)]
        elapsed = 0
        steps = math.ceil(distance / 5)
        dx = distance / steps
        for i in range(steps):
            c = self.speed(depth)
            theta -= dx * (4 * self.gradient + 0.016) / c
            if abs(theta) >= math.radians(80):
                break
            elapsed += dx / (c * math.cos(theta))
            depth += dx * math.tan(theta)
            if depth < 0:
                depth, theta = -depth, -theta
            elif depth > bottom:
                depth, theta = 2 * bottom - depth, -theta
            points.append(((i + 1) * dx, depth, elapsed))
        return points

    def noise(self, x, time):
        ship = 20 / (1 + ((x - self.ship_x - time) / 80) ** 2)
        return 1 + ship + self.biology * (1 + math.sin(time / 7)) ** 2


def link(water, x, z, time, interferers=(), offset=0):
    distance = math.hypot(x, z)
    if distance <= 0 or any(p < 0 or not math.isfinite(p) for p in interferers):
        raise ValueError("Invalid range or received power")
    direct = distance / water.speed(z / 2)
    echo = math.hypot(x, 400 - z) / water.speed(180)
    spread = abs(echo - direct) * (1 + 0.15 * math.sin(time / 4))
    noise = water.noise(x, time) + math.fsum(interferers)
    # Choose the least transmit energy per bit among feasible modes.
    options = []
    for rate, threshold, guard in [(200, 3, 0.25), (800, 8, 0.08), (2400, 15, 0.02)]:
        for power in (1, 4, 12):
            snr = power * 1e6 / (distance ** 2 * noise * (1 + spread / guard))
            if snr >= threshold:
                options.append((power / rate, rate, power))
    state = "lock"
    if not options:
        state = "acquisition"
    elif abs(offset) > 5:
        state = "synchronization"
    elif abs(offset) > 2:
        state = "tracking"
    _, rate, power = min(options, default=(0, 0, 0))
    return dict(delay=direct, spread=spread, state=state, rate=rate, power=power)


def fit_loss(rows):
    """Fit loss in dB = intercept + 10 n log10(range/m) from measurements."""
    if len(rows) < 3 or any(r <= 0 or not math.isfinite(r) or not math.isfinite(y) for r, y in rows):
        raise ValueError("Need three finite positive-range measurements")
    x, y = zip(*[(10 * math.log10(r), loss) for r, loss in rows])
    slope, intercept = statistics.linear_regression(x, y)
    residual = [b - intercept - slope * a for a, b in zip(x, y)]
    return dict(exponent=slope, intercept_db=intercept, rmse_db=math.sqrt(statistics.mean(v*v for v in residual)))


def coverage(water, distance=1000):
    paths = [water.ray(60, a, distance) for a in range(-30, 31, 2)]
    cells = [[0] * 40 for _ in range(20)]
    for path in paths:
        for x, z, _ in path:
            cells[min(19, int(z / 10))][min(39, int(40 * x / distance))] += 1
    return dict(paths=[p[::4] for p in paths], cells=cells)
