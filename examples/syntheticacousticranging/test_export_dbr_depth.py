# SPDX-License-Identifier: LGPL-3.0-or-later

import math
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch
from xml.etree import ElementTree

from estimate_static_position import Estimate, Status
from export_dbr_depth import MAX_DEPTH_MM, export
from range_trace import MAX_TIME_NS


class ExportDbrDepthTest(unittest.TestCase):
    def setUp(self):
        self.directory = tempfile.TemporaryDirectory()
        self.addCleanup(self.directory.cleanup)
        self.source = Path(self.directory.name) / "range.csv"
        self.output = Path(self.directory.name) / "depth.xml"
        self.source.write_text(
            "frameId,referenceId,timeNs,valueM,valid\n"
            f"static-lab,origin,0,{math.sqrt(3)},1\n"
            f"static-lab,east,5,{math.sqrt(11)},1\n"
            f"static-lab,south,5,{math.sqrt(11)},1\n"
            f"static-lab,up,5,{math.sqrt(11)},1\n"
        )

    def test_exact_depth_uses_oldest_contributor_and_expires(self):
        export(self.source, self.output, "static-lab", "5", 10, 16)
        root = ElementTree.parse(self.output).getroot()
        self.assertEqual(root.attrib, {"frameId": "static-lab"})
        self.assertEqual([(row.tag, row.attrib) for row in root], [
            ("withdraw", {"timeNs": "0"}),
            ("estimate", {"timeNs": "5", "depthMm": "4000", "validUntilNs": "11"}),
            ("withdraw", {"timeNs": "11"}),
            ("withdraw", {"timeNs": "16"}),
        ])

    def test_native_availability_and_observation_age(self):
        self.source.write_text(
            "frameId,referenceId,timeNs,valueM,valid,availableNs\n"
            f"static-lab,origin,0,{math.sqrt(3)},1,6\n"
            f"static-lab,east,0,{math.sqrt(11)},1,6\n"
            f"static-lab,south,0,{math.sqrt(11)},1,6\n"
            f"static-lab,up,0,{math.sqrt(11)},1,6\n"
            "static-lab,origin,7,0,0,9\n"
        )
        export(self.source, self.output, "static-lab", "5", 10, 10)
        root = ElementTree.parse(self.output).getroot()
        self.assertEqual([(row.tag, row.attrib["timeNs"]) for row in root],
                         [("withdraw", "0"), ("estimate", "6"), ("withdraw", "9")])
        self.assertEqual(root[1].attrib["validUntilNs"], "11")

    def test_late_delivery_does_not_revive_stale_observation(self):
        self.source.write_text(
            "frameId,referenceId,timeNs,valueM,valid,availableNs\n"
            f"static-lab,origin,0,{math.sqrt(3)},1,11\n"
            f"static-lab,east,0,{math.sqrt(11)},1,11\n"
            f"static-lab,south,0,{math.sqrt(11)},1,11\n"
            f"static-lab,up,0,{math.sqrt(11)},1,11\n"
        )
        export(self.source, self.output, "static-lab", "5", 10, 12)
        root = ElementTree.parse(self.output).getroot()
        self.assertTrue(all(row.tag == "withdraw" for row in root))

    def test_out_of_order_delivery_does_not_replace_newer_sample(self):
        self.source.write_text(
            "frameId,referenceId,timeNs,valueM,valid,availableNs\n"
            f"static-lab,origin,0,{math.sqrt(3)},1,8\n"
            f"static-lab,origin,5,{math.sqrt(3)},1,6\n"
            f"static-lab,east,5,{math.sqrt(11)},1,6\n"
            f"static-lab,south,5,{math.sqrt(11)},1,6\n"
            f"static-lab,up,5,{math.sqrt(11)},1,6\n"
        )
        export(self.source, self.output, "static-lab", "5", 10, 10)
        root = ElementTree.parse(self.output).getroot()
        self.assertEqual(root[-1].tag, "estimate")
        self.assertEqual(root[-1].attrib["validUntilNs"], "16")

    def test_simultaneous_replacement_precedes_expiry(self):
        with self.source.open("a") as source:
            source.write(f"static-lab,origin,11,{math.sqrt(3)},1\n")
        export(self.source, self.output, "static-lab", "5", 10, 16)
        root = ElementTree.parse(self.output).getroot()
        self.assertEqual([(row.tag, row.attrib["timeNs"]) for row in root],
                         [("withdraw", "0"), ("estimate", "5"), ("estimate", "11"),
                          ("withdraw", "16")])
        self.assertEqual(root[2].attrib["validUntilNs"], "16")

    def test_unavailable_sample_withdraws_and_later_recovers(self):
        with self.source.open("a") as source:
            source.write(f"static-lab,origin,6,0,0\nstatic-lab,origin,8,{math.sqrt(3)},1\n")
        export(self.source, self.output, "static-lab", "5", 10, 10)
        root = ElementTree.parse(self.output).getroot()
        self.assertEqual([(row.tag, row.attrib["timeNs"]) for row in root],
                         [("withdraw", "0"), ("estimate", "5"), ("withdraw", "6"), ("estimate", "8")])
        self.assertEqual(root[3].attrib["validUntilNs"], "16")

    def test_boundaries_rounding_and_invalid_depth(self):
        estimate = Estimate("static-lab", 0, Status.VALID, (1, 1, 1), 0, 0)
        with patch("export_dbr_depth.replay_estimates", return_value=[(0, estimate)]):
            export(self.source, self.output, "static-lab", "1.0005", 10, 0)
        self.assertEqual(ElementTree.parse(self.output).getroot()[0].attrib["depthMm"], "1")
        self.output.unlink()
        with patch("export_dbr_depth.replay_estimates", return_value=[(0, estimate)]):
            export(self.source, self.output, "static-lab", str(1 + MAX_DEPTH_MM / 1000), 10, 0)
        self.assertEqual(ElementTree.parse(self.output).getroot()[0].attrib["depthMm"], str(MAX_DEPTH_MM))
        tiny = Estimate("static-lab", 0, Status.VALID, (1, 1, -0.0005), 0, 0)
        for surface, expected in (("-1e-10000", "0"), ("0", "1"), ("1e-10000", "1")):
            self.output.unlink()
            with self.subTest(surface=surface):
                with patch("export_dbr_depth.replay_estimates", return_value=[(0, tiny)]):
                    export(self.source, self.output, "static-lab", surface, 10, 0)
                self.assertEqual(ElementTree.parse(self.output).getroot()[0].attrib["depthMm"], expected)
        for surface in ("0.9999999", "0.99999999999999999999999999999",
                        "4294968.295001", "4294968.29500000000000000000000000001"):
            self.output.unlink()
            with self.subTest(surface=surface):
                with patch("export_dbr_depth.replay_estimates", return_value=[(0, estimate)]):
                    with self.assertRaises(ValueError):
                        export(self.source, self.output, "static-lab", surface, 10, 0)
                self.assertFalse(self.output.exists())
            self.output.touch()

    def test_invalid_inputs_and_unrepresentable_expiry_leave_no_output(self):
        for frame, surface, age, end in (
            ("wrong", "5", 10, 16), ("static-lab", "nan", 10, 16),
            ("static-lab", "5", 0, 16), ("static-lab", "5", 10, -1),
            ("static-lab", "5", MAX_TIME_NS, 16),
        ):
            with self.subTest(frame=frame, surface=surface, age=age, end=end):
                with self.assertRaises(ValueError):
                    export(self.source, self.output, frame, surface, age, end)
                self.assertFalse(self.output.exists())

    def test_row_limit_and_existing_output(self):
        estimate = Estimate("static-lab", 0, Status.INSUFFICIENT)
        with patch("export_dbr_depth.replay_estimates",
                   return_value=((tick, estimate) for tick in range(10001))):
            with self.assertRaisesRegex(ValueError, "row limit"):
                export(self.source, self.output, "static-lab", "5", 10, 10000)
        self.assertFalse(self.output.exists())
        self.output.write_text("preserved")
        with self.assertRaises(FileExistsError):
            export(self.source, self.output, "static-lab", "5", 10, 16)
        self.assertEqual(self.output.read_text(), "preserved")

    def test_cli_writes_readable_depth_trace(self):
        script = Path(__file__).with_name("export_dbr_depth.py")
        subprocess.run(
            [sys.executable, "-B", str(script), str(self.source), str(self.output),
             "--frame", "static-lab", "--surface-z-m", "5",
             "--max-age-ns", "10", "--end-ns", "16"],
            check=True, capture_output=True, text=True,
        )
        self.assertEqual(ElementTree.parse(self.output).getroot()[1].attrib["depthMm"], "4000")


if __name__ == "__main__":
    unittest.main()
