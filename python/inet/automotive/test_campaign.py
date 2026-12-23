# SPDX-License-Identifier: LGPL-3.0-or-later

from argparse import Namespace
import json
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest

from inet.automotive.campaign import campaign


class CampaignTest(unittest.TestCase):
    def setUp(self):
        temp = TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.folder = Path(temp.name)
        self.args = Namespace(results=self.folder, jobs=1, reuse=False, resume=False)
        self.trials = {"a": 1, "b": 2}
        self.inputs = {"config": 1}
        self.calls = []
        self.failure = None

    def simulate(self, name, value):
        self.calls.append(name)
        (self.folder / name).write_text(str(value))
        if self.failure == name:
            raise RuntimeError("interrupted")

    def execute(self, **options):
        return campaign(self.args, "example", self.trials, lambda name: [name],
                        self.simulate, lambda: (self.inputs, {}), **options)

    def manifest(self):
        return json.loads((self.folder / "manifest.json").read_text())

    def test_interrupted(self):
        self.failure = "b"
        with self.assertRaisesRegex(RuntimeError, "interrupted"), self.execute():
            self.fail()
        self.assertEqual(self.manifest()["state"], "failed")
        self.failure = None
        self.args.resume = True
        self.args.jobs = 2
        with self.execute() as outputs:
            (self.folder / "table").write_text("ok")
            outputs.append("table")
        self.assertEqual(self.calls, ["a", "b", "b"])
        self.assertEqual(self.manifest()["state"], "validated")
        self.assertEqual(self.manifest()["attempts"][-1]["reused"], 1)
        self.assertIn("table", self.manifest()["outputs"])
        self.assertEqual(len(list(self.folder.glob(".campaign/b-*/b"))), 1)

    def test_corruption(self):
        with self.execute():
            pass
        (self.folder / "b").write_text("damaged")
        self.args.reuse = True
        with self.assertRaisesRegex(ValueError, "Invalid evidence for b"), self.execute():
            self.fail()
        self.args.reuse = False
        self.args.resume = True
        with self.execute():
            pass
        self.assertEqual(self.calls, ["a", "b", "b"])
        self.assertEqual(next(self.folder.glob(".campaign/b-*/b")).read_text(), "damaged")

    def test_changed_plan(self):
        with self.execute():
            pass
        with self.assertRaises(FileExistsError), self.execute():
            self.fail()
        self.args.resume = True
        self.inputs["config"] = 2
        with self.assertRaisesRegex(ValueError, "inputs changed"), self.execute():
            self.fail()
        self.inputs["config"] = 1
        self.trials["a"] = 3
        with self.assertRaisesRegex(ValueError, "definitions changed"), self.execute():
            self.fail()
        self.assertEqual(self.calls, ["a", "b"])

    def test_analysis_failure(self):
        with self.assertRaisesRegex(ValueError, "measurement"), self.execute():
            raise ValueError("measurement")
        self.args.resume = True
        with self.execute():
            pass
        self.assertEqual(self.calls, ["a", "b"])
        self.assertEqual(self.manifest()["attempts"][-1]["scheduled"], 0)

    def test_analysis_only(self):
        with self.execute(calibration=[15, 30]):
            pass
        self.args.reuse = True
        with self.assertRaisesRegex(ValueError, "Calibration changed"), self.execute(calibration=[30, 30]):
            self.fail()
        with self.execute(calibration=[15, 30]):
            pass
        self.assertEqual(self.calls, ["a", "b"])
        self.assertEqual(self.manifest()["attempts"][-1]["reused"], 2)

    def test_exclusive_lock(self):
        with self.execute():
            self.args.resume = True
            with self.assertRaises(BlockingIOError), self.execute():
                self.fail()
        self.assertEqual(self.calls, ["a", "b"])

    def test_missing_receipt(self):
        with self.execute():
            pass
        (self.folder / ".campaign/a.json").rename(self.folder / "lost.json")
        self.args.resume = True
        with self.execute():
            pass
        self.assertEqual(self.calls, ["a", "b", "a"])
        self.assertEqual(next(self.folder.glob(".campaign/a-*/a")).read_text(), "1")

    def test_legacy(self):
        (self.folder / "a").write_text("original")
        with self.assertRaises(FileExistsError), self.execute():
            self.fail()
        self.args.resume = True
        with self.assertRaisesRegex(ValueError, "No campaign"), self.execute():
            self.fail()
        self.args.resume = False
        self.args.reuse = True
        with self.execute():
            pass
        self.assertEqual((self.folder / "a").read_text(), "original")
        self.assertFalse((self.folder / "manifest.json").exists())
        self.assertFalse(self.calls)

    def test_import_only_checked_batches(self):
        (self.folder / "a").write_text("1")
        (self.folder / "b").write_text("incomplete")
        self.args.resume = True
        with self.execute(legacy_complete=lambda name: name == "a"):
            pass
        self.assertEqual(self.calls, ["b"])
        self.assertEqual(self.manifest()["provenance"]["legacy_runs_unknown_build"], ["a"])
        self.assertEqual(next(self.folder.glob(".campaign/b-*/b")).read_text(), "incomplete")
        (self.folder / "a").write_text("changed")
        with self.execute(legacy_complete=lambda name: True):
            pass
        self.assertEqual(self.calls, ["b", "a"])

    def test_version_one_analysis(self):
        with self.execute():
            pass
        record = self.manifest()
        record["plan"]["version"] = 1
        (self.folder / "manifest.json").write_text(json.dumps(record))
        self.args.reuse = True

        def reanalyze():
            return campaign(self.args, "example", self.trials, lambda name: [name, name + ".vci"],
                            self.simulate, lambda: (self.inputs, {}), version_one_files=lambda name: [name])

        with reanalyze():
            pass
        (self.folder / "a").write_text("changed")
        with self.assertRaisesRegex(ValueError, "Invalid evidence for a"), reanalyze():
            self.fail()
        self.assertEqual(self.calls, ["a", "b"])

    def test_interrupted_import_rechecks_pending_batch(self):
        (self.folder / "a").write_text("1")
        (self.folder / "b").write_text("2")
        self.args.resume = True
        visits = []

        def verify(key):
            visits.append(key)
            if visits.count("b") == 2:
                raise InterruptedError()
            return True

        with self.assertRaises(InterruptedError), self.execute(legacy_complete=verify):
            self.fail()
        self.assertEqual(self.manifest()["state"], "importing")
        (self.folder / "b").write_text("damaged")
        with self.execute(legacy_complete=lambda key: key != "b"):
            pass
        self.assertEqual(self.calls, ["b"])
        self.assertEqual((self.folder / "b").read_text(), "2")
