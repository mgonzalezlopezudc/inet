import csv
import json
from pathlib import Path
import tempfile
import unittest
import sys

from maritime import Results, interval
from evidence import validate_campaign, validate_context, validate_workload, validate_inputs, compare_observations
from maritime import ROOT, SUITES, STUDIES, validate_study_groups


class CampaignEvidenceTest(unittest.TestCase):
    def test_navigation_timing_and_membership(self):
        sys.path.insert(0, str(ROOT / "showcases/underwaterranging"))
        try:
            from check_fusion import compare_recorded_vectors, evaluate, CONFIGURATIONS
            with tempfile.TemporaryDirectory() as work:
                root = Path(work)
                a, b = root / "a.vec", root / "b.vec"
                trace = ("vector 0 model.vehicle.endpoint requestAnchor:vector ETV\n"
                         "vector 1 model.vehicle.radio transmissionState:vector ETV\n"
                         "0 3 0.1 2\n1 4 0.1 2\n")
                a.write_text(trace)
                b.write_text(trace.replace("0 3", "0 13").replace("1 4", "1 14"))
                compare_recorded_vectors(a, b)
                for changed in (trace.replace("0 3", "0 5"), trace.replace("0.1", "0.100000001", 1)):
                    b.write_text(changed)
                    with self.assertRaises(AssertionError):
                        compare_recorded_vectors(a, b)
                rows = [dict(config=c, run=s, status=0) for c in CONFIGURATIONS if c != "RangeDepth" for s in range(3)]
                (root / "results.json").write_text(json.dumps(rows))
                with self.assertRaises(AssertionError):
                    evaluate(root)
        finally:
            sys.path.pop(0)
        self.assertIn("navigation", STUDIES)
        self.assertNotIn("navigation", SUITES)

    def test_cooperation_groups(self):
        groups = ("fleet-tasks.ini", "fleet-formation.ini")
        campaigns = [[{"ini": "fleet-tasks.ini"}], [{"ini": "fleet-formation.ini"}]]
        validate_study_groups(groups, campaigns)
        with self.assertRaises(ValueError):
            validate_study_groups(groups, campaigns[:1])
        with self.assertRaises(ValueError):
            validate_study_groups((("adaptive-reliable-dock.ini", "adaptive-rounding.ini"),),
                                  [[{"ini": "adaptive-reliable-dock.ini"}]])
        self.assertNotIn("cooperation", SUITES)

    def test_recorded_observations(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            a, b = root / "a", root / "b"
            for directory in (a, b):
                directory.mkdir()
                (directory / "sample.sca").write_text("scalar model measure 1\n")
                (directory / "sample.vec").write_text("vector 0 model position ETV\n0 4 1.0 0.1\n")
            self.assertEqual(compare_observations(a, b), 1)
            (b / "sample.vec").write_text("vector 0 model position ETV\n0 8 1.0 0.100001\n")
            with self.assertRaises(ValueError):
                compare_observations(a, b)
    def test_membership_and_metadata(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            plan = [dict(ini="study.ini", config="Case", run=i) for i in range(2)]
            rows = []
            for entry in plan:
                directory = root / str(entry["run"])
                directory.mkdir()
                (directory / "sample.vec").write_text(
                    f"attr configname Case\nattr runnumber {entry['run']}\nattr seedset {entry['run']}\n"
                    'attr iterationvars ""\nconfig sim-time-limit 40s\nvector 0 model sample ETV\n')
                (directory / "simulation.log").write_text("Simulation time limit reached -- at t=40s, event #1\n")
                rows.append(dict(entry, directory=directory.name, status=0, command=["inet", "--release"]))
            (root / "plan.json").write_text(json.dumps(plan))
            (root / "environment.json").write_text(json.dumps(dict(mode="release", binary_sha256="hash")))
            for candidate in (rows, rows[:1], [rows[0], rows[0]], [rows[0], dict(rows[1], status=1)],
                              [rows[0], dict(rows[1], directory="0")]):
                (root / "results.json").write_text(json.dumps(candidate))
                if candidate is rows:
                    self.assertEqual(validate_campaign(root, "release"), rows)
                else:
                    with self.assertRaises(ValueError):
                        validate_campaign(root, "release")
            (root / "results.json").write_text(json.dumps(rows))
            with self.assertRaises(ValueError):
                validate_campaign(root, "debug")
            (root / "1/extra.vec").touch()
            with self.assertRaises(ValueError):
                validate_campaign(root, "release")

    def test_comparison_context_and_workload(self):
        release = dict(mode="release", revision="rev", binary_sha256="r", feature_state_sha256="f")
        debug = dict(release, mode="debug", binary_sha256="d")
        validate_context(release, debug, "modes")
        validate_context(release, release, "standalone")
        for invalid in (release, dict(debug, binary_sha256="r"), dict(debug, revision="other"),
                        dict(debug, feature_state_sha256="other"), dict(debug, binary_sha256=None)):
            with self.assertRaises(ValueError):
                validate_context(release, invalid, "modes")
        workload = dict(config="Case", run=0, seed=0, iterationvars='""', horizon_s="40",
                        effective_config={"sim-time-limit": "40s", "network": "Study"})
        validate_workload(workload, dict(workload, horizon_s="40.0"))
        with self.assertRaises(ValueError):
            validate_workload(workload, dict(workload, seed=1))
        with self.assertRaises(ValueError):
            validate_workload(workload, dict(workload, effective_config={"network": "Other"}))
        validate_inputs({"route.txt": "a"}, {"route.txt": "a"}, ["route.txt"])
        with self.assertRaises(ValueError):
            validate_inputs({"route.txt": "a"}, {"route.txt": "b"}, ["route.txt"])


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
