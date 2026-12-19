# SPDX-License-Identifier: LGPL-3.0-or-later
import hashlib
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

import bellhop_cache


class BellhopCacheTest(unittest.TestCase):
    def test_build_reuse_and_tamper(self):
        with tempfile.TemporaryDirectory() as root:
            base = Path(root)
            solver = base / "solver"
            solver.write_bytes(b"synthetic executable")
            qualified = hashlib.sha256(solver.read_bytes()).hexdigest()
            request = base / "request.json"
            request.write_text("{}")
            digest = hashlib.sha256(request.read_bytes()).hexdigest()
            def generate(request, output, solver):
                (output / "playback").mkdir(parents=True)
                (output / "playback/bellhop-provenance.json").write_text(
                    bellhop_cache.generator.json.dumps({"requestSha256": digest, "solverSha256": qualified}))
            def verify(output):
                if (output / "bad").exists():
                    raise ValueError("tampered")
            with patch.object(bellhop_cache.generator, "SOLVER_SHA256", qualified), \
                    patch.object(bellhop_cache.generator, "prepare", return_value=({}, digest, {}, [])), \
                    patch.object(bellhop_cache.generator, "generate", side_effect=generate) as build, \
                    patch.object(bellhop_cache.generator, "verify_bundle", side_effect=verify):
                first = bellhop_cache.cached(request, solver, base / "cache")
                self.assertEqual(first, bellhop_cache.cached(request, solver, base / "cache"))
                self.assertEqual(build.call_count, 1)
                (first.parent / "bad").touch()
                with self.assertRaisesRegex(ValueError, "tampered"):
                    bellhop_cache.cached(request, solver, base / "cache")

    def test_unqualified_solver_rejected(self):
        with tempfile.TemporaryDirectory() as root:
            path = Path(root) / "solver"
            path.write_bytes(b"unqualified")
            with patch.object(bellhop_cache.generator, "prepare", return_value=({}, "id", {}, [])):
                with self.assertRaisesRegex(ValueError, "qualified"):
                    bellhop_cache.cached(Path(root) / "input", path, Path(root) / "cache")


if __name__ == "__main__":
    unittest.main()
