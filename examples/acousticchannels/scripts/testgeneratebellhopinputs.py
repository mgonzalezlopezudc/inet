# SPDX-License-Identifier: LGPL-3.0-or-later

import copy
import json
import tempfile
import unittest
from pathlib import Path

from bellhopgeneration import prepare, write_inputs
from validate_channel_dataset import DatasetError


class BellhopInputTest(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.addCleanup(self.temporary.cleanup)
        self.root = Path(self.temporary.name)
        self.request = self.root / "request.json"
        self.data = {
            "schemaVersion": 1, "simulationTimeScaleExponent": -9,
            "datasetId": "tank", "frameId": "tank", "axes": ["east", "south", "up"],
            "surfaceZ_m": 5, "verticalDatum": "synthetic-local",
            "endpoints": [{"id": "b", "position_m": [150, 0, -5]},
                          {"id": "a", "position_m": [0, 0, -6]}],
            "validTime_s": ["0", "12"], "snapshotTimes_s": ["0"],
            "frequencies_Hz": [9440, 11520, 13600], "referenceFrequency_Hz": 11520,
            "soundSpeed_mps": 1500, "bottomDepth_m": 1000, "maxDelay_s": "0.15",
            "producerRevision": "8b4682bd719d5d17f5a1c798039d6be8235e3859",
            "profile": "2d-ascii-lossless-point-source-geometric-hat",
        }

    def prepare(self):
        self.request.write_text(json.dumps(self.data), encoding="utf-8")
        return prepare(self.request)

    def test_order_and_environment(self):
        _, _, _, jobs = self.prepare()
        self.assertEqual(len(jobs), 6)
        self.assertEqual([(j["txId"], j["rxId"], j["frequency_Hz"]) for j in jobs],
                         [(a, b, f) for a, b in (("a", "b"), ("b", "a")) for f in (9440, 11520, 13600)])
        expected = (Path(__file__).resolve().parents[1] / "data/bellhop/surface.env").read_text().splitlines()
        expected[1], expected[10], expected[12] = "9440", "11 /", "10 /"
        self.assertEqual(jobs[0]["env"], ("\n".join(expected) + "\n").encode("ascii"))
        write_inputs(self.request, self.root / "one")
        write_inputs(self.request, self.root / "two")
        self.assertEqual((self.root / "one/direct.env").read_bytes(),
                         (Path(__file__).resolve().parents[1] / "data/bellhop/direct.env").read_bytes())
        for path in (self.root / "one").rglob("*"):
            if path.is_file():
                self.assertEqual(path.read_bytes(), (self.root / "two" / path.relative_to(self.root / "one")).read_bytes())
        with self.assertRaises(DatasetError):
            write_inputs(self.request, self.root / "one")

    def test_validation(self):
        cases = [
            ("axes", ["east", "north", "up"]), ("verticalDatum", "geographic"),
            ("snapshotTimes_s", ["0", "0.0000000001"]),
            ("frequencies_Hz", [9440, 11520, 13601]), ("limits", {"timeout_s": 0}),
            ("limits", {"maxJobs": 5}), ("maxDelay_s", "0.09"),
            ("validTime_s", ["0", "86400.000000001"]),
        ]
        original = copy.deepcopy(self.data)
        for key, value in cases:
            with self.subTest(key=key, value=value):
                self.data = copy.deepcopy(original)
                self.data[key] = value
                with self.assertRaises(DatasetError):
                    self.prepare()

    def test_geometry_and_duplicate(self):
        original = copy.deepcopy(self.data)
        for position in ([180, 0, -5], [100, 0, -7]):
            self.data = copy.deepcopy(original)
            self.data["endpoints"][0]["position_m"] = position
            self.prepare()
        for position in ([180.001, 0, -5], [99.999, 0, -5], [150, 0, -7.001], [150, 0, 6]):
            self.data = copy.deepcopy(original)
            self.data["endpoints"][0]["position_m"] = position
            with self.assertRaises(DatasetError):
                self.prepare()
        self.data = copy.deepcopy(original)
        self.data["endpoints"][0]["id"] = "a"
        with self.assertRaises(DatasetError):
            self.prepare()
        self.data = copy.deepcopy(original)
        self.data["endpoints"][0] = {"id": "b", "trackFile": "b.trace", "sha256": "0" * 64}
        with self.assertRaises(DatasetError):
            self.prepare()

    def test_duplicate_members_and_excess_bytes(self):
        self.request.write_text('{"schemaVersion": 1, "schemaVersion": 1}', encoding="utf-8")
        with self.assertRaises(DatasetError):
            prepare(self.request)
        self.request.write_bytes(b" " * (1024 * 1024 + 1))
        with self.assertRaises(DatasetError):
            prepare(self.request)


if __name__ == "__main__":
    unittest.main()
