#!/usr/bin/env python3
"""Verify the live SUMO showcase from standalone FCD and INET event logs."""

import argparse
from decimal import Decimal
import math
from pathlib import Path
import re
import xml.etree.ElementTree as ET


STEP = Decimal("0.1")
LIMIT = Decimal("21")
VEHICLES = ("follow", "lead")
EVENT_TIME = re.compile(r"^E # \d+ t (\S+)")
LOG_STYLE = re.compile(r"\x1b\[[0-9;]*m")
RADIO_FREQUENCY = re.compile(
    r"^- (?:\[INFO\]|INFO:)\s+Initialized \(inet::physicallayer::Ieee80211Radio\).*?"
    r"transmitter = .*?centerFrequency = (\d+(?:\.\d+)?) ([kMG]?Hz)\b"
)
SUMO_RECORD = re.compile(r"^- (?:\[DETAIL\]|DETAIL:)\s+SUMO (step|departed|arrived|sample|pose) (.*)$")
PACKET_RECORD = re.compile(
    r"^- (?:\[INFO\]|INFO:)\s+(Transmission (?:started|ended)|Reception (?:started|ended)|Received packet):"
    r"(.*?)(\bsumo-broadcast-[01]\b)"
)


def require(condition, message):
    if not condition:
        raise ValueError(message)


def read_trace(path):
    records = []
    with path.open() as stream:
        time = None
        for line in stream:
            frequency = RADIO_FREQUENCY.match(line)
            if frequency:
                records.append((time, "radio-frequency", *frequency.groups()))
            event = EVENT_TIME.match(line)
            if event:
                time = Decimal(event[1])
            traffic = SUMO_RECORD.match(line)
            if traffic:
                records.append((time, traffic[1], *traffic[2].split()))
            packet = PACKET_RECORD.match(line)
            if packet:
                outcome = LOG_STYLE.sub("", packet[2]).strip().split(" (inet::physicallayer::", 1)[0]
                records.append((time, packet[1], packet[3], outcome if packet[1].startswith("Reception") else ""))
    return records


def check_traffic(records, fcd):
    times = [time for time, kind, *_ in records if kind == "step"]
    require(times == [tick * STEP for tick in range(1, int(LIMIT / STEP) + 1)], "Missing or unexpected traffic tick")
    require(all(time == Decimal(value) for time, kind, value, *_ in records if kind == "step"), "Tick timestamp mismatch")
    departures = [(time, fields[0]) for time, kind, *fields in records if kind == "departed"]
    require(departures == [(times[0], vehicle) for vehicle in VEHICLES], f"Unexpected departures: {departures}")
    require(not any(kind == "arrived" for _, kind, *_ in records), "A showcase vehicle arrived before the limit")
    require(fcd and all(key[1] in VEHICLES for key in fcd), "Unexpected vehicles in the FCD file")
    offset = departures[0][0] - min(time for time, _ in fcd)
    require(offset == STEP, f"Unexpected offset from FCD to traffic ticks: {offset}")
    expected_keys = [(time, vehicle) for time in times for vehicle in VEHICLES]
    samples = [(time, fields[0]) for time, kind, *fields in records if kind == "sample"]
    require(samples == expected_keys, "Unexpected traffic sample IDs or order")
    poses = {}
    for time, kind, *fields in records:
        if kind != "pose":
            continue
        vehicle, *values = fields
        x, y, z, yaw = map(float, values)
        reference_x, reference_y, heading = fcd[time - offset, vehicle]
        require(math.dist((x, y, z), (reference_x, reference_y, 0)) <= 0.01,
                f"Position mismatch for {vehicle} at {time}")
        require(abs(math.remainder(yaw - (90 - heading), 360)) <= 0.1,
                f"Heading mismatch for {vehicle} at {time}")
        poses[time, vehicle] = (x, y, z)
    require(list(poses) == expected_keys, "Unexpected mobility pose IDs or order")
    require(poses[STEP, "lead"] == (20, 10, 0), "First lead sample ignored the network coordinates")
    return poses


def check_packets(records, poses):
    unit_scale = {"Hz": 1, "kHz": 1e3, "MHz": 1e6, "GHz": 1e9}
    frequencies = [float(fields[0]) * unit_scale[fields[1]]
                   for _, kind, *fields in records if kind == "radio-frequency"]
    require(len(frequencies) == 2 and frequencies[0] == frequencies[1],
            "Expected both showcase radios to use a common carrier frequency")
    frequency = frequencies[0]
    packets = [record for record in records
               if record[1].startswith(("Transmission ", "Reception ", "Received packet"))]
    for index, expected in enumerate(("successfully for", "ignoring")):
        packet = f"sumo-broadcast-{index}"
        events = [(time, kind, outcome) for time, kind, name, outcome in packets if name == packet]
        kinds = ["Transmission started", "Reception started", "Transmission ended", "Reception ended"]
        if index == 0:
            kinds.append("Received packet")
        require([kind for _, kind, _ in events] == kinds, f"Unexpected packet events for {packet}: {events}")
        started = events[0][0]
        boundary = (started // STEP) * STEP
        require(boundary == (STEP if index == 0 else Decimal("20")), f"Wrong traffic step for {packet}")
        require(all(boundary <= time < boundary + STEP for time, _, _ in events), f"{packet} spans a traffic tick")
        require(events[3][2] == expected, f"Unexpected radio reception for {packet}: {events[3]}")
        distance = math.dist(poses[boundary, "lead"], poses[boundary, "follow"])
        received_power = -20 * math.log10(4 * math.pi * distance * frequency / 299792458)
        if index == 0:
            require(received_power - (-74) >= 10, "Near frame lacks a 10 dB sensitivity margin")
            require(received_power - (-110) - 4 >= 10, "Near frame lacks a 10 dB SNIR margin")
        else:
            require(-74 - received_power >= 10, "Far frame lacks a 10 dB margin below sensitivity")
        print(f"{packet}: {distance:g} m, {received_power:.2f} dBm, transmitted at {started} s, {expected}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("fcd", type=Path)
    parser.add_argument("event_logs", nargs="+", type=Path)
    args = parser.parse_args()
    fcd = {
        (Decimal(tick.get("time")), vehicle.get("id")):
        tuple(float(vehicle.get(field)) for field in ("x", "y", "angle"))
        for tick in ET.parse(args.fcd).getroot().iter("timestep")
        for vehicle in tick.findall("vehicle")
    }
    try:
        reference = read_trace(args.event_logs[0])
        check_packets(reference, check_traffic(reference, fcd))
        for path in args.event_logs[1:]:
            require(read_trace(path) == reference, f"Ordered vehicle and packet records differ in {path}")
    except (ValueError, KeyError) as error:
        parser.exit(1, f"{error}\n")
    print(f"Verified 210 traffic ticks and both broadcasts across {len(args.event_logs)} run(s)")


if __name__ == "__main__":
    main()
