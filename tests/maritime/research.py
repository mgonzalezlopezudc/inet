#!/usr/bin/env python3
"""Reproduce maritime parameter studies and manage their evidence."""

import argparse
import csv
import hashlib
import html
from importlib import metadata
import itertools
import json
import math
import os
from pathlib import Path
import re
import statistics
import subprocess
import time

from maritime import HERE, ROOT, TUTORIAL, Suite, Results, require
from execution import execute_isolated

FAMILY = ("ais", "acoustic", "dtncollection", "janus", "maritime", "underwater", "vdes", "scheduledobservation")


def sequential_interval(values, minimum, maximum, groups=1, alpha=0.05):
    """Finite-horizon simultaneous Hoeffding intervals for paired differences in [-1,1]."""
    require(2 <= minimum <= len(values) <= maximum and groups >= 1 and 0 < alpha < 1,
            "invalid stopping design or sample size")
    require(all(math.isfinite(x) and abs(x) <= 1 for x in values), "invalid paired differences")
    mean = statistics.mean(values)
    looks = (maximum - minimum + 1) * groups
    half_width = math.sqrt(2 * math.log(2 * looks / alpha) / len(values))
    return dict(pairs=len(values), mean=mean, lower=max(-1, mean-half_width), upper=min(1, mean+half_width),
                half_width=half_width, confidence=1-alpha, planned_looks=looks)


def paired_differences(reference, candidate):
    """Match one reduced metric per independently identified seed."""
    require(reference and reference.keys() == candidate.keys(), "Unmatched seed sets")
    require(all(value is not None and math.isfinite(value) for values in (reference, candidate) for value in values.values()),
            "Missing or nonfinite paired metric")
    return [candidate[seed] - reference[seed] for seed in sorted(reference)]


def mission_outcomes(summaries):
    """Aggregate waypoint checker summaries, retaining incomplete missions."""
    require(bool(summaries), "No mission runs")
    accepted = bad = completed = 0
    for row in summaries:
        require(0 <= row["outsideTolerance"] <= row["accepted"], "Invalid waypoint counts")
        accepted += row["accepted"]
        bad += row["outsideTolerance"]
        completed += row["missionTime"] is not None
    return dict(runs=len(summaries), completed=completed, completion_fraction=completed / len(summaries),
                accepted=accepted, outside_tolerance=bad, false_arrival_fraction=bad / accepted if accepted else None)


def range_outcomes(requests, validity):
    """Count sequential requests and published outcomes at the observation horizon."""
    require(isinstance(requests, int) and requests >= 0 and len(validity) <= requests and
            all(value in (0, 1) for value in validity), "Invalid range outcomes")
    valid = sum(int(value == 1) for value in validity)
    return dict(requests=requests, valid=valid, failed=len(validity) - valid,
                without_outcome=requests - len(validity))


def factorial_effects(rows, factors, outcome):
    """Balanced full factorial variance fractions under independent uniform grid inputs."""
    require(bool(rows) and bool(factors), "empty factorial")
    levels = {name: sorted({row[name] for row in rows}) for name in factors}
    expected = math.prod(len(values) for values in levels.values())
    cells = {tuple(row[name] for name in factors): row[outcome] for row in rows}
    require(len(cells) == len(rows) == expected and all(math.isfinite(x) for x in cells.values()),
            "incomplete or duplicated factorial grid")
    center = statistics.mean(cells.values())
    variance = statistics.mean((x-center)**2 for x in cells.values())
    components = {}
    for order in range(1, len(factors)+1):
        for selected in itertools.combinations(range(len(factors)), order):
            means = {}
            for key, value in cells.items():
                means.setdefault(tuple(key[i] for i in selected), []).append(value)
            raw = statistics.mean((statistics.mean(group)-center)**2 for group in means.values())
            component = raw - sum(v for indices, v in components.items()
                                  if set(indices) < set(selected))
            components[selected] = max(0, component)
    return dict(variance=variance,
                fractions={" × ".join(factors[i] for i in key): value/variance if variance else 0
                           for key, value in components.items()})


