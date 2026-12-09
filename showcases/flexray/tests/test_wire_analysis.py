from decimal import Decimal
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from wire_analysis import analyze_wire_run


def _write_wire_fixture(root: Path, manifest_overrides=None, rows=None):
    manifest = {
        "schemaVersion": 1,
        "completed": True,
        "runId": "WireTest-0",
        "configName": "WireTest",
        "runNumber": 0,
        "seedSet": 0,
        "traceStart": "0",
        "finishTime": "0.02",
        "sources": {
            "application": [],
            "buffer": [],
            "wire": ["Net.node[2].flexray.phyA", "Net.node[2].flexray.phyB"],
            "rejection": [],
        },
        "signals": {
            "application": [],
            "buffer": [],
            "wire": ["wireReceptionStarted", "wireReceptionUpdated"],
            "rejection": [],
        },
        "wireOperationalInterruptions": {},
        "frameRejections": {},
    }
    if manifest_overrides:
        manifest.update(manifest_overrides)
    manifest_path = root / "run-manifest.json"
    manifest_path.write_text(json.dumps(manifest), encoding="utf-8")

    events_path = root / "run-wire-events.tsv"
    lines = ["time\tsource\tevent\ttransmissionId\tduration\tisFrame"]
    for row in (rows or []):
        lines.append("\t".join(str(c) for c in row))
    events_path.write_text("\n".join(lines) + "\n", encoding="utf-8")
    return manifest_path, events_path


class WireAnalysisTests(unittest.TestCase):
    def test_reference_union_and_shortening_and_frames_vs_symbols(self):
        phy_a = "Net.node[2].flexray.phyA"
        phy_b = "Net.node[2].flexray.phyB"
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            # Reference: [1, 4), [3, 5), [8, 12) on [0, 10) ms -> [1, 5) U [8, 10) = 60%
            # Plus shortening on phyB: start [0.002, 0.007), shortened at 0.003 with remaining 0.001 -> [0.002, 0.004) (20%), plus 0.005..0.006 symbol (10%) -> 30%
            rows = [
                ("0.001", phy_a, "receptionStarted", 1, "0.003", 1),
                ("0.002", phy_b, "receptionStarted", 10, "0.005", 1),
                ("0.003", phy_a, "receptionStarted", 2, "0.002", 1),
                ("0.003", phy_b, "receptionUpdated", 10, "0.001", 1),
                ("0.005", phy_b, "receptionStarted", 11, "0.001", 0),
                ("0.008", phy_a, "receptionStarted", 3, "0.004", 0),
            ]
            m, e = _write_wire_fixture(root, rows=rows)
            res = analyze_wire_run(m, e, "0", "0.010")
            a = res["phys"][phy_a]
            self.assertEqual(Decimal(a["utilization"]), Decimal("0.6"))
            self.assertEqual(Decimal(a["utilizationPercent"]), Decimal("60"))
            self.assertEqual(a["intervalCount"], 2)
            self.assertEqual(a["frameCount"], 2)
            self.assertEqual(a["symbolCount"], 1)

            b = res["phys"][phy_b]
            self.assertEqual(Decimal(b["utilization"]), Decimal("0.3"))
            self.assertEqual(Decimal(b["utilizationPercent"]), Decimal("30"))
            self.assertEqual(b["intervalCount"], 2)

    def test_validation_rejections_and_interruption_gating(self):
        phy_a = "Net.node[2].flexray.phyA"
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            # Extension attempt (start 1ms dur 2ms -> end 3ms; update at 2ms rem 2ms -> 4ms > 3ms)
            rows_ext = [
                ("0.001", phy_a, "receptionStarted", 1, "0.002", 1),
                ("0.002", phy_a, "receptionUpdated", 1, "0.002", 1),
            ]
            m, e = _write_wire_fixture(root, rows=rows_ext)
            with self.assertRaises(ValueError):
                analyze_wire_run(m, e, "0", "0.01")

            # Unknown transmissionId update
            rows_unk = [("0.002", phy_a, "receptionUpdated", 99, "0.001", 1)]
            m, e = _write_wire_fixture(root, rows=rows_unk)
            with self.assertRaises(ValueError):
                analyze_wire_run(m, e, "0", "0.01")

            # Missing PHY from manifest
            rows_missing = [("0.001", "Net.node[9].flexray.phyA", "receptionStarted", 1, "0.001", 1)]
            m, e = _write_wire_fixture(root, rows=rows_missing)
            with self.assertRaises(ValueError):
                analyze_wire_run(m, e, "0", "0.01")

            # Interruption inside [0, T1] rejected, outside [0, T1] allowed
            m_int, e_int = _write_wire_fixture(
                root,
                manifest_overrides={"wireOperationalInterruptions": {phy_a: [{"time": "0.008", "state": "down"}]}},
                rows=[],
            )
            with self.assertRaises(ValueError):
                analyze_wire_run(m_int, e_int, "0", "0.010")
            ok_before = analyze_wire_run(m_int, e_int, "0", "0.005")
            self.assertEqual(Decimal(ok_before["phys"][phy_a]["utilization"]), Decimal("0"))

            # T0 == T1 rejected
            m_ok, e_ok = _write_wire_fixture(root, rows=[])
            with self.assertRaises(ValueError):
                analyze_wire_run(m_ok, e_ok, "0.005", "0.005")

    def test_cli_invocation(self):
        phy_a = "Net.node[2].flexray.phyA"
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            rows = [("0.000049125", phy_a, "receptionStarted", 1, "0.0000254", 1)]
            _write_wire_fixture(root, rows=rows)
            out_json = root / "wire.json"
            script = Path(__file__).resolve().parents[1] / "wire_analysis.py"
            subprocess.run(
                [
                    sys.executable,
                    str(script),
                    "--prefix",
                    str(root / "run"),
                    "--t0",
                    "0",
                    "--t1",
                    "0.0002",
                    "--json-out",
                    str(out_json),
                ],
                check=True,
            )
            data = json.loads(out_json.read_text(encoding="utf-8"))
            self.assertEqual(Decimal(data["phys"][phy_a]["utilizationPercent"]), Decimal("12.7"))


if __name__ == "__main__":
    unittest.main()
