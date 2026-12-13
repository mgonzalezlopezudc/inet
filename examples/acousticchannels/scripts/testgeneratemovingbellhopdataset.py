# SPDX-License-Identifier: LGPL-3.0-or-later

import copy
import hashlib
import testgeneratebellhopinputs
from validate_channel_dataset import DatasetError


class MovingBellhopInputTest(testgeneratebellhopinputs.BellhopInputTest):
    def setUp(self):
        super().setUp()
        raw = b"0 150 0 -5 5 155 0 -5 12 160 0 -5\n"
        (self.root / "b.trace").write_bytes(raw)
        self.data["endpoints"][0] = {"id": "b", "trackFile": "b.trace", "sha256": hashlib.sha256(raw).hexdigest()}
        self.data["maxPacketDurationSeconds"] = "1"
        self.data["maxSnapshotAgeSeconds"] = "5"
        self.data["snapshotTimes_s"] = ["0", "1", "5", "6", "11"]

    # These inherited checks cover the fixed request and are run in its class.
    test_order_and_environment = None
    test_validation = None
    test_geometry_and_duplicate = None

    def test_positions_and_hash(self):
        _, _, _, jobs = self.prepare()
        self.assertEqual(len(jobs), 30)
        forward = [j for j in jobs if j["txId"] == "a" and j["frequency_Hz"] == 11520]
        self.assertEqual([j["time_s"] for j in forward], ["0", "1", "5", "6", "11"])
        self.assertEqual([j["range_m"] for j in forward], ["150", "151", "155", "155.71428571428572", "159.28571428571428"])
        self.data["endpoints"][0]["sha256"] = "0" * 64
        with self.assertRaises(DatasetError):
            self.prepare()

    def test_expansion_and_bounds(self):
        self.data["snapshotTimes_s"] = ["0"]
        _, _, _, jobs = self.prepare()
        self.assertEqual(sorted({j["time_s"] for j in jobs}, key=float), ["0", "5", "10.000000001"])
        self.data["maxSnapshotAgeSeconds"] = "0.000000001"
        with self.assertRaises(DatasetError):
            self.prepare()

    def test_missing_timing_and_path_escape(self):
        original = copy.deepcopy(self.data)
        del self.data["maxPacketDurationSeconds"]
        with self.assertRaises(DatasetError):
            self.prepare()
        self.data = original
        self.data["endpoints"][0]["trackFile"] = "../b.trace"
        with self.assertRaises(DatasetError):
            self.prepare()

    def test_too_many_mandatory_track_knots(self):
        points = [f"0.{i:09d} 150 0 -5" for i in range(1025)]
        points.append("12 150 0 -5")
        raw = (" ".join(points) + "\n").encode("ascii")
        (self.root / "b.trace").write_bytes(raw)
        self.data["endpoints"][0]["sha256"] = hashlib.sha256(raw).hexdigest()
        with self.assertRaisesRegex(DatasetError, "1024"):
            self.prepare()
