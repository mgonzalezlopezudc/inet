#!/usr/bin/env python3
"""Generate circular-orbit Keplerian ECEF trajectories, VdeSatMac bulletins, and DTN contacts.

Bridges Section 4 of the Interactive Maritime Physics Explorer directly to runnable
INET omnetpp.ini snippets for multi-satellite LEO VDE-SAT constellations.
"""

import argparse
import csv
import datetime
from decimal import Decimal, InvalidOperation
import math

RE_KM = 6371.0
MU_KM3_S2 = 398600.4418
OMEGA_EARTH = 7.2921159e-5  # rad/s


def ground_ecef_m(lat_deg: float, lon_deg: float) -> tuple[float, float, float]:
    lat = math.radians(lat_deg)
    lon = math.radians(lon_deg)
    r = RE_KM * 1000.0
    return (
        r * math.cos(lat) * math.cos(lon),
        r * math.cos(lat) * math.sin(lon),
        r * math.sin(lat),
    )


def sat_ecef_m(
    t_sec: float,
    alt_km: float,
    inc_deg: float,
    raan_deg: float,
    phase_deg: float,
) -> tuple[float, float, float]:
    r_km = RE_KM + alt_km
    n = math.sqrt(MU_KM3_S2 / (r_km ** 3))  # mean motion (rad/s)
    u = math.radians(phase_deg) + n * t_sec
    inc = math.radians(inc_deg)
    raan = math.radians(raan_deg)

    # ECI position
    x_orb = r_km * math.cos(u)
    y_orb = r_km * math.sin(u)
    x_eci = x_orb * math.cos(raan) - y_orb * math.cos(inc) * math.sin(raan)
    y_eci = x_orb * math.sin(raan) + y_orb * math.cos(inc) * math.cos(raan)
    z_eci = y_orb * math.sin(inc)

    # Rotate ECI -> ECEF by Earth rotation angle
    theta = OMEGA_EARTH * t_sec
    c, s = math.cos(theta), math.sin(theta)
    x_ecef = (c * x_eci + s * y_eci) * 1000.0
    y_ecef = (-s * x_eci + c * y_eci) * 1000.0
    z_ecef = z_eci * 1000.0
    return (x_ecef, y_ecef, z_ecef)


def elevation_deg(
    gs: tuple[float, float, float],
    sat: tuple[float, float, float],
) -> float:
    dx, dy, dz = sat[0] - gs[0], sat[1] - gs[1], sat[2] - gs[2]
    rng = math.sqrt(dx * dx + dy * dy + dz * dz)
    gs_norm = math.sqrt(gs[0] * gs[0] + gs[1] * gs[1] + gs[2] * gs[2])
    if rng == 0 or gs_norm == 0:
        return -90.0
    sin_el = (dx * gs[0] + dy * gs[1] + dz * gs[2]) / (rng * gs_norm)
    sin_el = max(-1.0, min(1.0, sin_el))
    return math.degrees(math.asin(sin_el))


def merge_windows(windows):
    merged = []
    for start, end in sorted(windows):
        if start >= end:
            continue
        if merged and start <= merged[-1][1]:
            merged[-1] = (merged[-1][0], max(end, merged[-1][1]))
        else:
            merged.append((start, end))
    return merged


def predict_passes(position, gs, duration, step, threshold):
    times = list(range(0, duration + 1, step))
    if times[-1] != duration:
        times.append(duration)
    samples, windows = [], []
    start = None
    previous = 0
    for t in times:
        pos = position(t)
        samples.append((t, *pos))
        visible = elevation_deg(gs, pos) >= threshold
        if visible and start is None:
            start = t
        elif not visible and start is not None:
            windows.append((start, previous))
            start = None
        previous = t
    if start is not None:
        windows.append((start, duration))
    return samples, windows


