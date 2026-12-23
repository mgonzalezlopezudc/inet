#!/usr/bin/env python3
"""Verify SUMO traffic observations, overlays, building obstruction, and wireless communication."""

import argparse
from decimal import Decimal
import json
from pathlib import Path
import re
import subprocess
import xml.etree.ElementTree as ET


EVENT_TIME = re.compile(r"^E # \d+ t (\S+)")
SUMO_RECORD = re.compile(r"^- (?:\[DETAIL\]|DETAIL:)\s+SUMO (.*)$")
PACKET_RECORD = re.compile(
    r"^- (?:\[INFO\]|INFO:)\s+(Transmission (?:started|ended)|Reception (?:started|ended)|Received packet):"
    r".*?\b((?:sumo-broadcast|building-broadcast|hazard-warning|signal-advisory|pedestrian-beacon)-\d+)\b"
)


def require(condition, message):
    if not condition:
        raise ValueError(message)


def read_trace(path, radio_positions=False):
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
                if radio_positions and packet[1] in ("Transmission started", "Reception started"):
                    position = re.search(r"startPosition = \(([-0-9.]+), ([-0-9.]+), ([-0-9.]+)\)", line)
                    require(position is not None, "Missing radio position")
                    records.append((time, "radio position", packet[1], *position.groups()))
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
    return read_trace(eventlog, radio_positions=name.startswith("sampled-radio-"))


def check_markers(run):
    enabled = run("mobility/sumo/basic", "markers-on", "BackgroundTraffic", overrides=("--cmdenv-fake-gui=true",))
    disabled = run("mobility/sumo/basic", "markers-off", "NoTrafficMarkers", overrides=("--cmdenv-fake-gui=true",))
    require(enabled == disabled, "The vehicle marker layer changed the traffic or packet trace")
    larger = run("mobility/sumo/basic", "markers-large", "BackgroundTraffic", overrides=(
        "--cmdenv-fake-gui=true", '--*.trafficVisualizer.vehicleIcon="misc/sumocar_l"',
    ))
    require(enabled == larger, "Changing the vehicle icon size changed the traffic or packet trace")
    departures = [(time, fields[1]) for time, kind, *fields in enabled if kind == "traffic" and fields[0] == "departed"]
    arrivals = [(time, fields[1]) for time, kind, *fields in enabled if kind == "traffic" and fields[0] == "arrived"]
    require((Decimal("0.6"), "background") in departures and any(car == "background" for _, car in arrivals),
            "The unbound vehicle did not enter and leave the scenario")
    print("Background vehicle entered and left with identical traffic and packets in both runs")


