import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from buffer_analysis import analyze_buffer_run


def _write_buffer_fixture(root: Path, manifest_overrides=None, rows=None):
    manifest = {
        "schemaVersion": 1,
        "completed": True,
        "runId": "BufTest-0",
        "configName": "BufTest",
        "runNumber": 0,
        "seedSet": 0,
        "traceStart": "0",
        "finishTime": "0.01",
        "sources": {
            "application": [],
            "buffer": ["Net.node[0].flexray.controller"],
            "wire": [],
            "rejection": [],
        },
        "signals": {"application": [], "buffer": ["bufferEvent"], "wire": [], "rejection": []},
        "wireOperationalInterruptions": {},
        "frameRejections": {},
    }
    if manifest_overrides:
        manifest.update(manifest_overrides)
    manifest_path = root / "run-manifest.json"
    manifest_path.write_text(json.dumps(manifest), encoding="utf-8")

    events_path = root / "run-buffer-events.tsv"
    lines = [
        "time\tsource\tevent\tslotId\tchannel\tcycleRepetition\tcycleOffset\tversion\tpreviousValidVersion\tframeSent\treason"
    ]
    for row in (rows or []):
        lines.append("\t".join(str(c) for c in row))
    events_path.write_text("\n".join(lines) + "\n", encoding="utf-8")
    return manifest_path, events_path


