"""Verify exact network and run identity for generated dashboard scenarios."""
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
from observatory import read_results
import test_observatory
from analyze_design import NETWORK


class GeneratedNetworkTest(unittest.TestCase):
    def setUp(self):
        fixture = test_observatory.ObservatoryTest("test_result_join_and_independent_counters")
        fixture.setUp()
        self.addCleanup(fixture.doCleanups)
        fixture.write_results()
        self.path = fixture.directory
        for suffix in ("-#0.sca", "-#0.vec", "-0.csv"):
            source = self.path / ("Demo" + suffix)
            target = self.path / ("CustomOcean" + suffix)
            text = source.read_text().replace("Demo", "CustomOcean")
            text = text.replace("attr network SmartOceanObservatory", "attr network " + NETWORK)
            text = text.replace("SmartOceanObservatory.", "DashboardOceanNetwork.")
            target.write_text(text)

    def test_explicit_generated_network_and_default_isolation(self):
        result = read_results(self.path, "CustomOcean", network=NETWORK)
        self.assertEqual(result["counts"], (1, 1, 1, 0))
        with self.assertRaisesRegex(ValueError, "Unexpected run"):
            read_results(self.path, "CustomOcean")
        with self.assertRaisesRegex(ValueError, "Unexpected run"):
            read_results(self.path, "CustomOcean", network="wrong.DashboardOceanNetwork")

    def test_matching_run_ids_are_required(self):
        vec = self.path / "CustomOcean-#0.vec"
        vec.write_text(vec.read_text().replace("run CustomOcean-0", "run CustomOcean-other"))
        with self.assertRaisesRegex(ValueError, "identifiers differ"):
            read_results(self.path, "CustomOcean", network=NETWORK)


if __name__ == "__main__":
    unittest.main()
