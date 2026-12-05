#!/usr/bin/env python3
"""Verify the SUMO traffic overlays, building obstruction, and hazard response."""

import argparse
from decimal import Decimal
from pathlib import Path
import re
import subprocess


EVENT_TIME = re.compile(r"^E # \d+ t (\S+)")
SUMO_RECORD = re.compile(r"^- (?:\[DETAIL\]|DETAIL:)\s+SUMO (.*)$")
PACKET_RECORD = re.compile(
    r"^- (?:\[INFO\]|INFO:)\s+(Transmission (?:started|ended)|Reception (?:started|ended)|Received packet):"
    r".*?\b((?:sumo-broadcast|building-broadcast|hazard-warning)-\d+)\b"
)


def require(condition, message):
    if not condition:
        raise ValueError(message)


def read_trace(path):
    records = []
    with path.open() as stream:
        time = None
        for line in stream:
            event = EVENT_TIME.match(line)
            if event:
                time = Decimal(event[1])
            traffic = SUMO_RECORD.match(line)
            if traffic:
                records.append((time, "traffic", *traffic[1].split()))
            packet = PACKET_RECORD.match(line)
            if packet:
                records.append((time, *packet.groups()))
    return records


def run_showcase(root, output, directory, name, config="General", backend=None, overrides=(), error=None):
    logfile = output / f"{name}.log"
    eventlog = output / f"{name}.elog"
    command = [
        "inet", "--debug", "-u", "Cmdenv", "-c", config, "-r", "0", "--record-eventlog=true",
        f"--eventlog-file={eventlog}", f"--result-dir={output / name}", "--cmdenv-express-mode=false",
        "--**.cmdenv-log-level=detail", *overrides,
    ]
    if backend is not None:
        command.append(f'--*.sumoManager.backend="{backend}"')
    with logfile.open("w") as stream:
        result = subprocess.run(command, cwd=root / "showcases" / directory,
                                stdout=stream, stderr=subprocess.STDOUT, timeout=30, check=False)
    if error is not None:
        require(result.returncode and error in logfile.read_text(), f"Missing error {error!r} in {logfile}")
        return None
    require(result.returncode == 0, f"Simulation failed. See {logfile}")
    return read_trace(eventlog)


def check_markers(run):
    enabled = run("mobility/sumo/basic", "markers-on", "BackgroundTraffic", overrides=("--cmdenv-fake-gui=true",))
    disabled = run("mobility/sumo/basic", "markers-off", "NoTrafficMarkers", overrides=("--cmdenv-fake-gui=true",))
    require(enabled == disabled, "The vehicle marker layer changed the traffic or packet trace")
    departures = [(time, fields[1]) for time, kind, *fields in enabled if kind == "traffic" and fields[0] == "departed"]
    arrivals = [(time, fields[1]) for time, kind, *fields in enabled if kind == "traffic" and fields[0] == "arrived"]
    require((Decimal("0.6"), "background") in departures and any(car == "background" for _, car in arrivals),
            "The unbound vehicle did not enter and leave the scenario")
    print("Background vehicle entered and left with identical traffic and packets in both runs")


def check_buildings(run):
    clear = run("wireless/sumobuildings", "clear-path")
    blocked = run("wireless/sumobuildings", "blocked-path", "Obstructed")
    for records, delivered in ((clear, 1), (blocked, 0)):
        transmissions = [record for record in records if record[1:] == ("Transmission started", "building-broadcast-0")]
        deliveries = [record for record in records if record[1:] == ("Received packet", "building-broadcast-0")]
        require(len(transmissions) == 1 and len(deliveries) == delivered, "Unexpected building broadcast outcome")
    print("Both building runs transmitted. Only the unobstructed path delivered the broadcast")


def check_warning(run):
    directory = "mobility/sumo/hazardwarning"
    no_response = run(directory, "warning-no-response", "NoResponse")
    baseline = None
    for backend in ("traci", "embedded"):
        response = run(directory, f"warning-{backend}", backend=backend)
        if baseline is not None:
            require(response == baseline, "The hazard warning traces differ between SUMO backends")
        baseline = response
        deliveries = [record for record in response if record[1:] == ("Received packet", "hazard-warning-0")]
        control_deliveries = [record for record in no_response if record[1:] == ("Received packet", "hazard-warning-0")]
        require(len(deliveries) == 1 and deliveries == control_deliveries,
                "The hazard warning was not delivered once at the same time in both runs")
        received = deliveries[0][0]
        boundary = Decimal("0.2")
        require(Decimal("0.135") < received < boundary, "The warning was delivered outside its intended step")
        commands = [record for record in response if record[1:4] == ("traffic", "set", "speed")]
        require(commands == [(boundary, "traffic", "set", "speed", "lead", "14.7")],
                "The speed command was not submitted at 200 ms")
        require(response.index(commands[0]) > response.index((boundary, "traffic", "step", "0.2")),
                "The speed command preceded the boundary snapshot")
        committed = [record for record in response if record[0] <= boundary and record not in commands]
        control = [record for record in no_response if record[0] <= boundary]
        require(committed == control, "The response affected traffic before the command boundary")
        next_tick = Decimal("0.3")
        speeds = []
        for records in (no_response, response):
            samples = [record for record in records if record[:4] == (next_tick, "traffic", "sample", "lead")]
            require(len(samples) == 1, "Missing lead sample at 300 ms")
            speeds.append(float(samples[0][-2]))
        require(speeds == [15, 14.7], f"Unexpected response speeds at 300 ms: {speeds}")
        print(f"{backend}: warning delivered at {received} s, command at {boundary} s, response at {next_tick} s")


def check_lights(run, root, output):
    directory = "mobility/sumo/trafficlights"
    traci = run(directory, "lights-traci", overrides=("--cmdenv-fake-gui=true",))
    embedded = run(directory, "lights-embedded", backend="embedded")
    without_signals = run(directory, "lights-off", "NoSignalOverlay")
    require(traci == embedded, "Traffic-light traces differ between SUMO backends")
    require([record for record in traci if record[2] != "signal"] == without_signals,
            "Traffic-light collection or rendering changed vehicle motion")
    states = [(time, fields[2]) for time, kind, *fields in traci if kind == "traffic" and fields[:2] == ["signal", "crossing"]]
    require(len(states) == 32, "Expected a controller state at every traffic tick")
    for time, state in states:
        expected = "Gr" if time <= Decimal("1") else "yr" if time <= Decimal("1.5") else "rg"
        require(state == expected, f"Unexpected traffic-light state {state} at {time} s")

    original = (root / "showcases" / directory / "roads.net.xml").read_text()
    overlay = output / "bad-link-index.net.xml"
    overlay.write_text(original.replace('tl="crossing" linkIndex="0"', 'tl="crossing" linkIndex="9"', 1))
    run(directory, "lights-bad-index", overrides=(
        "--cmdenv-fake-gui=true", f'--*.lightVisualizer.roadNetwork=xmldoc("{overlay}")',
    ), error="traffic light 'crossing' linkIndex 9 is out of range for movement 'southIn_0' to 'eastOut_0'")
    print("Both backends reported the same signal phases. The mismatched overlay reported its invalid movement index")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[3]
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=True)

    def run(*args, **kwargs):
        return run_showcase(root, output, *args, **kwargs)

    try:
        check_markers(run)
        check_buildings(run)
        check_warning(run)
        check_lights(run, root, output)
    except (ValueError, subprocess.TimeoutExpired) as error:
        parser.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()
