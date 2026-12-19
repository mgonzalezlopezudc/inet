# SPDX-License-Identifier: LGPL-3.0-or-later

"""Convert absolutely scheduled FIBEX FlexRay frame triggerings to an INET schedule."""

import argparse
from pathlib import Path
import xml.etree.ElementTree as ET


def _one(element, name):
    matches = element.findall("{*}" + name)
    if len(matches) != 1:
        raise ValueError(f"Expected one {name} under {element.tag}, found {len(matches)}")
    return matches[0]


def _attribute(element, name):
    value = element.get(name)
    if not value:
        raise ValueError(f"Missing {name} on {element.tag}")
    return value


def _reference(element, name):
    return _attribute(_one(element, name), "ID-REF")


def _number(element, name):
    value = (_one(element, name).text or "").strip()
    if not value.isdecimal():
        raise ValueError(f"Invalid {name} {value!r}")
    return int(value)


def _header_crc(slot, words, key_slot):
    # FlexRay Protocol Specification 3.0.1 §§4.2.8 and 4.5.2. INET sets
    # both sync and startup on a key slot, neither on other slots.
    header = ((3 if key_slot else 0) << 18) | (slot << 7) | words
    crc = 0x01A
    for bit in reversed(range(20)):
        feedback = ((crc >> 10) ^ (header >> bit)) & 1
        crc = (crc << 1) & 0x7FF
        if feedback:
            crc ^= 0x385
    return crc


def _transmissions(elements, nodes, channels, ecus):
    """Join ECU output ports, triggerings and lengths by ID, independent of file order."""
    frames = {_attribute(frame, "ID"): _number(frame, "BYTE-LENGTH")
              for frame in _one(elements, "FRAMES").findall("{*}FRAME")}
    buses = _one(elements, "CHANNELS").findall("{*}CHANNEL")
    if (not channels or set(channels) != {_attribute(bus, "ID") for bus in buses}
            or not set(channels.values()) <= {"A", "B"} or len(set(channels.values())) != len(channels)):
        raise ValueError("Map each FIBEX channel ID to a distinct channel A or B")
    transmitters = _one(elements, "ECUS").findall("{*}ECU")
    if (not ecus or set(ecus) != {_attribute(ecu, "ID") for ecu in transmitters}
            or set(ecus.values()) != set(nodes) or len(ecus) != len(nodes)):
        raise ValueError("Map each FIBEX ECU ID to a distinct template node")

    triggers = {}
    for bus in buses:
        for trigger in bus.findall("{*}FRAME-TRIGGERINGS/{*}FRAME-TRIGGERING"):
            triggers[_attribute(trigger, "ID")] = (bus.get("ID"), trigger)
    if not triggers:
        raise ValueError("No frame triggerings")

    for ecu in transmitters:
        name = ecus[ecu.get("ID")]
        node = nodes[name]
        for connector in ecu.findall("{*}CONNECTORS/{*}CONNECTOR"):
            bus_id = _reference(connector, "CHANNEL-REF")
            channel = channels.get(bus_id)
            if channel is None or channel not in _attribute(node, "channels"):
                raise ValueError(f"Unknown or disconnected channel {bus_id} for {name}")
            for port in connector.findall("{*}OUTPUTS/{*}OUTPUT-PORT"):
                _one(port, "COMPLETE-FRAME")
                ref = _reference(port, "FRAME-TRIGGERING-REF")
                if ref not in triggers:
                    raise ValueError(f"Unknown or multiply assigned frame triggering {ref}")
                trigger_bus, trigger = triggers.pop(ref)
                if trigger_bus != bus_id:
                    raise ValueError(f"Trigger {ref} belongs to another channel")
                frame_id = _reference(trigger, "FRAME-REF")
                length = frames.get(frame_id)
                if length is None or length % 2 or length > 254:
                    raise ValueError(f"Unknown frame or invalid FlexRay byte length for {frame_id}")
                words = length // 2
                timings = trigger.findall(".//{*}ABSOLUTELY-SCHEDULED-TIMING")
                if not timings:
                    raise ValueError(f"Missing absolute timing for {ref}")
                yield node, channel, words, ref, timings
    if triggers:
        raise ValueError(f"Missing output port for {sorted(triggers)}")