def check_sampled_radio_positions(run):
    directory = "mobility/sumo/basic"
    bounds = (
        "--*.*.mobility.constraintAreaMinX=-20m",
        "--*.*.mobility.constraintAreaMinY=0m",
        "--*.*.mobility.constraintAreaMaxY=50m",
    )
    cache = (
        '--*.radioMedium.neighborCache.typename="QuadTreeNeighborCache"',
        "--*.radioMedium.neighborCache.maxNumOfPointsPerQuadrant=1",
        "--*.radioMedium.neighborCache.refillPeriod=3ms",
    )
    radio = (
        '--*.radioMedium.rangeFilter="communicationRange"',
        "--*.radioMedium.mediumLimitCache.centerFrequency=2417MHz",
        "--*.radioMedium.mediumLimitCache.minReceptionPower=-61.19dBm",
        "--*.radioMedium.mediumLimitCache.maxCommunicationRange=11.36m",
        "--*.*.wlan[0].radio.receiver.sensitivity=-61.19dBm",
        "--*.lead.app[0].startTime=200ms",
        "--*.*.mobility.constraintAreaMaxX=40.2m",
        "--sim-time-limit=204ms",
    )
    control = run(directory, "sampled-radio-control", overrides=bounds + radio)
    cached = run(directory, "sampled-radio-quadtree", overrides=bounds + radio + cache)
    require(control == cached, "QuadTree changed the packet or traffic trace across the SUMO step")
    boundary = Decimal("0.2")
    for vehicle, x in (("lead", "21.5"), ("follow", "10.2")):
        pose = (boundary, "traffic", "pose", vehicle, x, "10", "0", "0")
        send = (boundary, "Transmission started", "sumo-broadcast-0")
        require(pose in cached and cached.index(pose) < cached.index(send),
                f"{vehicle} pose was not updated before the broadcast")
    require((boundary, "radio position", "Transmission started", "21.5", "10", "0") in cached and
            any(record[1:] == ("radio position", "Reception started", "10.2", "10", "0") for record in cached),
            "Radio did not use both updated vehicle positions")
    stale = run(directory, "sampled-radio-stale", overrides=bounds + radio + (
        '--*.follow.mobility.typename="StationaryMobility"',
        "--*.follow.mobility.initFromDisplayString=false", "--*.follow.mobility.initialZ=0m",
    ))
    require((boundary, "radio position", "Transmission started", "21.5", "10", "0") in stale and
            not any(record[1:] == ("Received packet", "sumo-broadcast-0") for record in stale),
            "A receiver left at the previous 10 m position should miss the broadcast")
    require(sum(record[1:] == ("Received packet", "sumo-broadcast-0") for record in cached) == 1,
            "The in-range broadcast should be delivered once after the position update")
    run(directory, "sampled-radio-outside-bounds", overrides=bounds + cache + (
        "--*.*.mobility.constraintAreaMaxX=22m", "--sim-time-limit=350ms",
    ), error="SUMO step at t=0.3 failed: SUMO vehicle 'lead' position (23, 10, 0) m is outside its mobility bounds")
    print("Both radio runs delivered the broadcast at the SUMO step. The invalid pose was rejected at its source")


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
        requests = [record for record in response if record[1:4] == ("traffic", "requested", "speed")]
        require(requests == [(received, "traffic", "requested", "speed", "lead", "14.7",
                              "owner=SumoHazardWarning.lead.app[0]")],
                "Expected one speed request from the lead vehicle at warning reception")
        commands = [record for record in response if record[1:4] == ("traffic", "set", "speed")]
        require(commands == [(boundary, "traffic", "set", "speed", "lead", "14.7")],
                "The speed command was not submitted at 200 ms")
        require(response.index(commands[0]) > response.index((boundary, "traffic", "step", "0.2")),
                "The speed command preceded the boundary snapshot")
        committed = [record for record in response if record[0] <= boundary and record not in commands and record not in requests]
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


def traffic_motion(records):
    return [record for record in records if record[1] == "traffic" and record[2] in {"departed", "sample", "arrived"}]


def copy_sumo_config(base, output, name):
    config = ET.parse(base)
    for element in config.getroot().find("input"):
        element.set("value", str((base.parent / element.attrib["value"]).resolve()))
    config_path = output / f"{name}.sumocfg"
    return config, config_path


def advisory_trip_config(base, output, name):
    config, config_path = copy_sumo_config(base, output, name)
    database = output / f"{name}.tripinfo.xml"
    ET.SubElement(ET.SubElement(config.getroot(), "output"), "tripinfo-output", value=str(database))
    config.write(config_path, encoding="UTF-8", xml_declaration=True)
    return config_path, database


def pedestrian_samples(trace):
    samples = {}
    for time, kind, *fields in trace:
        if kind == "traffic" and fields[:2] == ["person", "sample"]:
            _, _, person, edge, *pose = fields
            key = time, person
            require(key not in samples, f"Duplicate pedestrian sample {key}")
            samples[key] = edge, *map(float, pose)
    return samples