def sensitivity(output, mode):
    """Twelve deterministic acoustic link controls with an independent delay oracle."""
    suite = Suite(output, mode)
    rows = []
    common_phy = None
    for distance, sound_speed, threshold in itertools.product((20, 1000, 3000), (1450, 1550), (-130, -80)):
        name = f"range{distance}-c{sound_speed}-threshold{threshold}"
        result = suite.run(TUTORIAL, "Step1", name, [
            f"--*.buoy.mobility.initialX={distance}m",
            f"--*.acousticMedium.propagation.propagationSpeed={sound_speed}mps",
            f"--**.wlan[0].radio.receiver.analogModel.defaultSensitivity={threshold}dBm",
        ])
        result.check("sensor.app[0]", "packetSent:count", 3)
        parameter_keys = ("acousticMedium.backgroundNoise power", "acousticMedium.pathLoss referenceDistance",
                          "acousticMedium.pathLoss spreadingFactor",
                          "sensor.wlan[0].radio.transmitter.analogModel power",
                          "sensor.wlan[0].radio.transmitter.analogModel centerFrequency",
                          "sensor.wlan[0].radio.transmitter.analogModel bandwidth",
                          "sensor.wlan[0].radio.transmitter preambleDuration",
                          "sensor.wlan[0].radio.transmitter headerLength",
                          "sensor.wlan[0].radio.transmitter bitrate",
                          "sensor.wlan[0].mac headerLength", "buoy.wlan[0].radio.receiver snirThreshold")
        # The SCA parameter values are the active simulation values, including
        # units. Carry them alongside the matching workload for external users.
        with (output / name / "Step1-#0.sca").open() as stream:
            parameters = {}
            for line in stream:
                if line.startswith("par Step1AcousticLink."):
                    module, parameter, value = line.removeprefix("par Step1AcousticLink.").strip().split(maxsplit=2)
                    key = f"{module} {parameter}"
                    if key in parameter_keys:
                        parameters[key] = value
        require(set(parameters) == set(parameter_keys), "missing PHY parameter measurements")
        if common_phy is None:
            common_phy = parameters
        require(common_phy == parameters, "unexpected PHY parameter changes")
        count = result.scalar("buoy.app[0]", "packetReceived:count")
        require(count in range(4), "unexpected reception total")
        received = int(count)
        measured = float(result.data["histogram", "buoy.app[0]", "endToEndDelay:histogram"]) if received else None
        travel = math.hypot(distance, 15) / sound_speed
        rows.append(dict(range_m=distance, sound_speed_mps=sound_speed, sensitivity_dbm=threshold,
                         offered=3, received=received, fraction=received/3, delay_s=measured, travel_s=travel))
    controls = [row for row in rows if row["sensitivity_dbm"] == -130]
    require(all(row["received"] == 3 for row in controls), "missing low-threshold control receipt")
    # Packet serialization and processing are fixed in the paired controls.
    # Travel-time differences therefore predict the change in end-to-end delay
    # without using PHY path-loss or delay code from INET.
    offsets = [row["delay_s"] - row["travel_s"] for row in controls]
    require(max(offsets)-min(offsets) < 1e-8, f"travel-time oracle disagreed: {offsets}")
    workload = dict(schema=1, topology="Step1AcousticLink", depth_m=15, packets=3, payload_bytes=48,
                    start_s=1, interval_s=3, horizon_s=12, seed=0, factors={
                        "range_m": [20, 1000, 3000], "sound_speed_mps": [1450, 1550],
                        "sensitivity_dbm": [-130, -80]}, phy_parameters=common_phy,
                    propagation="constant-speed direct path", loss="AcousticPathLoss, spreading and absorption",
                    receiver="threshold", offered_pattern="single stationary source",
                    ipv4_header_bytes=20, udp_header_bytes=8,
                    mac_acknowledgements=False)
    result = dict(schema=1, simulator="INET", workload=workload, rows=rows,
                  delay_offset_span_s=max(offsets)-min(offsets),
                  variance=factorial_effects(rows, list(workload["factors"]), "fraction"))
    (output / "sensitivity.json").write_text(json.dumps(result, indent=2, allow_nan=False))
    return result