def import_schedule(fibex, template, *, channels, ecus):
    """Replace all template transmit buffers. Mappings use FIBEX IDs as keys.

    Both inputs are paths or binary streams. Return an ElementTree ready to
    write. INET validates the template geometry and controller settings.
    """
    source = ET.parse(fibex).getroot()
    if source.tag.split("}")[-1] != "FIBEX":
        raise ValueError("Expected a FIBEX root")
    elements = _one(source, "ELEMENTS")
    ids = set()
    for element in elements.iter():
        if "ID" in element.attrib:
            identifier = _attribute(element, "ID")
            if identifier in ids:
                raise ValueError(f"Duplicate FIBEX ID {identifier}")
            ids.add(identifier)

    cluster = ET.parse(template).getroot()
    if cluster.tag != "cluster":
        raise ValueError("Expected an INET cluster template")
    nodes = {}
    for node in cluster.findall("node"):
        name = _attribute(node, "name")
        if name in nodes:
            raise ValueError(f"Duplicate template node {name}")
        nodes[name] = node
        for old in node.findall("transmit"):
            node.remove(old)
    # Defaults mirror FlexRayClusterConfiguration::readSchedule.
    static_slots = int(cluster.get("gNumberOfStaticSlots", "85"))
    last_slot = min(2047, static_slots + int(cluster.get("gNumberOfMinislots", "219")))
    static_words = int(cluster.get("gPayloadLengthStatic", "8"))
    last_cycle = int(cluster.get("gCycleCountMax", "63"))
    if not 7 <= last_cycle <= 63 or last_cycle % 2 == 0:
        raise ValueError("Invalid template gCycleCountMax")

    occupied = {}
    for node, channel, words, ref, timings in _transmissions(elements, nodes, channels, ecus):
        name = node.get("name")
        for timing in timings:
            slot = _number(timing, "SLOT-ID")
            offset = _number(timing, "BASE-CYCLE")
            repeat = _number(timing, "CYCLE-REPETITION")
            if not 1 <= slot <= last_slot or (slot <= static_slots and words != static_words):
                raise ValueError(f"Invalid slot or static payload length for {ref}")
            if repeat not in (1, 2, 4, 5, 8, 10, 16, 20, 32, 40, 50, 64) or offset >= repeat or offset > last_cycle:
                raise ValueError(f"Invalid cycle selection for {ref}")
            for cycle in range(offset, last_cycle + 1, repeat):
                key = (channel, slot, cycle)
                if key in occupied:
                    raise ValueError(f"Overlapping assignments at {key}")
                occupied[key] = name
            crc = _header_crc(slot, words, slot == int(node.get("pKeySlotID", "0")))
            ET.SubElement(node, "transmit", channel=channel, slotId=str(slot), mode="continuous",
                          payloadWords=str(words), cycleOffset=str(offset), cycleRepetition=str(repeat),
                          headerCrc=f"0x{crc:03X}")
    for name, node in nodes.items():
        key_slot = int(node.get("pKeySlotID", "0"))
        if key_slot:
            for channel in _attribute(node, "channels"):
                if any(occupied.get((channel, key_slot, cycle)) != name for cycle in range(last_cycle + 1)):
                    raise ValueError(f"Incomplete key slot {key_slot} for {name} on channel {channel}")
    ET.indent(cluster, space="    ")
    return ET.ElementTree(cluster)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("fibex", type=Path)
    parser.add_argument("template", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--channel", nargs=2, action="append", required=True, metavar=("ID", "LETTER"))
    parser.add_argument("--ecu", nargs=2, action="append", required=True, metavar=("ID", "NODE"))
    args = parser.parse_args()
    if len(dict(args.channel)) != len(args.channel) or len(dict(args.ecu)) != len(args.ecu):
        parser.error("Duplicate ID in channel or ECU mapping")
    if args.output.resolve() in (args.fibex.resolve(), args.template.resolve()):
        parser.error("Choose an output path distinct from both inputs")
    try:
        schedule = import_schedule(args.fibex, args.template, channels=dict(args.channel), ecus=dict(args.ecu))
        schedule.write(args.output, encoding="utf-8", xml_declaration=True)
    except (ValueError, ET.ParseError, OSError) as exc:
        parser.error(str(exc))


if __name__ == "__main__":
    main()
