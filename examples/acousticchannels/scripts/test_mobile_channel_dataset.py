# SPDX-License-Identifier: LGPL-3.0-or-later

import hashlib
import json
from decimal import Decimal
from pathlib import Path
import tempfile
import unittest

from generate_mobile_channel_fixture import generate
from validate_channel_dataset import ChannelDataset, DatasetError
from validate_mobile_channel_dataset import MobileChannelDataset


FIXTURE = Path(__file__).resolve().parents[1] / "data/synthetic-direct-path"
HEADER = "tx_id,rx_id,time_s,frequency_hz,power_gain,delay_s,delay_spread_s\n"


class MobileChannelDatasetTest(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.directory = Path(temporary.name)
        (self.directory / "source.txt").write_bytes((FIXTURE / "source.txt").read_bytes())
        self.manifest = json.loads((FIXTURE / "manifest.json").read_text())
        self.manifest.update(schemaVersion=2, validTimeS=["0", "12"], maxDelayS="0.12",
                             maxPacketDurationSeconds="0.02", maxSnapshotAgeSeconds="5", endpoints=[])
        for endpoint, x in [("a", 0), ("b", 100)]:
            path = self.directory / f"{endpoint}.trace"
            path.write_text(f"0 {x} 0 -10 16 {x + 16} 0 -10\n")
            self.manifest["endpoints"].append(
                dict(id=endpoint, relativeTrackPath=path.name, sha256=self.digest(path)))

    @staticmethod
    def digest(path):
        return hashlib.sha256(path.read_bytes()).hexdigest()

    def publish(self, middle="5", include_reverse=True):
        links = self.directory / "links.csv"
        pairs = [("a", "b"), ("b", "a")] if include_reverse else [("a", "b")]
        links.write_text(HEADER + "".join(
            f"{tx},{rx},{time},{frequency},0.0001,{delay},0\n"
            for tx, rx in pairs
            for time, delay in [("0", "0.10"), (middle, "0.12"), ("10", "0.08")]
            for frequency in [9440, 13600]))
        self.manifest["linksSha256"] = self.digest(links)
        (self.directory / "manifest.json").write_text(json.dumps(self.manifest))

    def test_hold_last(self):
        self.publish()
        dataset = MobileChannelDataset(self.directory)
        self.assertEqual(dataset.lookup("a", "b", "4.999999999", 11520)[1], 100_000_000)
        self.assertEqual(dataset.lookup("a", "b", "5", 11520)[1], 120_000_000)
        with self.assertRaises(DatasetError):
            dataset.lookup("a", "b", "12", 11520)
        with self.assertRaises(DatasetError):
            ChannelDataset(self.directory)

    def test_interpolation_is_opt_in_and_limited_to_qualified_intervals(self):
        self.manifest["interpolationIntervals"] = [
            dict(txId="a", rxId="b", leftTimeSeconds="5", rightTimeSeconds="10")]
        self.publish()
        dataset = MobileChannelDataset(self.directory)
        self.assertEqual(dataset.lookup("a", "b", "7.5", 11520), (Decimal(".0001"), 120_000_000, 0))
        self.assertEqual(dataset.lookup("a", "b", "7.5", 11520, interpolate=True),
                         (Decimal(".0001"), 100_000_000, None))
        for tx, rx, when, delay in [("a", "b", "5", 120_000_000), ("a", "b", "10", 80_000_000),
                                    ("a", "b", "4", 100_000_000), ("b", "a", "7.5", 120_000_000)]:
            self.assertEqual(dataset.lookup(tx, rx, when, 11520, interpolate=True),
                             (Decimal(".0001"), delay, 0))

    def test_invalid_intervals(self):
        interval = dict(txId="a", rxId="b", leftTimeSeconds="5", rightTimeSeconds="10")
        for declared in ([interval, interval], [dict(interval, leftTimeSeconds="0")],
                         [dict(interval, txId="c")], [dict(interval, rightTimeSeconds="11")]):
            self.manifest["interpolationIntervals"] = declared
            self.publish()
            with self.subTest(declared=declared), self.assertRaises(DatasetError):
                MobileChannelDataset(self.directory)

        self.manifest["interpolationIntervals"] = [interval]
        self.publish()
        links = self.directory / "links.csv"
        data = links.read_text()
        for frequency in (9440, 13600):
            data = data.replace(f"a,b,5,{frequency},0.0001,0.12,0", f"a,b,5,{frequency},0,0.12,")
        links.write_text(data)
        self.manifest["linksSha256"] = self.digest(links)
        (self.directory / "manifest.json").write_text(json.dumps(self.manifest))
        with self.assertRaisesRegex(DatasetError, "positive reference gain"):
            MobileChannelDataset(self.directory)

    def test_snapshot_age_boundaries(self):
        self.publish("5.000000001")
        dataset = MobileChannelDataset(self.directory)
        self.assertEqual(dataset.lookup("a", "b", "5", 11520)[1], 100_000_000)
        self.publish("5.000000002")
        with self.assertRaisesRegex(DatasetError, "uncovered"):
            MobileChannelDataset(self.directory)
        self.manifest["validTimeS"][1] = "15.000000001"
        self.publish()
        MobileChannelDataset(self.directory)
        self.manifest["validTimeS"][1] = "15.000000002"
        self.publish()
        with self.assertRaisesRegex(DatasetError, "uncovered"):
            MobileChannelDataset(self.directory)

    def test_missing_direction_and_limits(self):
        self.publish(include_reverse=False)
        with self.assertRaisesRegex(DatasetError, "missing initial directed"):
            MobileChannelDataset(self.directory)
        self.publish()
        for limits in [dict(row_limit=11), dict(link_limit=1), dict(byte_limit=10)]:
            with self.subTest(limits=limits), self.assertRaisesRegex(DatasetError, "limit"):
                MobileChannelDataset(self.directory, **limits)

    def test_track_digest_and_structure(self):
        track = self.directory / "a.trace"
        track.write_text("0 0 0 -10 16 16 0 -10 junk\n")
        self.publish()
        with self.assertRaisesRegex(DatasetError, "track hash mismatch"):
            MobileChannelDataset(self.directory)
        self.manifest["endpoints"][0]["sha256"] = self.digest(track)
        self.publish()
        with self.assertRaisesRegex(DatasetError, "quadruples"):
            MobileChannelDataset(self.directory)

    def test_collapsed_track(self):
        track = self.directory / "a.trace"
        track.write_text("0 0 0 -10 16777216.000000000 1 0 -10 16777216.000000001 2 0 -10\n")
        self.manifest["endpoints"][0]["sha256"] = self.digest(track)
        self.publish()
        with self.assertRaisesRegex(DatasetError, "changes or collapses"):
            MobileChannelDataset(self.directory)

    def test_control_separator_does_not_match_bonnmotion(self):
        track = self.directory / "a.trace"
        track.write_bytes(b"0 0 0 -10\x1f16 16 0 -10\n")
        self.manifest["endpoints"][0]["sha256"] = self.digest(track)
        self.publish()
        with self.assertRaisesRegex(DatasetError, "ASCII separators"):
            MobileChannelDataset(self.directory)

    def test_generator_is_repeatable_and_preserves_existing_output(self):
        first = self.directory / "first"
        second = self.directory / "second"
        generate(first)
        generate(second)
        files = {path.name: path.read_bytes() for path in first.iterdir()}
        self.assertEqual(files, {path.name: path.read_bytes() for path in second.iterdir()})
        with self.assertRaisesRegex(ValueError, "already exists"):
            generate(first)
        self.assertEqual(files, {path.name: path.read_bytes() for path in first.iterdir()})
        dataset = MobileChannelDataset(first)
        self.assertEqual(dataset.lookup("a", "b", "7", 11520)[1], 100_000_000)