def compare_pedestrian_samples(samples, reference, name):
    require(samples.keys() == reference.keys(), f"{name}: wrong pedestrian IDs or sample times")
    for key, (edge, x, y, angle, speed) in samples.items():
        expected_edge, expected_x, expected_y, expected_angle, expected_speed = reference[key]
        errors = (x - expected_x, y - expected_y, (angle - expected_angle + 180) % 360 - 180, speed - expected_speed)
        require(edge == expected_edge and all(abs(error) <= 1e-6 for error in errors),
                f"{name}: pedestrian sample {key} is {samples[key]}, expected {reference[key]}")


def pedestrian_crossing_traffic(trace):
    return [record for record in trace if record[1] == "traffic" and (
        record[2] in {"step", "sample", "departed", "arrived", "signal"} or
        record[2:4] in {("person", "sample"), ("person", "departed"), ("person", "arrived")})]


def person_events(trace):
    return [record for record in trace if record[1:4] in {
        ("traffic", "person", "departed"), ("traffic", "person", "arrived")}]


def check_pedestrian_crossing(run, root, output):
    directory = "mobility/sumo/crossing"
    base = root / "showcases" / directory / "traffic.sumocfg"
    fcd_path = output / "pedestrian-crossing.fcd.xml"
    subprocess.run(["sumo", "-c", str(base), "--seed", "42", "--end", "45", "--precision", "6",
                    "--no-step-log", "true", "--fcd-output", str(fcd_path)], check=True, timeout=30)
    reference = {
        (Decimal(tick.get("time")) + Decimal("0.1"), person.get("id")):
        (person.get("edge"), *(float(person.get(key)) for key in ("x", "y", "angle", "speed")))
        for tick in ET.parse(fcd_path).iterfind("timestep")
        for person in tick.findall("person")
    }

    demand = output / "pedestrian-stages.rou.xml"
    routes = ET.Element("routes")
    waiter = ET.SubElement(routes, "person", id="waiter", depart="1", departPos="20", speedFactor="1")
    ET.SubElement(waiter, "stop", lane="southIn_0", endPos="20", duration="1")
    ET.SubElement(waiter, "walk", {"from": "southIn", "to": "northOut", "arrivalPos": "12"})
    rider = ET.SubElement(routes, "person", id="rider", depart="1", departPos="20", speedFactor="1")
    ET.SubElement(rider, "ride", {"from": "southIn", "to": "northOut", "lines": "missingBus"})
    ET.ElementTree(routes).write(demand, encoding="utf-8", xml_declaration=True)
    config, config_path = copy_sumo_config(base, output, "pedestrian-stages")
    config.find("input/route-files").set("value", str(demand))
    config.write(config_path, encoding="utf-8", xml_declaration=True)

    first, last = Decimal("1.1"), Decimal("44.1")
    send_time, next_tick = Decimal("1.135"), Decimal("1.2")
    first_samples = None
    observe = "--*.sumoManager.observePedestrians=true"
    fake_gui = "--cmdenv-fake-gui=true"
    for backend in ("traci", "embedded"):
        on = run(directory, f"pedestrian-data-{backend}", backend=backend,
                 overrides=("--sim-time-limit=45s", fake_gui, observe))
        off = run(directory, f"pedestrian-off-{backend}", backend=backend,
                  overrides=("--sim-time-limit=45s", fake_gui))
        samples = pedestrian_samples(on)
        require(len(samples) == 430, f"{backend}: expected 430 crossing samples")
        compare_pedestrian_samples(samples, reference, backend)
        if first_samples is not None:
            compare_pedestrian_samples(samples, first_samples, "embedded against TraCI")
        first_samples = samples
        require(person_events(on) == [
            (first, "traffic", "person", "departed", "walker"), (last, "traffic", "person", "arrived", "walker"),
        ], f"{backend}: unexpected crossing person trip events")
        require(not pedestrian_samples(off) and not person_events(off), f"{backend}: observation disabled but person data present")
        require([record for record in pedestrian_crossing_traffic(on) if record[2] != "person"] ==
                pedestrian_crossing_traffic(off), f"{backend}: observation changed vehicle or signal records")

        stages = run(directory, f"pedestrian-stages-{backend}", backend=backend, overrides=(
            "--sim-time-limit=2.3s", observe, f'--*.sumoManager.sumoConfiguration={json.dumps(str(config_path))}',
        ))
        stage_samples = pedestrian_samples(stages)
        require(stage_samples and all(person == "waiter" for _, person in stage_samples),
                f"{backend}: a person waiting to board supplied a pose")
        require(all((Decimal(tick) / 10, "waiter") in stage_samples and
                    stage_samples[Decimal(tick) / 10, "waiter"][-1] == 0 for tick in range(11, 21)),
                f"{backend}: the on-foot stop did not supply stationary samples")
        require(stage_samples.get((Decimal("2.2"), "waiter"), ("", 0, 0, 0, 0))[-1] > 0,
                f"{backend}: missing moving sample after the on-foot stop")
        require(person_events(stages) == [
            (first, "traffic", "person", "departed", "rider"), (first, "traffic", "person", "departed", "waiter"),
        ], f"{backend}: missing stop or waiting-to-board departure")

        markers = run(directory, f"pedestrian-markers-{backend}", "PedestrianMarkers", backend, (fake_gui,))
        traffic = pedestrian_crossing_traffic(markers)
        require(traffic == pedestrian_crossing_traffic(on), f"{backend}: pedestrian markers changed the traffic trace")
        for config_name in ("PedestrianBeacon", "PedestrianBeaconNoDelivery"):
            beacon = run(directory, f"{config_name}-{backend}", config_name, backend)
            require(pedestrian_crossing_traffic(beacon) == traffic, f"{backend}/{config_name}: wireless changed traffic")
            creations = [record for record in beacon if record[1:5] == ("traffic", "person", "created", "host")]
            removals = [record for record in beacon if record[1:5] == ("traffic", "person", "removed", "host")]
            require(len(creations) == 1 and creations[0][0] == first and creations[0][5] == "walker" and
                    removals == [(last, "traffic", "person", "removed", "host", "walker")],
                    f"{backend}/{config_name}: unexpected pedestrian host lifetime")
            sent = [record[0] for record in beacon if record[1:] == ("Transmission started", "pedestrian-beacon-0")]
            received = [record[0] for record in beacon if record[1:] == ("Received packet", "pedestrian-beacon-0")]
            require(len(sent) == 1 and send_time <= sent[0] < next_tick, f"{backend}/{config_name}: expected one beacon transmission")
            if config_name == "PedestrianBeacon":
                require(len(received) == 1 and sent[0] < received[0] < next_tick,
                        f"{backend}: expected one beacon delivery before the next traffic tick")
            else:
                require(not received, f"{backend}: beacon received on the wrong channel")
        print(f"{backend}: 430 pedestrian samples matched SUMO and only the matched-channel beacon was delivered")


