#!/usr/bin/env python3
"""Run the paired ocean missions and verify source records against native results."""
# SPDX-License-Identifier: LGPL-3.0-or-later
import argparse
import csv
import json
import math
from pathlib import Path
import struct
import subprocess
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
from observatory import HEADER, PREFIX, read_results, require

# Generated, admitted at the buoy, unique at shore, additional shore receipts.
FULL = (6, 6, 6, 0)
CASES = {
    "Storm": ((6, 4, 4, 0), (6, 5, 5, 0)),
    "Offshore": ((6, 3, 3, 0), FULL),
    "Tsunami": (FULL, FULL),
    "Port": ((6, 6, 3, 0), FULL),
    "Rescue": ((6, 4, 4, 0), (6, 7, 6, 1)),
    "Arctic": ((6, 6, 4, 0), FULL),
    "Reef": ((10, 10, 10, 0), (7, 7, 7, 0)),
    "Cable": ((6, 3, 3, 0), FULL),
}


def noise_levels(params):
    """Integrate the analytical scenario spectrum in the configured 4160 Hz band."""
    prefix = "acousticMedium.backgroundNoise."
    if prefix + "power" in params:
        return [(0, float(params[prefix+"power"].removesuffix("dBm")))]
    shipping = float(params[prefix+"shippingActivity"])
    wind = float(params[prefix+"windSpeed"].removesuffix("mps"))
    power = 0
    for midpoint in range(9445, 13600, 10):
        f = midpoint / 1000
        log = math.log10(f)
        levels = (17 - 30*log, 40 + 20*(shipping-0.5) + 26*log - 60*math.log10(f+0.03),
                  50 + 7.5*math.sqrt(wind) + 20*log - 40*math.log10(f+0.4), -15 + 20*log)
        power += 10 * 1e-12 / (1025*1500) * sum(10**(db/10) for db in levels)
    schedule = json.loads(json.loads(params[prefix+"scaleSchedule"])).split()
    return [(float(t), 10*math.log10(1000*power*float(scale)))
            for t, scale in zip(schedule[::2], schedule[1::2], strict=True)]


def snapshots(run, path):
    """Compute one-second AUV to buoy estimates, exclusive of packet interference."""
    params = {}
    with path.open() as stream:
        seed = None
        for line in stream:
            if line.startswith("attr seedset "):
                seed = line.split()[2]
            if line.startswith("par " + PREFIX):
                _, module, key, value = line.rstrip().split(maxsplit=3)
                params[module[len(PREFIX):]+"."+key] = value
        require(seed == "0", "Expected seed set 0")

    def get(key, unit):
        require(params[key].endswith(unit), f"Unexpected unit for {key}")
        return float(params[key].removesuffix(unit))

    tx = "auv.wlan[0].radio.transmitter.analogModel."
    receiver = "gateway.wlan[1].radio.receiver."
    loss = "acousticMedium.pathLoss."
    freq = get(tx+"centerFrequency", "Hz")
    require(freq == 11520 and get(tx+"bandwidth", "Hz") == 4160 and get(loss+"referenceDistance", "m") == 1,
            "The analytical overlay requires the mission frequency band and a one-metre reference")
    power = 10*math.log10(1000*get(tx+"power", "W"))
    speed = get("acousticMedium.propagation.propagationSpeed", "mps")
    sensitivity = get(receiver+"analogModel.defaultSensitivity", "dBm")
    threshold = get(receiver+"snirThreshold", "dB")
    extinction = get("opticalMedium.pathLoss.extinctionCoefficient", "per_m")
    rate = 2*math.pi / get("gateway.mobility.wavePeriod", "s")
    pitch = get("gateway.mobility.pitchAmplitude", "deg")
    amplitude = get("gateway.mobility.heaveAmplitude", "m")
    noise = noise_levels(params)
    squared = (freq/1000)**2
    absorption = (0.11*squared/(1+squared) + 44*squared/(4100+squared) + 0.000275*squared + 0.003)/1000
    positions = run["positions"]
    vx = positions["auv"][1][1] - positions["auv"][0][1]
    result = []
    for a, b in zip(positions["auv"], positions["gateway"], strict=True):
        t = a[0]
        distance = math.dist(a[1:], b[1:])
        received = power - 10*float(params[loss+"spreadingFactor"])*math.log10(distance) - absorption*(distance-1)
        if params[loss+"enableDopplerPenalty"] == "true":
            vz = amplitude * rate * math.cos(rate*t)
            radial = ((a[1]-b[1])*vx - (a[3]-b[3])*vz) / distance
            received -= 10*math.log10(1 + (freq*radial/speed/get(loss+"dopplerCoherenceBandwidth", "Hz"))**2)
        background = next(db for start, db in reversed(noise) if start <= t)
        margin = received - max(sensitivity, background + threshold)
        result.append(dict(time=t, noiseDbm=round(background, 3), extinctionPerM=extinction,
                           soundSpeed=speed, heaveM=round(amplitude*math.sin(rate*t), 3),
                           pitchDeg=round(pitch*math.sin(rate*t), 3), depthM=-a[3],
                           rxDbm=round(received, 3), marginDb=round(margin, 3)))
    return result