class BufferAnalysisTests(unittest.TestCase):
    def test_single_shot_window_never_peeks_past_t1(self):
        ctrl = "Net.node[0].flexray.controller"
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            rows = [
                ("0.000010", ctrl, "bufferUpdated", 2, "A", 1, 0, 1, "", "", ""),
                ("0.000049", ctrl, "snapshotSelected", 2, "A", 1, 0, 1, "", "", ""),
                ("0.000075", ctrl, "snapshotResolved", 2, "A", 1, 0, 1, "", 1, ""),
                ("0.000075", ctrl, "bufferCleared", 2, "A", 1, 0, "", 1, "", "singleShotConsumed"),
                # Bogus future event after 0.000080 to confirm T1 replay never peeks past T1
                ("0.000200", ctrl, "bufferCleared", 2, "A", 1, 0, "", 999, "", "singleShotConsumed"),
            ]
            m, e = _write_buffer_fixture(root, rows=rows)

            res_60 = analyze_buffer_run(m, e, "0", "0.000060")
            self.assertEqual(res_60["counts"]["sent"], 0)
            self.assertEqual(res_60["counts"]["pending"], 1)
            self.assertEqual(res_60["pending"][0]["version"], 1)
            self.assertEqual(res_60["pending"][0]["openSnapshots"], 1)

            res_80 = analyze_buffer_run(m, e, "0", "0.000080")
            self.assertEqual(res_80["counts"]["sent"], 1)
            self.assertEqual(res_80["counts"]["pending"], 0)
            self.assertEqual(res_80["terminal"][0]["outcome"], "sent")
            self.assertEqual(res_80["terminal"][0]["terminalTime"], "0.000075")

    def test_terminal_outcomes_window_and_write_rejections(self):
        ctrl = "Net.node[0].flexray.controller"
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            rows = [
                # Slot 3: v1 created at 0.000004, superseded at 0.000008 (BEFORE T0=0.000010 -> excluded from [T0, T1] counts)
                ("0.000004", ctrl, "bufferUpdated", 3, "A", 1, 0, 1, "", "", ""),
                ("0.000005", ctrl, "writeRejected", "", "", "", "", "", "", "", "missing or invalid FlexRayReq"),
                ("0.000008", ctrl, "bufferUpdated", 3, "A", 1, 0, 2, 1, "", ""),
                # Rejections + v2 superseded at exact T0=0.000010 (included)
                ("0.000010", ctrl, "writeRejected", 9, "A", 1, 0, "", "", "", "unconfigured transmit buffer"),
                ("0.000010", ctrl, "bufferUpdated", 3, "A", 1, 0, 3, 2, "", ""),
                # Continuous slot 4: v1 sent at 0.000015 then superseded by v2 at 0.000040 -> v1 is "sent"!
                ("0.000012", ctrl, "bufferUpdated", 4, "A", 1, 0, 1, "", "", ""),
                ("0.000014", ctrl, "snapshotSelected", 4, "A", 1, 0, 1, "", "", ""),
                ("0.000015", ctrl, "snapshotResolved", 4, "A", 1, 0, 1, "", 1, ""),
                ("0.000020", ctrl, "writeRejected", 268, "A", 1, 0, "", "", "", "wrong transmit payload length"),
                # v3 invalidated at 0.000025 -> invalidatedWithoutSent; second invalidation has no prior valid
                ("0.000025", ctrl, "bufferInvalidated", 3, "A", 1, 0, 4, 3, "", ""),
                ("0.000026", ctrl, "bufferInvalidated", 3, "A", 1, 0, 5, "", "", ""),
                # Dynamic slot 269: v1 selected, superseded by v2 at 0.000030 while snapshot open,
                # snapshot resolved frameSent=0 at 0.000035 -> v1 terminates supersededWithoutSent at 0.000035;
                # v2 cleared by lifecycle at exact T1=0.000050 -> clearedByLifecycleWithoutSent.
                ("0.000028", ctrl, "bufferUpdated", 269, "A", 1, 0, 1, "", "", ""),
                ("0.000029", ctrl, "snapshotSelected", 269, "A", 1, 0, 1, "", "", ""),
                ("0.000030", ctrl, "writeRejected", 268, "A", 1, 0, "", "", "", "wrong transmit payload length"),
                ("0.000030", ctrl, "bufferUpdated", 269, "A", 1, 0, 2, 1, "", ""),
                ("0.000035", ctrl, "snapshotResolved", 269, "A", 1, 0, 1, "", 0, ""),
                ("0.000040", ctrl, "bufferUpdated", 4, "A", 1, 0, 2, 1, "", ""),
                ("0.000050", ctrl, "bufferCleared", 269, "A", 1, 0, "", 2, "", "lifecycle"),
                # Post-T1 rejection excluded
                ("0.000060", ctrl, "writeRejected", 9, "A", 1, 0, "", "", "", "unconfigured transmit buffer"),
            ]
            m, e = _write_buffer_fixture(root, rows=rows)
            res = analyze_buffer_run(m, e, "0.000010", "0.000050")
            self.assertEqual(res["counts"], {
                "sent": 1,
                "supersededWithoutSent": 2,
                "invalidatedWithoutSent": 1,
                "clearedByLifecycleWithoutSent": 1,
                "pending": 1,  # slot 4 v2 still current at T1=0.000050
            })
            self.assertEqual(res["writeRejected"]["total"], 3)
            self.assertEqual(res["writeRejected"]["byReason"], {
                "unconfigured transmit buffer": 1,
                "wrong transmit payload length": 2,
            })

            # At T1=0.000032, slot 269 v1 is no longer current, still has openSnapshot=1 -> pending!
            res_mid = analyze_buffer_run(m, e, "0.000010", "0.000032")
            pend_269_v1 = [p for p in res_mid["pending"] if p["slotId"] == 269 and p["version"] == 1]
            self.assertEqual(len(pend_269_v1), 1)
            self.assertFalse(pend_269_v1[0]["isCurrent"])
            self.assertEqual(pend_269_v1[0]["openSnapshots"], 1)

    def test_validation_and_consistency_errors(self):
        ctrl = "Net.node[0].flexray.controller"
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            # singleShotConsumed without frameSent == 1
            rows = [
                ("0.000010", ctrl, "bufferUpdated", 2, "A", 1, 0, 1, "", "", ""),
                ("0.000020", ctrl, "snapshotSelected", 2, "A", 1, 0, 1, "", "", ""),
                ("0.000030", ctrl, "snapshotResolved", 2, "A", 1, 0, 1, "", 0, ""),
                ("0.000030", ctrl, "bufferCleared", 2, "A", 1, 0, "", 1, "", "singleShotConsumed"),
            ]
            m, e = _write_buffer_fixture(root, rows=rows)
            with self.assertRaises(ValueError):
                analyze_buffer_run(m, e, "0", "0.000050")

            # completed=False
            m_bad, e_bad = _write_buffer_fixture(root, manifest_overrides={"completed": False}, rows=[])
            with self.assertRaisesRegex(ValueError, "completed=true"):
                analyze_buffer_run(m_bad, e_bad, "0", "0.001")

            # empty sources.buffer
            m_nobuf, e_nobuf = _write_buffer_fixture(
                root,
                manifest_overrides={"sources": {"application": [], "buffer": [], "wire": [], "rejection": []}},
                rows=[],
            )
            with self.assertRaisesRegex(ValueError, "sources.buffer"):
                analyze_buffer_run(m_nobuf, e_nobuf, "0", "0.001")

            # T0 > T1 / out of trace bounds
            m_ok, e_ok = _write_buffer_fixture(root, rows=[])
            analyze_buffer_run(m_ok, e_ok, "0", "0.001")  # valid empty trace
            with self.assertRaisesRegex(ValueError, "Invalid analysis window"):
                analyze_buffer_run(m_ok, e_ok, "0.002", "0.001")
            with self.assertRaisesRegex(ValueError, "does not cover"):
                analyze_buffer_run(m_ok, e_ok, "0", "0.02")

            # Nondecreasing timestamp violation
            rows_ts = [
                ("0.000020", ctrl, "bufferUpdated", 2, "A", 1, 0, 1, "", "", ""),
                ("0.000010", ctrl, "bufferUpdated", 2, "A", 1, 0, 2, 1, "", ""),
            ]
            m_ts, e_ts = _write_buffer_fixture(root, rows=rows_ts)
            with self.assertRaises(ValueError):
                analyze_buffer_run(m_ts, e_ts, "0", "0.000050")

    def test_cli_invocation(self):
        ctrl = "Net.node[0].flexray.controller"
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            rows = [
                ("0.000010", ctrl, "bufferUpdated", 2, "A", 1, 0, 1, "", "", ""),
                ("0.000020", ctrl, "snapshotSelected", 2, "A", 1, 0, 1, "", "", ""),
                ("0.000030", ctrl, "snapshotResolved", 2, "A", 1, 0, 1, "", 1, ""),
                ("0.000030", ctrl, "bufferCleared", 2, "A", 1, 0, "", 1, "", "singleShotConsumed"),
            ]
            _write_buffer_fixture(root, rows=rows)
            out_json = root / "summary.json"
            script = Path(__file__).resolve().parents[1] / "buffer_analysis.py"
            subprocess.run(
                [
                    sys.executable,
                    str(script),
                    "--prefix",
                    str(root / "run"),
                    "--t0",
                    "0",
                    "--t1",
                    "0.0001",
                    "--json-out",
                    str(out_json),
                ],
                check=True,
            )
            data = json.loads(out_json.read_text(encoding="utf-8"))
            self.assertEqual(data["counts"]["sent"], 1)
            self.assertEqual(data["counts"]["pending"], 0)


if __name__ == "__main__":
    unittest.main()
