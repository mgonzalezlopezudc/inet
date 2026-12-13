# SPDX-License-Identifier: LGPL-3.0-or-later

"""Convert the validated static laboratory CSV to OMNeT++ replay input."""

import argparse
from pathlib import Path
from xml.etree import ElementTree

from lab_fixture import FIXTURE_FRAME, FIXTURE_GEOMETRY
from range_trace import load_trace, replay_ticks


def export(source: Path, destination: Path):
    observations = load_trace(source, FIXTURE_FRAME, (name for name, _ in FIXTURE_GEOMETRY))
    if any(row.available_ns is not None and row.available_ns != row.time_ns for row in observations):
        raise ValueError("range replay cannot represent a delay between observation and delivery")
    root = ElementTree.Element("rangeTrace", frameId=FIXTURE_FRAME)
    for time_ns, rows in replay_ticks(observations):
        group = ElementTree.SubElement(root, "group", timeNs=str(time_ns))
        for row in rows:
            ElementTree.SubElement(group, "observation", referenceId=row.reference_id,
                                   valueM=repr(row.value_m), valid="1" if row.valid else "0")
    ElementTree.indent(root)
    content = ElementTree.tostring(root, encoding="utf-8", xml_declaration=True) + b"\n"
    with destination.open("xb") as stream:
        stream.write(content)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("destination", type=Path, help="path for the new XML")
    args = parser.parse_args()
    try:
        export(args.source, args.destination)
    except (OSError, ValueError) as error:
        parser.error(str(error))


if __name__ == "__main__":
    main()