def compare_runs(reference, candidate):
    """Compare external data after verifying identical experiment descriptors."""
    require(reference["schema"] == candidate["schema"] == 1, "unsupported comparison schema")
    require(reference["workload"] == candidate["workload"], "different workload or units")
    require(candidate["simulator"], "missing simulator identity")
    keys = list(reference["workload"]["factors"])
    def index(rows):
        result = {}
        for row in rows:
            key = tuple(row[name] for name in keys)
            require(key not in result, "duplicate setting")
            require(row["offered"] == reference["workload"]["packets"] and
                    isinstance(row["received"], int) and not isinstance(row["received"], bool) and
                    0 <= row["received"] <= row["offered"], "invalid reception count")
            delay = row["delay_s"]
            require((delay is None and not row["received"]) or
                    (row["received"] and isinstance(delay, (int, float)) and math.isfinite(delay) and delay >= 0),
                    "invalid mean delay")
            result[key] = row
        return result
    a, b = index(reference["rows"]), index(candidate["rows"])
    require(a.keys() == b.keys(), "different parameter cells")
    expected = set(itertools.product(*(reference["workload"]["factors"][name] for name in keys)))
    require(a.keys() == expected, "incomplete factorial coverage")
    return [dict(setting=dict(zip(keys, key)), received_difference=b[key]["received"]-a[key]["received"],
                 delay_difference_s=b[key]["delay_s"]-a[key]["delay_s"]
                 if b[key]["delay_s"] is not None and a[key]["delay_s"] is not None else None)
            for key in sorted(a)]


def catalogue():
    """Discover declared configs by INI file, excluding local abstract sections."""
    entries = []
    for folder in (ROOT / "showcases", ROOT / "tutorials/maritime"):
        for path in sorted(folder.rglob("*.ini")):
            rel = path.relative_to(folder)
            if folder.name == "showcases" and not rel.parts[0].startswith(FAMILY):
                continue
            if any(part in {"results", "work", "report", "__pycache__"} for part in rel.parts):
                continue
            text = path.read_text(encoding="utf-8")
            sections = re.split(r"(?m)^\s*\[([^\]\n]+)\]\s*$", text)
            for title, body in zip(sections[1::2], sections[2::2]):
                if title == "General":
                    # General is an implicit configuration; only list it if it
                    # declares a network and is not abstract.
                    if not re.search(r"(?m)^\s*network\s*=", body):
                        continue
                    config = title
                elif title.startswith("Config "):
                    config = title[len("Config "):]
                else:
                    continue
                if re.search(r"(?m)^\s*abstract\s*=\s*true\b", body):
                    continue
                entries.append(dict(ini=str(path.relative_to(ROOT)), config=config))
    return entries


def select_entries(pattern):
    return [entry for entry in catalogue() if re.search(pattern, entry["ini"] + ":" + entry["config"])]