def select_minutes(passes, positions, gs, duration, policy, rates, delays, quality=None):
    """Select at most one satellite in each complete simulation minute."""
    selected = [[] for _ in passes]
    for start in range(0, duration - 59, 60):
        candidates = []
        for i, windows in enumerate(passes):
            for first, last in windows:
                if first <= start and start + 60 <= last:
                    if policy == "quality" and quality[i][start // 60] == 0:
                        break
                    remaining = last - start
                    score = {"elevation": lambda: elevation_deg(gs, positions[i](start + 30)),
                             "remaining": lambda: remaining,
                             "capacity": lambda: rates[i] * remaining,
                             "delay": lambda: -delays[i],
                             "quality": lambda: quality[i][start // 60]}[policy]()
                    candidates.append((score, -i, i))
                    break
        if candidates:
            selected[max(candidates)[2]].append((start, start + 60))
    return [merge_windows(windows) for windows in selected]


def read_quality(path, satellite_count, duration):
    """Read one predicted bit rate for every satellite and full minute."""
    minutes = duration // 60
    result = [[None] * minutes for _ in range(satellite_count)]
    with open(path, newline="", encoding="utf-8") as stream:
        reader = csv.DictReader(stream)
        if reader.fieldnames != ["satellite", "minute_start_s", "rate_bps"]:
            raise ValueError("quality CSV requires satellite,minute_start_s,rate_bps")
        for row in reader:
            i, start, rate = int(row["satellite"]), int(row["minute_start_s"]), float(row["rate_bps"])
            if not 0 <= i < satellite_count or start < 0 or start % 60 or start // 60 >= minutes:
                raise ValueError("quality CSV satellite or minute outside schedule")
            if not math.isfinite(rate) or rate < 0 or result[i][start // 60] is not None:
                raise ValueError("quality CSV has duplicate or invalid rate")
            result[i][start // 60] = rate
    if any(value is None for satellite in result for value in satellite):
        raise ValueError("quality CSV must cover every complete minute")
    return result


def tle_positions(path, start):
    """Propagate TLEs in TEME and rotate by GMST; polar motion is neglected."""
    try:
        from sgp4.api import Satrec, jday
    except ImportError as exc:
        raise ValueError("TLE propagation needs the optional Python sgp4 package") from exc
    with open(path, encoding="ascii") as tle_file:
        lines = [line.strip() for line in tle_file if line.strip()]
    pairs = []
    for i, line in enumerate(lines):
        if line.startswith("1 "):
            if i + 1 >= len(lines) or not lines[i + 1].startswith("2 "):
                raise ValueError("TLE line 1 must be followed by line 2")
            pairs.append(Satrec.twoline2rv(line, lines[i + 1]))
    if not pairs:
        raise ValueError("TLE file contains no element pairs")
    def make_position(sat):
        def position(seconds):
            dt = start + datetime.timedelta(seconds=seconds)
            jd, fr = jday(dt.year, dt.month, dt.day, dt.hour, dt.minute, dt.second + dt.microsecond / 1e6)
            error, xyz, _ = sat.sgp4(jd, fr)
            if error:
                raise ValueError(f"SGP4 propagation failed with code {error}")
            t = (jd + fr - 2451545.0) / 36525.0
            gmst = math.radians((280.46061837 + 360.98564736629 * (jd + fr - 2451545.0)
                                 + 0.000387933 * t * t - t * t * t / 38710000.0) % 360)
            c, s = math.cos(gmst), math.sin(gmst)
            x, y, z = xyz
            return (1000 * (c*x + s*y), 1000 * (-s*x + c*y), 1000*z)
        return position
    return [make_position(sat) for sat in pairs]


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--altitude-km", type=float, default=600.0, help="Circular orbit altitude in km (default: 600)")
    parser.add_argument("--inclination-deg", type=float, default=97.8, help="Orbit inclination in deg (default: 97.8 SSO)")
    parser.add_argument("--num-sats", type=int, default=2, help="Number of equally spaced satellites in plane (default: 2)")
    parser.add_argument("--min-elevation-deg", type=float, default=10.0, help="Minimum elevation angle in deg (default: 10)")
    parser.add_argument("--lat-deg", type=float, default=0.0, help="Ground station latitude in deg (default: 0.0)")
    parser.add_argument("--lon-deg", type=float, default=0.0, help="Ground station longitude in deg (default: 0.0)")
    parser.add_argument("--duration-s", type=int, default=3600, help="Simulation horizon in seconds (default: 3600)")
    parser.add_argument("--sample-step-s", type=int, default=30, help="Trajectory sample spacing in seconds (default: 30)")
    parser.add_argument("--tle-file", help="TLE pairs, optionally preceded by names; requires sgp4")
    parser.add_argument("--start-utc", help="UTC simulation start, ISO 8601 (required with --tle-file)")
    parser.add_argument("--policy", choices=("elevation", "remaining", "capacity", "delay", "quality"), default="elevation")
    parser.add_argument("--quality-csv", help="Predicted per-minute rates for quality policy")
    parser.add_argument("--rates-bps", help="Comma-separated assumed per-satellite rates for capacity policy")
    parser.add_argument("--delays-s", help="Comma-separated assumed per-satellite delays for delay policy")
    parser.add_argument("--ground-contacts", help="Independent ground link windows as start:end pairs, comma separated; empty means no contacts")
    args = parser.parse_args()

    if args.num_sats < 1 or args.num_sats > 255:
        parser.error("--num-sats must be between 1 and 255")
    if args.duration_s <= 0 or args.sample_step_s <= 0:
        parser.error("duration and sample step must be positive")
    if not math.isfinite(args.altitude_km) or args.altitude_km <= 0 or not -90 <= args.lat_deg <= 90 or not -180 <= args.lon_deg <= 180:
        parser.error("invalid altitude or ground station coordinates")
    if not -90 <= args.min_elevation_deg <= 90 or not 0 <= args.inclination_deg <= 180:
        parser.error("invalid elevation or inclination")

    gs = ground_ecef_m(args.lat_deg, args.lon_deg)
    epoch = 946684800
    try:
        if args.tle_file:
            if not args.start_utc:
                raise ValueError("--start-utc is required with --tle-file")
            start = datetime.datetime.fromisoformat(args.start_utc.replace("Z", "+00:00"))
            if start.utcoffset() != datetime.timedelta(0) or start.microsecond:
                raise ValueError("--start-utc must specify UTC at whole-second precision")
            epoch = int(start.timestamp())
            positions = tle_positions(args.tle_file, start)
            if len(positions) > 255:
                raise ValueError("at most 255 TLEs are supported")
        else:
            if args.start_utc:
                raise ValueError("--start-utc requires --tle-file")
            positions = [lambda t, i=i: sat_ecef_m(t, args.altitude_km, args.inclination_deg,
                                                   args.lon_deg, 360 * i / args.num_sats)
                         for i in range(args.num_sats)]
        if epoch < 946684800 or epoch + args.duration_s - 946684800 > 4294967295:
            raise ValueError("simulation times exceed the bulletin UTC field")
        def values(text, name, required):
            if text is None:
                if required:
                    raise ValueError(f"{name} is required by the selected policy")
                return [0.0] * len(positions)
            result = [float(item) for item in text.split(",")]
            if len(result) != len(positions) or any(not math.isfinite(x) or x < 0 for x in result):
                raise ValueError(f"{name} must have one finite nonnegative value per satellite")
            return result
        rates = values(args.rates_bps, "--rates-bps", args.policy == "capacity")
        delays = values(args.delays_s, "--delays-s", args.policy == "delay")
        predicted = [predict_passes(p, gs, args.duration_s, args.sample_step_s, args.min_elevation_deg)
                     for p in positions]
        if (args.policy == "quality") != bool(args.quality_csv):
            raise ValueError("quality policy and --quality-csv must be used together")
        quality = read_quality(args.quality_csv, len(positions), args.duration_s) if args.quality_csv else None
        schedules = select_minutes([p[1] for p in predicted], positions, gs, args.duration_s,
                                   args.policy, rates, delays, quality)
        if any(len(schedule) > 65535 or any(end - begin > 45 * 24 * 3600 for begin, end in schedule)
               for schedule in schedules):
            raise ValueError("selected schedule exceeds MAC bulletin field limits")
        if args.ground_contacts is None:
            contacts = merge_windows([window for schedule in schedules for window in schedule])
        else:
            contacts = []
            for item in args.ground_contacts.split(",") if args.ground_contacts else []:
                try:
                    a, b = map(Decimal, item.split(":"))
                except InvalidOperation as exc:
                    raise ValueError("ground contacts must use start:end seconds") from exc
                if not a.is_finite() or not b.is_finite() or not 0 <= a < b <= args.duration_s:
                    raise ValueError("ground contacts must lie within the simulation horizon")
                if any(t != t.quantize(Decimal("1e-9")) for t in (a, b)):
                    raise ValueError("ground contacts must be representable at nanosecond resolution")
                contacts.append((a, b))
            contacts = merge_windows(contacts)
    except (ValueError, OSError) as exc:
        parser.error(str(exc))

    print("# Generated by generate_leo_pass.py; sampled visibility is approximate")
    print(f"# Selection policy: {args.policy}; each selected window is minute aligned")
    print("# Ground contacts: " + ("union of selected windows (scenario assumption)" if args.ground_contacts is None else "explicit independent windows"))
    if args.tle_file:
        print("# SGP4 TEME to ECEF uses GMST with UTC approximating UT1; polar motion neglected")
    print(f"sim-time-limit = {args.duration_s}s")
    print(f"*.numSatellites = {len(positions)}")
    print(f"*.utcEpochSeconds = {epoch}\n")

    for idx, ((samples, passes), schedule) in enumerate(zip(predicted, schedules)):
        traj_xml = "".join(
            f"<sample time='{t}' x='{x:.1f}' y='{y:.1f}' z='{z:.1f}'/>"
            for t, x, y, z in samples
        )
        print(f"# Satellite {idx} sampled passes={passes}; selected={schedule}")
        print(f"*.sat[{idx}].satMac.satelliteId = {idx + 1}")
        boards, controls = [], []
        for version, (start_s, end_s) in enumerate(schedule, 1):
            board_start = epoch - 946684800 + start_s
            boards.append(f"<board version='{version}' start='{board_start}' lifetime='{(end_s - start_s) // 60}' advertiseAt='{board_start}'/>")
            controls.append(f"<control version='{version}' due='{board_start + 2}' accessClass='0' selectionInterval='0' racLimit='3' fragmentRetries='3'/>")
        print(f"*.sat[{idx}].satMac.bulletins = xml(\"<bulletins>{''.join(boards)}</bulletins>\")")
        print(f"*.sat[{idx}].satMac.accessControls = xml(\"<controls>{''.join(controls)}</controls>\")")
        print(f"*.sat[{idx}].mobility.trajectory = xml(\"<trajectory>{traj_xml}</trajectory>\")\n")

    # BundleContactTime accepts decimal seconds without an exponent.
    def seconds(value):
        return str(int(value)) if value == int(value) else format(value.normalize(), "f")
    print('*.groundRelay.app[0].contacts = "' + ' '.join(f'0 {seconds(a)} {seconds(b)}' for a, b in contacts) + '"')
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
