# SPDX-License-Identifier: LGPL-3.0-or-later

from pathlib import Path
import tempfile
import unittest
from xml.etree import ElementTree

from export_range_replay import export
from generate_range_fixture import generate
from lab_fixture import FIXTURE_FRAME, FIXTURE_GEOMETRY
from range_trace import load_trace


class ExportRangeReplayTest(unittest.TestCase):
    def test_exact_and_biased_traces_round_trip(self):
        with tempfile.TemporaryDirectory() as directory:
            for name, seed in (("exact", None), ("biased", 7)):
                source = Path(directory) / f"{name}.csv"
                output = Path(directory) / f"{name}.xml"
                generate(source, seed)
                export(source, output)
                root = ElementTree.parse(output).getroot()
                self.assertEqual(root.attrib, {"frameId": FIXTURE_FRAME})
                read_back = [(int(group.attrib["timeNs"]), row.attrib["referenceId"],
                              float(row.attrib["valueM"]), row.attrib["valid"] == "1")
                             for group in root for row in group]
                expected = load_trace(source, FIXTURE_FRAME, (key for key, _ in FIXTURE_GEOMETRY))
                self.assertEqual(read_back, [(r.time_ns, r.reference_id, r.value_m, r.valid) for r in expected])

    def test_unavailable_and_missing_are_distinct(self):
        with tempfile.TemporaryDirectory() as directory:
            source = Path(directory) / "trace.csv"
            source.write_text("frameId,referenceId,timeNs,valueM,valid\nstatic-lab,east,10,0,0\n")
            output = source.with_suffix(".xml")
            export(source, output)
            self.assertEqual(ElementTree.parse(output).findall("./group/observation")[0].attrib,
                             {"referenceId": "east", "valueM": "0.0", "valid": "0"})
            with self.assertRaises(FileExistsError):
                export(source, output)

    def test_invalid_trace_leaves_no_output(self):
        with tempfile.TemporaryDirectory() as directory:
            source = Path(directory) / "trace.csv"
            source.write_text("frameId,referenceId,timeNs,valueM,valid\nwrong-frame,east,10,0,0\n")
            output = source.with_suffix(".xml")
            with self.assertRaises(ValueError):
                export(source, output)
            self.assertFalse(output.exists())

    def test_delayed_native_observation_cannot_be_exported_as_immediate_replay(self):
        with tempfile.TemporaryDirectory() as directory:
            source = Path(directory) / "trace.csv"
            source.write_text("frameId,referenceId,timeNs,valueM,valid,availableNs\n"
                              "static-lab,east,10,3.3,1,11\n")
            output = source.with_suffix(".xml")
            with self.assertRaisesRegex(ValueError, "cannot represent"):
                export(source, output)
            self.assertFalse(output.exists())