def smoke(output, pattern, mode, horizon, timeout, first_per_ini=False):
    selected = select_entries(pattern)
    if first_per_ini:
        representatives = {}
        for entry in selected:
            # Named configurations often supply parameters left unset in
            # General. Prefer the first named declaration when available.
            previous = representatives.get(entry["ini"])
            if previous is None or previous["config"] == "General":
                representatives[entry["ini"]] = entry
        selected = list(representatives.values())
    require(selected, "empty catalogue selection")
    for i, entry in enumerate(selected):
        directory = output / str(i)
        ini = ROOT / entry["ini"]
        command = [str(ROOT / "bin/inet"), "--"+mode, "-u", "Cmdenv",
                   "-f", str(ini), "-c", entry["config"], "-r", "0", "--seed-set=0",
                   f"--result-dir={directory}"]
        if horizon is not None:
            command.append(f"--sim-time-limit={horizon}s")
        outcome = execute_isolated(command, ini, ROOT, directory, timeout)
        status = None if outcome["status"] == "timeout" else outcome["status"]
        entry.update(returncode=status, log=str(directory / "simulation.log"), horizon_override_s=horizon)
        print(entry["ini"], entry["config"], "PASS" if status == 0 else "TIMEOUT" if status is None else "FAIL", flush=True)
    (output / "smoke.json").write_text(json.dumps(selected, indent=2))
    require(all(entry["returncode"] == 0 for entry in selected), "catalogue smoke failures")


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def environment(mode):
    library = ROOT / "src" / ("libINET_dbg.so" if mode == "debug" else "libINET.so")
    return dict(schema=1, mode=mode, binary=str(library), binary_sha256=digest(library),
                revision=subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=ROOT, text=True).strip(),
                working_tree=subprocess.check_output(["git", "status", "--short"], cwd=ROOT, text=True).splitlines(),
                python=os.sys.version, packages=sorted({d.metadata["Name"] + "==" + d.version
                                                        for d in metadata.distributions() if d.metadata["Name"]}),
                feature_state_sha256=digest(ROOT / ".oppfeaturestate") if (ROOT / ".oppfeaturestate").exists() else None)


def manifest(directory, paths, origin, license_id, version, calibration=None):
    root = directory.resolve()
    files = []
    for relative in sorted(set(paths)):
        path = (root / relative).resolve()
        require(path.is_relative_to(root) and path.is_file(), f"invalid dataset file {relative}")
        files.append(dict(path=path.relative_to(root).as_posix(), bytes=path.stat().st_size, sha256=digest(path)))
    require(files and origin and license_id and version, "missing dataset provenance")
    result = dict(schema=1, version=version, origin=origin, license=license_id, files=files)
    if calibration is not None:
        require(calibration in {entry["path"] for entry in files}, "calibration metadata must be a listed file")
        result["calibration"] = calibration
    return result


def verify_manifest(directory, report):
    require(report["schema"] == 1, "unsupported manifest schema")
    rebuilt = manifest(directory, [record["path"] for record in report["files"]],
                       report["origin"], report["license"], report["version"], report.get("calibration"))
    require(rebuilt == report, "dataset provenance verification failed")


def maturity(output):
    source = ROOT / "plan/pending/maritime-inventory.md"
    rows = [line.strip("| ").split(" | ") for line in source.read_text().splitlines() if line.startswith("| ")]
    require(len(rows) >= 3, "missing maturity inventory")
    # Preserve the ledger's item-level qualifications instead of assigning a
    # fabricated numeric maturity score to heterogeneous models.
    parts = ["<!doctype html><meta charset=utf-8><title>Maritime model evidence</title>",
             "<style>body{font:16px/1.6 system-ui;color:#12364f;background:#eef5f8;margin:2rem}main{max-width:1000px;margin:auto}article{background:white;border:1px solid #c8dce7;border-radius:8px;padding:1rem;margin:1rem 0}h2{font-size:1.15rem;color:#006d66}small{color:#46677e}</style>",
             "<main><h1>Maritime model evidence</h1><p>Search the current evidence inventory by technology or validation scope.</p>",
             "<p>Standards-derived claims cite the implemented protocol subset. Analytical models are deterministic approximations. Synthetic cases use controlled inputs. Waveform-calibrated receiver profiles use signal simulations. Field-validated claims require independent measurements.</p>",
             f'<p><a href="{html.escape(os.path.relpath(source, output.resolve().parent), quote=True)}">Model maturity inventory and evidence</a></p>',
             "<input id=q type=search placeholder='Technology or evidence' oninput=\"for(const a of document.querySelectorAll('article'))a.hidden=!a.textContent.toLowerCase().includes(this.value.toLowerCase())\">"]
    for area, evidence, scope in rows[1:]:
        evidence = re.sub(r"\[([^\]]+)\]\([^)]+\)", r"\1", evidence)
        scope = re.sub(r"\[([^\]]+)\]\([^)]+\)", r"\1", scope)
        parts.append(f"<article><h2>{html.escape(area)}</h2><p>{html.escape(evidence)}</p><small>{html.escape(scope)}</small></article>")
    parts.append("</main>")
    output.write_text("\n".join(parts))