def check_signal_advisory(run, root, output):
    directory = "mobility/sumo/crossing"
    base = root / "showcases" / directory / "traffic.sumocfg"
    initial_send, boundary, affected = map(Decimal, ("0.135", "0.2", "0.3"))
    results = {}
    for backend in ("traci", "embedded"):
        for variant in ("", "NoResponse", "NoDelivery"):
            name = f"advisory-{backend}-{variant or 'response'}"
            config, tripinfo = advisory_trip_config(base, output, name)
            trace = run(directory, name, "SignalAdvisory" + variant, backend=backend,
                        overrides=(f"--*.sumoManager.sumoConfiguration={json.dumps(str(config))}",))
            sent = [record for record in trace if record[1:4] == ("traffic", "advisory", "sent")]
            require(sent == [(initial_send, "traffic", "advisory", "sent", "crossing", "0.1")], f"{name}: wrong advisory sample or send time")
            frame = [time for time, kind, *fields in trace if kind == "Transmission started" and fields == ["signal-advisory-0"]]
            require(len(frame) == 1 and initial_send <= frame[0] < boundary, f"{name}: missing Wi-Fi transmission before the traffic boundary")
            received = [record for record in trace if record[1:4] == ("traffic", "advisory", "received")]
            requests = [record for record in trace if record[1:4] == ("traffic", "advisory", "requested")]
            speeds = [record for record in trace if record[1:4] == ("traffic", "set", "speed")]
            releases = [record for record in trace if record[1:4] == ("traffic", "released", "speed")]
            if variant == "NoDelivery":
                require(not received, f"{name}: received a broadcast on the wrong channel")
            else:
                require(len(received) == 1 and initial_send < received[0][0] < boundary and received[0][4:] == ("crossing", "0.1"),
                        f"{name}: missing timely delivery of the advertised crossing sample")
            if variant:
                require(not requests and not speeds and not releases, f"{name}: feedback affected a control run")
            else:
                require(requests == [(received[0][0], "traffic", "advisory", "requested", "speed", "crossing", "0", "8")],
                        f"{name}: the delivered advisory did not match the car's movement")
                require(speeds == [(boundary, "traffic", "set", "speed", "northCar", "8")] and
                        trace.index(speeds[0]) > trace.index((boundary, "traffic", "step", "0.2")), f"{name}: wrong speed command boundary")
                require(releases == [(Decimal("1.2"), "traffic", "released", "speed", "northCar")] and
                        trace.index(releases[0]) > trace.index((Decimal("1.2"), "traffic", "step", "1.2")), f"{name}: wrong release boundary")
            motion = traffic_motion(trace)
            for time, expected in [(affected, 8.52 if variant else 8.0)] + ([] if variant else [(Decimal("1.3"), 8.26)]):
                sample = [record for record in motion if record[:4] == (time, "traffic", "sample", "northCar")]
                require(len(sample) == 1 and abs(float(sample[0][-2]) - expected) < 0.01, f"{name}: wrong speed at {time} s")
            equipped = [record[4] for record in trace if record[1:4] == ("traffic", "created", "host")]
            require(equipped == ["northCar"] and any(record[2:4] == ("sample", "eastCar") for record in motion), f"{name}: wrong equipped vehicles")
            timing = {trip.attrib["id"]: tuple(trip.attrib[key] for key in ("duration", "waitingTime", "waitingCount"))
                      for trip in ET.parse(tripinfo).getroot().findall("tripinfo")}
            require(set(timing) == {"northCar", "eastCar"}, f"{name}: missing trip records")
            comparable = motion, received, frame, timing
            if variant in results:
                require(comparable == results[variant], f"{name}: advisory observations differed by backend")
            else:
                results[variant] = comparable
            print(f"{name}: UDP latency {received[0][0] - initial_send if received else 'no delivery'}, "
                  f"signal age {received[0][0] - Decimal('0.1') if received else 'unavailable'}, "
                  f"trip duration, waiting time, waits {timing}")
        require(results[""][1] == results["NoResponse"][1], "The response and no-response runs received the advisory at different times")
        require(results["NoResponse"][0] == results["NoDelivery"][0], "Road traffic differed between feedback-disabled controls")
        passive = run(directory, f"advisory-{backend}-passive", backend=backend)
        require(traffic_motion(passive) == results["NoResponse"][0], f"{backend}: lane and timing observations changed the vehicle trace")
        for rate, expected in [(0, set()), (1, {"northCar", "eastCar"})]:
            trace = run(directory, f"equipment-{backend}-{rate}", "SignalAdvisoryNoResponse", backend=backend,
                        overrides=(f"--*.nodeManager.equipmentRate={rate}",))
            equipped = {record[4] for record in trace if record[1:4] == ("traffic", "created", "host")}
            require(equipped == expected and traffic_motion(trace) == results["NoResponse"][0],
                    f"{backend}: changing equipment rate to {rate} changed the underlying traffic")
        for type_id, expected in [("car", {"eastCar"}), ("absentType", set())]:
            trace = run(directory, f"equipment-{backend}-{type_id}", "SignalAdvisoryNoResponse", backend=backend,
                        overrides=("--*.nodeManager.equipmentRate=1", '--*.nodeManager.vehicleIds="eastCar"',
                                   f"--*.nodeManager.vehicleTypeIds={json.dumps(type_id)}"))
            equipped = {record[4] for record in trace if record[1:4] == ("traffic", "created", "host")}
            require(equipped == expected and traffic_motion(trace) == results["NoResponse"][0],
                    f"{backend}: incorrect combined vehicle type and ID selection")
    run(directory, "equipment-invalid-rate", "SignalAdvisoryNoResponse",
        overrides=("--*.nodeManager.equipmentRate=1.1",), error="equipmentRate must be finite and between 0 and 1")
    run(directory, "equipment-invalid-seed", "SignalAdvisoryNoResponse",
        overrides=("--*.nodeManager.equipmentSeed=-1",), error="equipmentSeed must fit in an unsigned 32-bit integer")
    run(directory, "unknown-detector", "SignalAdvisoryNoResponse",
        overrides=('--*.sumoManager.laneAreaDetectorIds="missing"',), error="Cannot read SUMO lane-area detector 'missing'")


