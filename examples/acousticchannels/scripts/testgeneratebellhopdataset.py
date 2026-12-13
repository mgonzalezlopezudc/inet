# SPDX-License-Identifier: LGPL-3.0-or-later

import importlib.util
import json
import os
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

import testgeneratebellhopinputs
from validate_channel_dataset import ChannelDataset, DatasetError
from validate_mobile_channel_dataset import MobileChannelDataset


SCRIPT = Path(__file__).with_name("generate-bellhop-dataset.py")
SPEC = importlib.util.spec_from_file_location("generate_bellhop_dataset", SCRIPT)
generator = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(generator)


class BellhopProcessTest(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.addCleanup(self.temporary.cleanup)
        self.root = Path(self.temporary.name)
        self.solver = self.root / "solver"

    def write_solver(self, script):
        self.solver.write_text("#!/usr/bin/python3\n" + script, encoding="ascii")
        self.solver.chmod(0o755)
        (self.root / "link.env").write_text("input", encoding="ascii")

    def test_timeout_and_process_cleanup(self):
        self.write_solver("import time\ntime.sleep(10)\n")
        with self.assertRaisesRegex(DatasetError, "timed out"):
            generator.run_solver(self.solver, self.root, "link", 1024, 0.1)

    def test_output_file_limit(self):
        self.write_solver("open('link.arr','wb').write(b'x'*100000)\n")
        with self.assertRaises(DatasetError):
            generator.run_solver(self.solver, self.root, "link", 1024, 5)
        self.assertLessEqual((self.root / "link.arr").stat().st_size, 256)

    def test_arrival_oracles_reject_mutations(self):
        source = SCRIPT.parents[1] / "data/bellhop/surface.arr"
        raw = source.read_bytes()
        generator.check_arrival(raw, 11520, 10, 10, 150)
        with self.assertRaisesRegex(DatasetError, "grid"):
            generator.check_arrival(raw, 11520, 10, 11, 150)
        lines = raw.decode("ascii").splitlines()
        fields = lines[-1].split()
        fields[-1] = "1"
        lines[-1] = " ".join(fields)
        with self.assertRaisesRegex(DatasetError, "arrival paths"):
            generator.check_arrival(("\n".join(lines) + "\n").encode("ascii"), 11520, 10, 10, 150)

    def test_third_copy_budget_is_reserved_before_writing(self):
        # Current size includes the raw and staging copies. One byte less than
        # the conservative playback reservation must stop before conversion.
        current, arrival_bytes, rows = 100000, 1000, 6
        needed = arrival_bytes + rows * 2048 + 1048576
        with self.assertRaisesRegex(DatasetError, "budget"):
            generator.reserve_playback(current, current + needed - 1, arrival_bytes, 0, rows)
        generator.reserve_playback(current, current + needed, arrival_bytes, 0, rows)


class BellhopGenerationIntegration(testgeneratebellhopinputs.BellhopInputTest):
    test_order_and_environment = None
    test_validation = None
    test_geometry_and_duplicate = None
    test_duplicate_members_and_excess_bytes = None

    def test_refuses_unqualified_executable_and_cleans_output(self):
        self.prepare()
        destination = self.root / "output"
        with self.assertRaisesRegex(DatasetError, "qualified build"):
            generator.generate(self.request, destination, "/bin/true")
        self.assertFalse(destination.exists())

    @unittest.skipUnless(os.environ.get("INET_BELLHOP_EXECUTABLE"), "requires the qualified BELLHOP build")
    def test_real_fixed_and_moving(self):
        self.prepare()
        solver = os.environ["INET_BELLHOP_EXECUTABLE"]
        fixed = self.root / "fixed"
        generator.generate(self.request, fixed, solver)
        result = ChannelDataset(fixed / "playback")
        self.assertEqual(len(result.links), 2)
        self.assertEqual(len(list((fixed / "jobs").glob("*/link.arr"))), 6)
        for path in (fixed / "staging").glob("*.arr"):
            self.assertEqual(path.read_bytes(), (fixed / "playback" / path.name).read_bytes())
        generator.verify_bundle(fixed)
        provenance_path = fixed / "playback/bellhop-provenance.json"
        original = provenance_path.read_bytes()
        provenance = json.loads(original)
        provenance["requestSha256"] = "0" * 64
        provenance_path.write_text(json.dumps(provenance), encoding="utf-8")
        with self.assertRaisesRegex(DatasetError, "hash mismatch"):
            generator.verify_bundle(fixed)
        provenance_path.write_bytes(original)
        staged = next((fixed / "staging").glob("*.arr"))
        original_arrival = staged.read_bytes()
        staged.write_bytes(original_arrival + b"corrupt")
        with self.assertRaisesRegex(DatasetError, "hash mismatch"):
            generator.verify_bundle(fixed)
        staged.write_bytes(original_arrival)
        self.data["maxPacketDurationSeconds"] = "1"
        self.data["maxSnapshotAgeSeconds"] = "5"
        self.data["snapshotTimes_s"] = ["0", "1", "5", "6", "11"]
        track = b"0 150 0 -5 5 155 0 -5 12 160 0 -5\n"
        (self.root / "b.trace").write_bytes(track)
        self.data["endpoints"][0] = dict(id="b", trackFile="b.trace", sha256=generator.hashlib.sha256(track).hexdigest())
        self.prepare()
        moving = self.root / "moving"
        generator.generate(self.request, moving, solver)
        result = MobileChannelDataset(moving / "playback")
        self.assertEqual(len(result.links), 2)
        self.assertEqual(len(result.links["a", "b"]), 5)
        before = result.lookup("a", "b", "4.999999999", 11520)
        at_knot = result.lookup("a", "b", "5", 11520)
        self.assertGreater(before[0], at_knot[0])
        self.assertLess(before[1], at_knot[1])
        generator.verify_bundle(moving)
        provenance_path = moving / "playback/bellhop-provenance.json"
        provenance = json.loads(provenance_path.read_bytes())
        provenance["files"].reverse()
        provenance_path.write_text(json.dumps(provenance), encoding="utf-8")
        with self.assertRaisesRegex(DatasetError, "ordered job grid"):
            generator.verify_bundle(moving)
        provenance["files"].reverse()
        del provenance["tracks"]
        provenance_path.write_text(json.dumps(provenance), encoding="utf-8")
        with self.assertRaisesRegex(DatasetError, "input tracks disagree"):
            generator.verify_bundle(moving)

    @unittest.skipUnless(os.environ.get("INET_BELLHOP_EXECUTABLE"), "requires the qualified BELLHOP build")
    def test_staged_collision_does_not_publish(self):
        self.prepare()
        output = self.root / "collision"
        runner = generator.run_solver
        def inject_collision(solver, directory, basename, remaining, timeout):
            result = runner(solver, directory, basename, remaining, timeout)
            if directory.parent.name == "jobs" and directory.name == "000000":
                (directory.parent.parent / "staging/arrival-000000.arr").write_bytes(b"collision")
            return result
        with patch.object(generator, "run_solver", side_effect=inject_collision):
            with self.assertRaisesRegex(DatasetError, "already exists"):
                generator.generate(self.request, output, os.environ["INET_BELLHOP_EXECUTABLE"])
        self.assertFalse(output.exists())

    def test_total_deadline_prevents_publication(self):
        self.prepare()
        destination = self.root / "output"
        with patch.object(generator, "SOLVER_SHA256", generator.hashlib.sha256(Path("/bin/true").read_bytes()).hexdigest()), \
             patch.object(generator.time, "monotonic", side_effect=[0, 3601]):
            with self.assertRaisesRegex(DatasetError, "deadline"):
                generator.generate(self.request, destination, "/bin/true")
        self.assertFalse(destination.exists())

    def test_output_budget_prevents_publication(self):
        self.data["limits"] = {"maxOutputBytes": 1}
        self.prepare()
        destination = self.root / "output"
        with patch.object(generator, "SOLVER_SHA256", generator.hashlib.sha256(Path("/bin/true").read_bytes()).hexdigest()):
            with self.assertRaisesRegex(DatasetError, "budget"):
                generator.generate(self.request, destination, "/bin/true")
        self.assertFalse(destination.exists())