def collection_controls(directory):
    """Direct kinematic and energy checks for the fixed cooperative collection fixture."""
    cases = {}
    for config in ("NoCharge", "RadioOnly", "Cooperative"):
        with (directory / f"{config}-#0.sca").open() as stream:
            values = {}
            for line in stream:
                if line.startswith(("par CooperativeCollection.", "scalar CooperativeCollection.")):
                    kind, module, name, value = line.strip().split(maxsplit=3)
                    values[(kind, module.removeprefix("CooperativeCollection."), name)] = value
                elif line.startswith("attr configname "):
                    require(line.split()[2] == config, "wrong collection configuration")
                elif line.startswith("attr seedset "):
                    require(line.split()[2] == "0", "wrong collection seed")
            cases[config] = values
    expected = []
    with (directory / "NoCharge-#0.vec").open() as stream:
        vectors = {}
        positions = {"dataMule": [], "eastMule": []}
        for line in stream:
            if line.startswith("vector "):
                _, ID, module, metric, *_ = line.split()
                name = module.removeprefix("CooperativeCollection.").removesuffix(".mobility")
                if name in positions and metric == "positionX:vector":
                    vectors[ID] = name
            elif line.split() and line.split()[0] in vectors:
                ID, event, tick, value = line.split()
                positions[vectors[ID]].append((float(tick), float(value)))
    for index, (node, destination, turning_time) in enumerate((("dataMule", 0, 5), ("eastMule", 24, 7))):
        direction = 1 if destination > 10 else -1
        samples = positions[node]
        require(samples and max(t for t, _ in samples) >= 2*turning_time, "incomplete trajectory")
        # With two metres per second and an immediate turn, signed distance
        # from the depot is triangular in time.
        max_error = max(abs(value - (10 + direction*2*max(0, min(t, 2*turning_time-t))))
                        for t, value in samples)
        require(max_error < 1e-8, f"{node} deviates from reference trajectory")
        initial = ("par", node + ".energyStorage", "initialCapacity")
        battery = ("scalar", node + ".energyStorage", "residualEnergyCapacity:last")
        drive = ("par", f"drive[{index}]", "phases")
        require(all(values[initial] == "1000J" for values in cases.values()), "different battery capacity")
        require(cases["NoCharge"][drive] == f'"[{{power: 3W, start: 0s}}, {{power: 0W, start: {2*turning_time}s}}]"',
                "different drive schedule")
        drive_energy = 3 * 2 * turning_time
        measured = float(cases["RadioOnly"][battery])-float(cases["NoCharge"][battery])
        replenished = float(cases["Cooperative"][battery])-float(cases["NoCharge"][battery])
        require(abs(measured-drive_energy)<0.021 and abs(replenished-drive_energy)<0.021,
                f"{node} energy accounting disagrees with rectangular drive integral")
        expected.append(dict(node=node, checked_samples=len(samples), maximum_position_error_m=max_error,
                             expected_propulsion_j=drive_energy, measured_propulsion_j=measured,
                             measured_replenishment_j=replenished))
    return expected