def check_passive_detector(run, root, output):
    directory = "mobility/sumo/crossing"
    base = root / "showcases" / directory / "traffic.sumocfg"
    detectors = ET.Element("additional")
    ET.SubElement(detectors, "laneAreaDetector", id="west", lane="westIn_1", pos="25", endPos="52.8", period="1",
                  timeThreshold="0.5", speedThreshold="0.1", file="detector.xml")
    additional = output / "detector.add.xml"
    ET.ElementTree(detectors).write(additional)
    for backend in ("traci", "embedded"):
        config, config_path = copy_sumo_config(base, output, f"detector-{backend}")
        ET.SubElement(config.getroot().find("input"), "additional-files", value=str(additional))
        config.write(config_path)
        common = (f"--*.sumoManager.sumoConfiguration={json.dumps(str(config_path))}", "--sim-time-limit=16s")
        disabled = run(directory, f"detector-{backend}-disabled", backend=backend, overrides=common)
        enabled = run(directory, f"detector-{backend}-enabled", backend=backend,
                      overrides=(*common, '--*.sumoManager.laneAreaDetectorIds="west"'))
        require(traffic_motion(enabled) == traffic_motion(disabled) and
                (Decimal("4.4"), "traffic", "detector", "west", "1", "1") in enabled and
                not any(record[1:3] == ("traffic", "detector") for record in disabled), f"{backend}: incorrect passive detector sampling")


