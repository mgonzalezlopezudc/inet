import hashlib
import json
import shutil
import tempfile
import unittest
from decimal import Decimal
from pathlib import Path

from validate_channel_dataset import ChannelDataset, DatasetError, _read_json, normalize_times, reduce_taps


FIXTURE = Path(__file__).resolve().parents[1] / "data" / "synthetic-direct-path"


class ChannelDatasetTest(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.directory = Path(self.temporary.name)
        shutil.copytree(FIXTURE, self.directory, dirs_exist_ok=True)

    def tearDown(self):
        self.temporary.cleanup()

    def manifest(self):
        return json.loads((self.directory / "manifest.json").read_text())

    def write_manifest(self, manifest):
        (self.directory / "manifest.json").write_text(json.dumps(manifest), encoding="utf-8")

    def write_links(self, contents):
        data = contents.encode("utf-8")
        (self.directory / "links.csv").write_bytes(data)
        manifest = self.manifest()
        manifest["linksSha256"] = hashlib.sha256(data).hexdigest()
        self.write_manifest(manifest)

    def test_hashes_and_reference_lookups(self):
        dataset = ChannelDataset(self.directory)
        self.assertEqual(len(dataset.endpoints), 3)
        self.assertEqual(len(dataset.links), 6)
        self.assertEqual(dataset.lookup("sensor-a", "buoy-b", "0", 9440),
                         (Decimal("0.0001"), 100000000, 0))
        self.assertEqual(dataset.lookup("sensor-a", "buoy-b", "9.999999999", 11520)[0],
                         Decimal("0.00009"))
        self.assertEqual(dataset.lookup("sensor-a", "buoy-b", "10", 11520),
                         (Decimal("0.000045"), 120000000, 2000000))
        self.assertEqual(dataset.lookup("buoy-b", "sensor-a", "10", 11520)[0],
                         Decimal("0.00018"))
        self.assertEqual(dataset.lookup("listener-c", "sensor-a", "19.999999999", 11520),
                         (Decimal(0), 100000000, None))
        for args in [("sensor-a", "buoy-b", "20", 11520),
                     ("sensor-a", "buoy-b", "0", 9439),
                     ("unknown", "buoy-b", "0", 11520)]:
            with self.subTest(args=args), self.assertRaises(DatasetError):
                dataset.lookup(*args)

    def test_incoherent_taps(self):
        self.assertEqual(reduce_taps([("0.1", "0.0001"), ("0.12", "0.0001")]),
                         (Decimal("0.1"), Decimal("0.0002"), Decimal("0.01")))
        for taps in [[("0.1", "-0.1")], [("NaN", "0.1")], [("0.1", "0")],
                     [("-0.1", "0"), ("0.1", "0.1")], [("0.1", "0.6"), ("0.2", "0.6")]]:
            with self.subTest(taps=taps), self.assertRaises(DatasetError):
                reduce_taps(taps)

    def test_normalization_ties_and_collapsed_snapshots(self):
        self.assertEqual(normalize_times(["0.5", "1.5", "2.6"], 0),
                         [(0, Decimal("-0.5")), (2, Decimal("0.5")), (3, Decimal("0.4"))])
        self.assertEqual(normalize_times(["+.001", "0.002"], -3),
                         [(1, Decimal(0)), (2, Decimal(0))])
        for values in [["0.1", "0.2"], ["1", "1"], ["2", "1"], ["9223372036854775808"]]:
            with self.subTest(values=values), self.assertRaises(DatasetError):
                normalize_times(values, 0)

    def test_duplicate_and_invalid_json_grammar(self):
        path = self.directory / "manifest.json"
        original = path.read_text()
        variants = [
            original.replace('"schemaVersion": 1,', '"schemaVersion": 1, "\\u0073chemaVersion": 1,'),
            original.replace('"type": "scene-local-m",', '"type": "scene-local-m", "type": "scene-local-m",'),
            original.replace('"schemaVersion"', 'schemaVersion', 1),
            original.replace('"schemaVersion": 1,', '"schemaVersion": 1, // comment'),
            original.replace('"schemaVersion": 1,', '"schemaVersion": NaN,'),
            original.replace('"schemaVersion": 1,', '"schemaVersion": 1s,'),
            original.replace('"schemaVersion": 1,', '"schemaVersion": 1,,'),
            original.replace('"missingLinkPolicy": "error",', '"missingLinkPolicy": "error", "unknown": 1,'),
            original.replace('"frameId": "synthetic-v1",', '"frameId": "synthetic-v1", "extra": 1,'),
            original.replace('"maxDelayS": "0.4"', '"maxDelayS": "0.4",'),
        ]
        for variant in variants:
            with self.subTest(variant=variant[:100]), self.assertRaises(DatasetError):
                path.write_text(variant, encoding="utf-8")
                ChannelDataset(self.directory)
        path.write_bytes(b'{"datasetId":"\xff"}')
        with self.assertRaises(DatasetError):
            ChannelDataset(self.directory)

    def test_decoded_escaped_json_member(self):
        path = self.directory / "manifest.json"
        original = path.read_text()
        path.write_text(original.replace('"datasetId"', '"\\u0064atasetId"', 1), encoding="utf-8")
        self.assertEqual(ChannelDataset(self.directory).dataset_id, "synthetic-direct-path-v1")

    def test_same_json_inputs_as_cpp_qualification(self):
        repository = Path(__file__).resolve().parents[3]
        fixture = (repository / "tests/unit/AcousticChannelJsonQualification_1.test").read_text()
        sections = fixture.split("%file: ")[1:]
        expected = {
            "valid": True, "unquoted": False, "units": False, "nonfinite": False,
            "comment": False, "line-comment": False, "trailing": False,
            "duplicate": False, "escaped": False, "escaped-valid": True,
        }
        for section in sections:
            name, contents = section.split("\n", 1)
            name = name.removesuffix(".json")
            contents = contents.split("\n%", 1)[0].strip() + "\n"
            path = self.directory / f"{name}.json"
            path.write_text(contents, encoding="utf-8")
            with self.subTest(name=name):
                if expected[name]:
                    _read_json(path)
                else:
                    with self.assertRaises(DatasetError):
                        _read_json(path)

    def test_manifest_validation(self):
        mutations = [
            lambda m: m.pop("endpoints"),
            lambda m: m.update(schemaVersion=2),
            lambda m: m.update(sources=[]),
            lambda m: m["sources"][0].update(name=".."),
            lambda m: m["sources"][0].update(sha256="F" * 64),
            lambda m: m["coordinateFrame"].update(axes=["east", "north", "up"]),
            lambda m: m["endpoints"].append(m["endpoints"][0].copy()),
            lambda m: m["endpoints"][0].update(id="invalid space"),
            lambda m: m.update(validTimeS=["0", "0"]),
            lambda m: m.update(validTimeS=[0, "20"]),
            lambda m: m.update(validTimeS=["0", "0.0000000001"]),
            lambda m: m.update(maxDelayS="0.05"),
            lambda m: m.update(referenceFrequencyHz=14000),
            lambda m: m.update(simulationTimeScaleExponent=-19),
            lambda m: m.update(antennaGainConvention="includes-transducer-gain"),
        ]
        for mutate in mutations:
            with self.subTest(mutation=mutate):
                shutil.copyfile(FIXTURE / "manifest.json", self.directory / "manifest.json")
                manifest = self.manifest()
                mutate(manifest)
                self.write_manifest(manifest)
                with self.assertRaises(DatasetError):
                    ChannelDataset(self.directory)

    def test_runtime_resolution_and_time_overflow(self):
        ChannelDataset(self.directory, runtime_exponent=-6)
        with self.assertRaises(DatasetError):
            ChannelDataset(self.directory, runtime_exponent=0)
        manifest = self.manifest()
        manifest["validTimeS"][1] = "9223372037"
        self.write_manifest(manifest)
        with self.assertRaises(DatasetError):
            ChannelDataset(self.directory)

    def test_links_strictness_and_hashes(self):
        path = self.directory / "links.csv"
        original = path.read_text()
        rows = original.splitlines(keepends=True)
        variants = [
            rows[0] + rows[2] + rows[1] + "".join(rows[3:]),
            original + rows[-1],
            original.replace("0.0001,0.1,0", "1.1,0.1,0", 1),
            original.replace("0.0001,0.1,0", "NaN,0.1,0", 1),
            original.replace("0.0001,0.1,0", "1e-999,0.1,0", 1),
            original.replace("buoy-b,listener-c,0,9440", "buoy-b,listener-c,0,9441", 1),
            original.replace("listener-c,sensor-a,0,9440,0,0.1,", "listener-c,sensor-a,0,9440,0,0.1,0"),
            original.replace("buoy-b,sensor-a,0,13600,0.00016,0.1,0", "buoy-b,sensor-a,0,13600,0.00016,0.2,0"),
            original.replace("sensor-a,buoy-b,10,9440", "sensor-a,buoy-b,20,9440"),
            original.replace("sensor-a,listener-c", "sensor-a,unknown"),
            original.replace("listener-c,sensor-a,0,9440,0,0.1,\nlistener-c,sensor-a,0,13600,0,0.1,\n", ""),
            original.replace("buoy-b,listener-c,0,9440,0.0002,0.1,0", "buoy-b,listener-c,0,9440,0.0002,0.5,0"),
            original.replace("sensor-a,buoy-b,10,9440", "sensor-a,buoy-b,10.0000000001,9440"),
            original + "\n",
        ]
        for variant in variants:
            with self.subTest(variant=variant[-160:]):
                self.write_links(variant)
                with self.assertRaises(DatasetError):
                    ChannelDataset(self.directory)
        shutil.copyfile(FIXTURE / "manifest.json", self.directory / "manifest.json")
        path.write_text(original + "\n")
        with self.assertRaisesRegex(DatasetError, "hash mismatch"):
            ChannelDataset(self.directory)


if __name__ == "__main__":
    unittest.main()
