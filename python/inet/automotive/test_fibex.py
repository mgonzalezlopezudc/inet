# SPDX-License-Identifier: LGPL-3.0-or-later

import unittest
from io import BytesIO
from pathlib import Path
import xml.etree.ElementTree as ET

from inet.automotive.fibex import import_schedule


EXAMPLES = Path(__file__).resolve().parents[3] / "examples"
TEMPLATE = EXAMPLES / "flexray/passive.xml"
FIBEX = EXAMPLES / "automotive/fibex/passive.fibex.xml"
ECUS = {"sender": "node[0]", "responder": "node[1]", "listener": "node[2]"}


class FibexTest(unittest.TestCase):
    def convert(self, source, channel="A"):
        return import_schedule(BytesIO(source.encode()), TEMPLATE, channels={"bus": channel}, ecus=ECUS)

    def test_assignment_and_crc(self):
        actual = self.convert(FIBEX.read_text())
        expected = ET.parse(TEMPLATE)
        self.assertEqual(len(actual.findall("node")), 3)
        for node, reference in zip(actual.findall("node"), expected.findall("node")):
            self.assertEqual(node.attrib, reference.attrib)
            self.assertEqual([frame.tag for frame in node], [frame.tag for frame in reference])
            self.assertEqual([frame.attrib for frame in node], [
                {"cycleRepetition": "1", "cycleOffset": "0", "payloadWords": "8", **frame.attrib}
                for frame in reference
            ])

    def test_scheduling_uses_fibex_and_replaces_the_template(self):
        source = ET.parse(FIBEX)
        trigger = source.find(".//{*}FRAME-TRIGGERING[@ID='dynamic']")
        trigger.find(".//{*}SLOT-ID").text = "86"
        trigger.find(".//{*}BASE-CYCLE").text = "3"
        schedule = self.convert(ET.tostring(source.getroot(), encoding="unicode"))
        self.assertIsNone(schedule.find(".//transmit[@slotId='87']"))
        dynamic = schedule.findall("node")[1].find("transmit[@slotId='86']")
        self.assertEqual(dynamic.get("cycleOffset"), "3")
        self.assertEqual(dynamic.get("headerCrc"), "0x7F7")  # examples/flexray/mixed.xml

    def test_reject_incomplete_or_conflicting_input(self):
        for old, new, error in [
                ('ID-REF="periodic"', 'ID-REF="startup1"', "multiply assigned"),
                ('ID-REF="sample"', 'ID-REF="absent"', "Unknown frame"),
                ('ID="sample"', 'ID="sync"', "Duplicate FIBEX ID"),
                ("<fx:BYTE-LENGTH>2", "<fx:BYTE-LENGTH>3", "byte length"),
                ("<fx:BYTE-LENGTH>16", "<fx:BYTE-LENGTH>2", "static payload"),
                ("<fx:CYCLE-REPETITION>8", "<fx:CYCLE-REPETITION>7", "cycle selection"),
                ("<fx:BASE-CYCLE>0", "<fx:BASE-CYCLE>1", "cycle selection"),
                ("<fx:SLOT-ID>3", "<fx:SLOT-ID>2", "Overlapping"),
                ("<fx:SLOT-ID>1", "<fx:SLOT-ID>6", "Incomplete key slot"),
                ("<fx:SLOT-ID>87", "<fx:SLOT-ID>305", "Invalid slot"),
                ("fx:COMPLETE-FRAME", "fx:PDU-REF", "Expected one COMPLETE-FRAME"),
                ("fx:OUTPUT-PORT", "fx:INPUT-PORT", "Missing output port")]:
            with self.subTest(old=old, new=new), self.assertRaisesRegex(ValueError, error):
                self.convert(FIBEX.read_text().replace(old, new))
        with self.assertRaisesRegex(ValueError, "disconnected"):
            self.convert(FIBEX.read_text(), channel="B")


if __name__ == "__main__":
    unittest.main()