def check_lights(run, root, output):
    directory = "mobility/sumo/trafficlights"
    traci = run(directory, "lights-traci", overrides=("--cmdenv-fake-gui=true",))
    arrows = run(directory, "lights-arrows", overrides=(
        "--cmdenv-fake-gui=true", "--*.lightVisualizer.displaySignalHeads=false",
    ))
    embedded = run(directory, "lights-embedded", backend="embedded")
    without_signals = run(directory, "lights-off", "NoSignalOverlay")
    require(traci == embedded, "Traffic-light traces differ between SUMO backends")
    require(traci == arrows, "Switching from signal heads to arrows changed the traffic trace")
    require([record for record in traci if record[2] != "signal"] == without_signals,
            "Traffic-light collection or rendering changed vehicle motion")
    states = [(time, fields[2]) for time, kind, *fields in traci if kind == "traffic" and fields[:2] == ["signal", "crossing"]]
    require([time for time, _ in states] == [Decimal(i) / 10 for i in range(1, 33)],
            "Expected exactly one controller state at each traffic tick from 0.1 to 3.2 s")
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


def check_pedestrian_lights(run, output):
    network = output / "crossings.net.xml"
    configuration = output / "crossings.sumocfg"
    generation = subprocess.run([
        "netgenerate", "--grid", "--grid.number", "3", "--default-junction-type", "traffic_light",
        "--sidewalks.guess", "--crossings.guess", "--write-metadata", "false", "--output-file", str(network),
    ], capture_output=True, text=True, timeout=30, check=False)
    require(generation.returncode == 0, f"Could not generate the crossing network: {generation.stderr}")
    configuration.write_text('<configuration><input><net-file value="crossings.net.xml"/></input>'
                             '<time><step-length value="0.1"/></time></configuration>\n')

    directory = "mobility/sumo/trafficlights"
    common = (
        "--sim-time-limit=100ms",
        f'--*.sumoManager.sumoConfiguration="{configuration}"',
        '--*.sumoManager.trafficLightIds="B1"',
        f'--*.roadVisualizer.roadNetwork=xmldoc("{network}")',
    )
    control = run(directory, "crossings-headless", overrides=common + (
        f'--*.lightVisualizer.roadNetwork=xmldoc("{network}")',
    ))

    # Invalid data for an unrequested controller must not prevent B1 selection.
    overlay = output / "crossings-overlay.net.xml"
    geometry = ET.parse(network)
    unrequested = geometry.find("./connection[@tl='A0']")
    unrequested.set("linkIndex", "invalid")
    geometry.write(overlay)
    visible = common + ("--cmdenv-fake-gui=true", f'--*.lightVisualizer.roadNetwork=xmldoc("{overlay}")')
    displayed = run(directory, "crossings-visible", overrides=visible)
    require(control == displayed and any(record[1:4] == ("traffic", "signal", "B1") for record in displayed),
            "The overlay changed the selected SUMO controller trace")

    crossing = next(connection for connection in geometry.findall("./connection[@tl='B1']")
                    if connection.get("to").startswith(":B1_c"))
    crossing.set("linkIndex", "999")
    geometry.write(overlay)
    run(directory, "crossings-bad-index", overrides=visible, error="traffic light 'B1' linkIndex 999 is out of range")
    # This trace checks selection and index validation. It cannot expose canvas
    # contents. SumoTrafficLightOsgVisualization.test inspects a synthetic 3D scene.
    print("The selected controller kept its traffic trace and rejected an invalid pedestrian link index")


