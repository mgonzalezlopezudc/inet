import sys
import tempfile
import unittest
from pathlib import Path

from execution import execute_isolated


class ExecutionTest(unittest.TestCase):
    def test_isolate_nested_inputs_and_outputs(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            scenario = root / "maritimegateway"
            scenario.mkdir()
            (scenario / "doc").mkdir()
            (scenario / "doc/media").symlink_to(root / "absent")
            sibling = root / "common"
            sibling.mkdir()
            (sibling / "base.ini").write_text("include nested.ini\n")
            (sibling / "nested.ini").write_text("")
            (sibling / "input.txt").write_text("input")
            ini = scenario / "omnetpp.ini"
            ini.write_text("include ../common/base.ini\n")
            capture = "RecordedObservatoryUdp-0-observations.csv"
            (scenario / capture).write_text("old")
            script = (
                "from pathlib import Path\n"
                "assert Path('../common/input.txt').read_text() == 'input'\n"
                "assert Path('../common/nested.ini').exists()\n"
                f"assert not Path({capture!r}).exists()\n"
                f"Path({capture!r}).write_text('fresh')\n"
                "Path('../common/output.txt').write_text('sibling')\n"
                "raise SystemExit(3)\n"
            )
            result = execute_isolated([sys.executable, "-c", script], ini, root, root / "run", 10)
            self.assertEqual(result["status"], 3)
            self.assertEqual((root / "run/exports" / capture).read_text(), "fresh")
            self.assertEqual((root / "run/sibling-exports/common/output.txt").read_text(), "sibling")
            self.assertEqual((scenario / capture).read_text(), "old")
            self.assertFalse((sibling / "output.txt").exists())

    def test_missing_include_and_timeout(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            scenario = root / "scenario"
            scenario.mkdir()
            ini = scenario / "omnetpp.ini"
            ini.write_text("include missing.ini\n")
            command = [sys.executable, "-c", "raise SystemExit(0)"]
            result = execute_isolated(command, ini, root, root / "missing", 10)
            self.assertEqual(result["status"], 1)
            self.assertIn("missing.ini", (root / "missing/simulation.log").read_text())
            ini.write_text("")
            script = "from pathlib import Path; import time; Path('partial').write_text('data'); time.sleep(10)"
            result = execute_isolated([sys.executable, "-c", script], ini, root, root / "timeout", 1)
            self.assertEqual(result["status"], "timeout")
            self.assertEqual((root / "timeout/exports/partial").read_text(), "data")
            self.assertFalse((scenario / "partial").exists())


if __name__ == "__main__":
    unittest.main()
