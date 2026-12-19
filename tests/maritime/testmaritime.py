import csv
from pathlib import Path
import tempfile
import unittest

from maritime import Results, interval


class AnalysisTest(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.path = Path(folder.name) / "export.csv"

    def fixture(self, values="7 2", times="0 1", duplicate=False, run="run"):
        with self.path.open("w", newline="") as stream:
            writer = csv.writer(stream)
            writer.writerow("run type module name attrname attrvalue value vectime vecvalue".split())
            for name, value in [("configname", "Case"), ("runnumber", "0"), ("seedset", "7")]:
                writer.writerow(["run", "runattr", "", "", name, value])
            writer.writerow(["run", "scalar", "network.sink", "unique", "", "", "2"])
            for _ in range(2 if duplicate else 1):
                writer.writerow([run, "vector", "network.sink", "delay", "", "", "", times, values])
        return Results(self.path, "Case", 7)

    def test_comparison_checks_time_even_with_equal_totals(self):
        baseline = self.fixture()
        baseline.compare(self.fixture())
        with self.assertRaises(ValueError):
            baseline.compare(self.fixture(times="0 1.01"))

    def test_bad_metadata_or_ambiguous_values(self):
        with self.assertRaises(ValueError):
            self.fixture(duplicate=True)
        with self.assertRaises(ValueError):
            self.fixture(run="second")
        self.fixture()
        with self.assertRaises(ValueError):
            Results(self.path, "Case", 8)

    def test_invalid_vectors(self):
        for times in ("1 0", "nan 2", "0", ""):
            with self.subTest(times=times), self.assertRaises(ValueError):
                self.fixture(times=times).vector("sink", "delay")

    def test_paired_interval(self):
        self.assertRaises(ValueError, interval, [0.1])
        report = interval([-0.25, 0, 0.25])
        self.assertEqual(report["pairs"], 3)
        self.assertEqual(report["mean"], 0)
        self.assertAlmostEqual(report["upper_95"], 0.6210344279)
        self.assertAlmostEqual(report["lower_95"], -report["upper_95"])