def check_3d_crossing(run):
    def host_lifecycle(trace):
        return [record[:6] for record in trace
                if record[1:5] in {("traffic", "person", "created", "host"), ("traffic", "person", "removed", "host")}]

    def beacon(trace):
        return [record for record in trace if record[-1] == "pedestrian-beacon-0"]

    fake_gui = ("--cmdenv-fake-gui=true",)
    for backend in ("traci", "embedded"):
        for config in ("PedestrianMarkers", "PedestrianBeacon"):
            base = run("mobility/sumo/crossing", f"2d-{config}-{backend}", config, backend, fake_gui)
            osg = run("mobility/sumo/osg/crossing", f"3d-{config}-{backend}", config + "3D", backend, fake_gui)
            require(pedestrian_crossing_traffic(osg) == pedestrian_crossing_traffic(base),
                    f"{backend}/{config}: 3D visualization changed the traffic trace")
            require(host_lifecycle(osg) == host_lifecycle(base),
                    f"{backend}/{config}: 3D visualization changed the pedestrian host lifetime")
            require(beacon(osg) == beacon(base), f"{backend}/{config}: 3D visualization changed the beacon trace")
        print(f"{backend}: the 2D and 3D crossing traces match for traffic, host lifecycle, and the beacon")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("--with-osg", action="store_true", help="compare the 2D and 3D crossing configurations")
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[3]
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=True)

    def run(*args, **kwargs):
        return run_showcase(root, output, *args, **kwargs)

    try:
        check_sampled_radio_positions(run)
        check_markers(run)
        check_buildings(run)
        check_warning(run)
        check_signal_advisory(run, root, output)
        check_passive_detector(run, root, output)
        check_lights(run, root, output)
        check_pedestrian_lights(run, output)
        check_pedestrian_crossing(run, root, output)
        if args.with_osg:
            check_3d_crossing(run)
    except (ValueError, subprocess.SubprocessError) as error:
        parser.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()