def offers(path):
    with path.open(newline="") as stream:
        return [(row["origin"], row["timeSeconds"], row["recordHex"])
                for row in csv.DictReader(stream) if row["kind"] in ("sent", "refused")]


def compare(mission, pair, inputs):
    fixed, alternative = pair
    if mission == "Reef":
        # The wire sequence changes after suppression. Match sample times and
        # the encoded sample index and temperature, excluding the record header.
        def samples(rows):
            return [(t, wire[2*HEADER.size:]) for node, t, wire in rows if node == "42"]
        baseline = samples(inputs[0])
        require(len(baseline) == 7 and
                [row for row in inputs[0] if row[0] == "202"] == [row for row in inputs[1] if row[0] == "202"]
                and samples(inputs[1]) == [baseline[i] for i in (0, 2, 3, 5)], "Reef sample mismatch")
        for run, rows in zip(pair, inputs, strict=True):
            run["temperature"] = []
            for time, wire in samples(rows):
                version, unit, index, value = struct.unpack(">BBQd", bytes.fromhex(wire))
                require(version == 1 and unit == 1 and math.isfinite(value), "Expected one Celsius reading per record")
                run["temperature"].append(dict(time=float(time), sample=index, celsius=value))
        require([max(s["celsius"] for s in r["temperature"]) for r in pair] == [16.5, 16.3],
                "Unexpected reef peak temperatures")
    else:
        require(inputs[0] == inputs[1], f"{mission} changed the source workload")
    if mission == "Storm":
        for run in pair:
            lost = {r["created"] for r in run["records"] if r["received"] is None}
            require(lost == ({64, 71} if run is fixed else {71}), "Unexpected storm losses")
            env = run["environment"]
            require(env[69]["marginDb"] > 0 > env[71]["marginDb"] and env[72]["marginDb"] > 0,
                    "Expected the acoustic outage only during the pulse")
    if mission == "Tsunami":
        def first_alarm(run):
            return min(r["received"] for r in run["records"] if r["source"] == 42)
        require(abs(first_alarm(fixed)-first_alarm(alternative)-45) < 1e-6, "Unexpected alarm latency")


def collect(directory, mode=None):
    if mode:
        directory.mkdir(parents=True, exist_ok=False)
    runs = []
    for mission, expected in CASES.items():
        inputs = []
        for policy, counts in zip(("Fixed", "Adaptive"), expected, strict=True):
            config = mission + policy
            if mode:
                command = ["inet", "--"+mode, "-u", "Cmdenv", "-f", "missions.ini", "-c", config,
                           "-r", "0", "--check-signals=true", f"--result-dir={directory}"]
                log = directory / (config+".log")
                with log.open("w") as stream:
                    status = subprocess.run(command, cwd=HERE, stdout=stream, stderr=subprocess.STDOUT)
                require(status.returncode == 0, f"{config} failed, see {log}")
            run = read_results(directory, config, reconstruct_positions=True)
            require(run["horizon"] == 240 and run["counts"] == counts,
                    f"{config} expected 240 s and {counts}, received {run['horizon']} s and {run['counts']}")
            run.update(mission=mission, policy=policy, environment=snapshots(run, directory/(config+"-#0.sca")))
            runs.append(run)
            inputs.append(offers(directory/(config+"-0.csv")))
            print(config, *counts, run["radioJoules"], flush=True)
        compare(mission, runs[-2:], inputs)
    return runs


def export(runs, output):
    output.mkdir(parents=True, exist_ok=True)
    data = json.dumps(runs, allow_nan=False, separators=(",", ":"))
    (output / "missions.json").write_text(data)
    html = (HERE / "dashboard.html").read_text()
    marker = '<script id="demo" type="application/json">null</script>'
    require(html.count(marker) == 1, "Missing dashboard placeholder")
    example = data.replace("<", "\\u003c")
    (output / "compare.html").write_text(html.replace(marker, marker.replace("null", example)))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path, help="directory for the native simulation outputs")
    parser.add_argument("--run", action="store_true", help="create the directory and run INET first")
    parser.add_argument("--mode", choices=("release", "debug"), default="release")
    parser.add_argument("--report", type=Path, help="also generate an illustrated report in this directory")
    parser.add_argument("--pdf", action="store_true", help="include the PDF report using WeasyPrint")
    args = parser.parse_args()
    if args.pdf and not args.report:
        parser.error("--pdf requires --report")
    results = collect(args.directory.resolve(), args.mode if args.run else None)
    export(results, args.directory)
    if args.report:
        from report import render
        render(results, args.report, args.pdf)