def profile_exports(directory):
    reports = []
    for path in sorted(directory.glob("*/results.csv")):
        with path.open() as stream:
            rows = csv.DictReader(stream)
            attrs = {}
            for row in rows:
                if row["type"] == "runattr":
                    attrs[row["attrname"]] = row["attrvalue"]
                if "configname" in attrs and "seedset" in attrs:
                    break
        start = time.perf_counter()
        result = Results(path, attrs["configname"], int(attrs["seedset"]))
        reports.append(dict(file=str(path), bytes=path.stat().st_size, parse_seconds=time.perf_counter()-start,
                            recorded_values=len(result.data)))
    require(reports, "no CSV-R exports")
    return reports


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    subs = parser.add_subparsers(dest="action", required=True)
    command = subs.add_parser("catalogue")
    command.add_argument("--match", default=".")
    command = subs.add_parser("smoke")
    command.add_argument("output", type=Path)
    command.add_argument("--match", required=True)
    horizon = command.add_mutually_exclusive_group()
    horizon.add_argument("--horizon", type=float, default=1)
    horizon.add_argument("--full", action="store_true", help="run the configured simulation duration")
    command.add_argument("--timeout", type=float, default=120, help="wall time limit per selected run (seconds)")
    command.add_argument("--first-per-ini", action="store_true", help="run the first matching declaration in each INI")
    command.add_argument("--mode", choices=("release", "debug"), default="release")
    command = subs.add_parser("sensitivity")
    command.add_argument("output", type=Path)
    command.add_argument("--mode", choices=("release", "debug"), default="release")
    command = subs.add_parser("compare")
    command.add_argument("reference", type=Path)
    command.add_argument("candidate", type=Path)
    command = subs.add_parser("manifest")
    command.add_argument("directory", type=Path)
    command.add_argument("--origin", required=True)
    command.add_argument("--license", required=True)
    command.add_argument("--version", required=True)
    command.add_argument("--calibration", help="relative path of a listed calibration record or design")
    command.add_argument("files", nargs="+")
    command = subs.add_parser("verify")
    command.add_argument("directory", type=Path)
    command.add_argument("manifest", type=Path)
    command = subs.add_parser("dashboard")
    command.add_argument("output", type=Path)
    command = subs.add_parser("profile")
    command.add_argument("directory", type=Path)
    command = subs.add_parser("collection-controls")
    command.add_argument("directory", type=Path)
    args = parser.parse_args()
    if args.action == "catalogue":
        value = select_entries(args.match)
    elif args.action in ("smoke", "sensitivity"):
        require(Path(os.environ.get("INET_ROOT", "")).resolve() == ROOT, "load INET environment")
        args.output.mkdir()
        provenance = environment(args.mode)
        (args.output / "environment.json").write_text(json.dumps(provenance, indent=2))
        if args.action == "smoke":
            require(math.isfinite(args.horizon) and args.horizon > 0, "invalid smoke horizon")
            require(math.isfinite(args.timeout) and args.timeout > 0, "invalid wall timeout")
            smoke(args.output.resolve(), args.match, args.mode, None if args.full else args.horizon,
                  args.timeout, args.first_per_ini)
        else:
            sensitivity(args.output.resolve(), args.mode)
        require(digest(Path(provenance["binary"])) == provenance["binary_sha256"],
                "INET library changed during experiment")
        return
    elif args.action == "compare":
        value = compare_runs(json.loads(args.reference.read_text()), json.loads(args.candidate.read_text()))
    elif args.action == "manifest":
        value = manifest(args.directory, args.files, args.origin, args.license, args.version, args.calibration)
    elif args.action == "verify":
        verify_manifest(args.directory, json.loads(args.manifest.read_text()))
        return
    elif args.action == "dashboard":
        maturity(args.output)
        return
    elif args.action == "collection-controls":
        value = collection_controls(args.directory)
    else:
        value = profile_exports(args.directory)
    print(json.dumps(value, indent=2, allow_nan=False))


if __name__ == "__main__":
    main()
