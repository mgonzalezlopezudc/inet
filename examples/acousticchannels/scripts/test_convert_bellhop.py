# SPDX-License-Identifier: LGPL-3.0-or-later

import copy
import csv
import hashlib
import json
import math
import shutil
import tempfile
import unittest
from decimal import Decimal
from pathlib import Path

from convert_bellhop import convert, parse_arrivals
from validate_channel_dataset import ChannelDataset, DatasetError, reduce_taps


FIXTURES = Path(__file__).resolve().parents[1] / "data" / "bellhop"


class BellhopConverterTest(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.work = Path(directory.name)
        self.inputs = self.work / "source"
        shutil.copytree(FIXTURES, self.inputs)
        self.mapping = self.inputs / "mapping.json"
        self.config = json.loads(self.mapping.read_text(encoding="utf-8"))
        self.output = self.work / "dataset"

    def run_converter(self):
        self.mapping.write_text(json.dumps(self.config), encoding="utf-8")
        return convert(self.mapping, self.output)

    def test_raw_arrival_metadata(self):
        raw = (FIXTURES / "surface.arr").read_text(encoding="ascii")
        original = parse_arrivals(raw.encode("ascii"))
        direct = original.arrivals[0, 0, 0][1]
        self.assertEqual((direct.surface_bounces, direct.bottom_bounces), (0, 0))
        lines = raw.splitlines()
        fields = lines[-1].split()
        fields[-1] = "1"
        lines[-1] = " ".join(fields)
        changed = parse_arrivals(("\n".join(lines) + "\n").encode("ascii"))
        self.assertEqual(changed.arrivals[0, 0, 0][1].bottom_bounces, 1)
        self.assertEqual(changed.taps, original.taps)

        lines = raw.splitlines()
        lines[5], lines[6] = "3", "3"
        lines.append("0 0 0.1 0 0 0 0 0")
        changed = parse_arrivals(("\n".join(lines) + "\n").encode("ascii"))
        self.assertEqual(changed.maximum_arrivals, (3,))
        self.assertEqual(len(changed.arrivals[0, 0, 0]), 3)
        self.assertEqual(changed.taps, original.taps)
        lines[-1] = "0.01 0 0.11 0 0 0 1 1"
        self.assertEqual(len(parse_arrivals(("\n".join(lines) + "\n").encode("ascii")).taps[0, 0, 0]), 3)
        lines[5] = "2"
        with self.assertRaises(DatasetError):
            parse_arrivals(("\n".join(lines) + "\n").encode("ascii"))

    def test_external_single_and_two_ray_oracles(self):
        for name, distances in [
            ("direct.arr", [150]),
            ("surface.arr", [150, math.hypot(150, 20)]),
        ]:
            with self.subTest(name=name):
                arrivals = parse_arrivals((FIXTURES / name).read_bytes())
                self.assertEqual(arrivals.frequency_hz, 11520)
                taps = arrivals.taps[0, 0, 0]
                self.assertEqual(len(taps), len(distances))
                delay, gain, spread = reduce_taps(taps)
                weights = [1 / distance ** 2 for distance in distances]
                times = [distance / 1500 for distance in distances]
                expected_gain = sum(weights)
                center = sum(time * power for time, power in zip(times, weights)) / expected_gain
                expected_spread = math.sqrt(sum(power * (time - center) ** 2 for time, power in zip(times, weights)) / expected_gain)
                self.assertAlmostEqual(float(delay), min(times), delta=2e-9)
                self.assertAlmostEqual(float(gain), expected_gain, delta=1e-10)
                self.assertAlmostEqual(float(spread), expected_spread, delta=5e-9)

    def test_complete_replay_and_hashes(self):
        self.run_converter()
        dataset = ChannelDataset(self.output)
        forward = dataset.lookup("sensor-a", "sensor-b", "0", 11520)
        reverse = dataset.lookup("sensor-b", "sensor-a", "0", 11520)
        self.assertEqual(len(dataset.links), 2)
        self.assertEqual(forward, reverse)
        self.assertEqual(forward[1], 100008860)
        self.assertEqual(forward[2], 530441)
        direct, reflected = math.hypot(150, 2), math.hypot(150, 22)
        expected_gain = direct ** -2 + reflected ** -2
        self.assertAlmostEqual(float(forward[0]), expected_gain, delta=1e-10)
        self.assertAlmostEqual(forward[1] * 1e-9, direct / 1500, delta=3e-8)
        manifest = json.loads((self.output / "manifest.json").read_text(encoding="utf-8"))
        self.assertEqual(len(manifest["sources"]), 6)
        for source in manifest["sources"]:
            raw = (self.inputs / source["name"]).read_bytes()
            self.assertEqual((self.output / source["name"]).read_bytes(), raw)
            self.assertEqual(hashlib.sha256(raw).hexdigest(), source["sha256"])
        baseline = {path.name: path.read_bytes() for path in self.output.iterdir()}
        self.output = self.work / "reordered"
        self.config["inputs"].reverse()
        self.run_converter()
        self.assertEqual(baseline, {path.name: path.read_bytes() for path in self.output.iterdir()})

    def test_reference_frequency_owns_delay_and_zero_gain_control(self):
        for entry in self.config["inputs"][:3]:
            path = self.inputs / entry["file"]
            lines = path.read_text(encoding="ascii").splitlines()
            path.write_text("\n".join([*lines[:5], "0", "0"]) + "\n", encoding="ascii")
            if entry["frequencyHz"] == 11520:
                entry["zeroDelayS"] = "0.1234567885"
        self.run_converter()
        dataset = ChannelDataset(self.output)
        self.assertEqual(dataset.lookup("sensor-a", "sensor-b", "0", 11520), (Decimal(0), 123456788, None))
        with (self.output / "links.csv").open(newline="", encoding="ascii") as stream:
            forward = [row for row in csv.DictReader(stream) if row["tx_id"] == "sensor-a"]
        self.assertTrue(all(row["delay_s"] == "0.123456788" and not row["delay_spread_s"] for row in forward))

    def test_reference_delay_reused_for_other_frequencies(self):
        path = self.inputs / "forward-9440.arr"
        path.write_text(path.read_text(encoding="ascii").replace("0.100008860", "0.050008860"), encoding="ascii")
        self.run_converter()
        dataset = ChannelDataset(self.output)
        self.assertEqual(dataset.lookup("sensor-a", "sensor-b", "0", 9440)[1], 100008860)

    def test_invalid_export_fields(self):
        direct = (FIXTURES / "direct.arr").read_bytes()
        for invalid in [
            direct.replace(b"'2D'", b"'3D'"),
            direct.replace(b"  6.66666729E-03", b"  -6.66666729E-03"),
            direct.replace(b"0.100000001       0.00000000", b"0.100000001       0.00010000"),
            direct.replace(b"  0.100000001", b"  -0.100000001"),
            direct.replace(b"150.00000000000000", b"0.00000000000000"),
            direct[:-6],
            direct + b" unexpected ",
            direct.replace(b"11520.000000000000", b"NaN"),
        ]:
            with self.subTest(invalid=invalid):
                with self.assertRaises(DatasetError):
                    parse_arrivals(invalid)

    def test_directed_geometry_and_coverage_rejections(self):
        original = self.config

        def mutate_entry(**changes):
            return lambda config: config["inputs"][0].update(changes)

        for pattern, mutate in [
            ("producer revision", lambda config: config.update(producerRevision="unknown")),
            ("selected grid indices", mutate_entry(receiverDepthIndex=1)),
            ("selected grid depths or range", mutate_entry(txId="sensor-b", rxId="sensor-a")),
            ("export frequency does not match", mutate_entry(frequencyHz=9500)),
            ("duplicate mapping", lambda config: config["inputs"].append(config["inputs"][0].copy())),
            ("incomplete frequency range", lambda config: config["inputs"].pop(0)),
            ("explicit reference-frequency", lambda config: config["inputs"].pop(1)),
            ("missing initial directed link", lambda config: config["inputs"].__delitem__(slice(3, None))),
            ("snapshot time", mutate_entry(timeS="-1")),
            ("collapsed snapshots", mutate_entry(timeS="0.0000000005")),
        ]:
            with self.subTest(pattern=pattern):
                self.config = copy.deepcopy(original)
                mutate(self.config)
                with self.assertRaisesRegex(DatasetError, pattern):
                    self.run_converter()
                self.assertFalse(self.output.exists())

    def test_aggregate_gain_above_unity_rejected(self):
        path = self.inputs / "forward-9440.arr"
        lines = path.read_text(encoding="ascii").splitlines()
        lines[7] = " ".join(["2", *lines[7].split()[1:]])
        path.write_text("\n".join(lines) + "\n", encoding="ascii")
        with self.assertRaisesRegex(DatasetError, "gain exceeds one"):
            self.run_converter()
        self.assertFalse(self.output.exists())

    def test_does_not_replace_existing_output(self):
        self.output.mkdir()
        marker = self.output / "anything"
        marker.write_text("keep", encoding="utf-8")
        with self.assertRaisesRegex(DatasetError, "already exists"):
            self.run_converter()
        self.assertEqual(marker.read_text(encoding="utf-8"), "keep")


if __name__ == "__main__":
    unittest.main()
