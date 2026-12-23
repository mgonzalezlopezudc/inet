from decimal import Decimal
import json
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from application_analysis import analyze_application_run, load_experiment_config


def _write_fixture(root: Path, manifest_overrides=None, rows=None):
    manifest = {
        "schemaVersion": 1,
        "completed": True,
        "runId": "Reference-0",
        "configName": "Reference",
        "runNumber": 0,
        "seedSet": 0,
        "traceStart": "0",
        "finishTime": "0.06",
        "sources": {
            "application": ["Net.node[0].host", "Net.node[1].host", "Net.node[2].host"],
            "buffer": [],
            "wire": [],
            "rejection": [],
        },
        "signals": {"application": ["applicationEvent"], "buffer": [], "wire": [], "rejection": []},
        "wireOperationalInterruptions": {},
        "frameRejections": {},
    }
    if manifest_overrides:
        manifest.update(manifest_overrides)
    manifest_path = root / "run-manifest.json"
    manifest_path.write_text(json.dumps(manifest), encoding="utf-8")

    events_path = root / "run-application-events.tsv"
    lines = ["time\tsource\tevent\tstreamId\tsequence\tchannel\tusefulBytes\trejectionReason"]
    for row in (rows or []):
        lines.append("\t".join(str(c) for c in row))
    events_path.write_text("\n".join(lines) + "\n", encoding="utf-8")
    return manifest_path, events_path


class ApplicationAnalysisTests(unittest.TestCase):
    def test_reference_deadline_latency_goodput_and_boundaries(self):
        # gen/acc/D (ms): 0/3/5, 10/15/5, 20/26/5 (late), 30/none/5 (missed), T1=45ms -> 4 eligible, 2 missed (50%).
        # Also verify stream 2 acc == T1 == gen + D (at 45ms) and stream 3 (gen=40, D=10) excluded from eligible.
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            rows = [
                ("0", "Net.node[0].host", "generated", 1, 0, "", 10, ""),
                ("0.003", "Net.node[2].host", "received", 1, 0, "A", 10, ""),
                ("0.003", "Net.node[2].host", "accepted", 1, 0, "A", 10, ""),
                ("0.004", "Net.node[2].host", "received", 1, 0, "B", 10, ""),
                ("0.004", "Net.node[2].host", "accepted", 1, 0, "B", 10, ""),
                ("0.010", "Net.node[0].host", "generated", 1, 1, "", 10, ""),
                ("0.015", "Net.node[2].host", "received", 1, 1, "A", 10, ""),
                ("0.015", "Net.node[2].host", "accepted", 1, 1, "A", 10, ""),
                ("0.020", "Net.node[0].host", "generated", 1, 2, "", 10, ""),
                ("0.026", "Net.node[2].host", "received", 1, 2, "A", 10, ""),
                ("0.026", "Net.node[2].host", "accepted", 1, 2, "A", 10, ""),
                ("0.030", "Net.node[0].host", "generated", 1, 3, "", 10, ""),
                # Stream 2 & 3 at 0.040
                ("0.040", "Net.node[0].host", "generated", 2, 0, "", 10, ""),
                ("0.040", "Net.node[0].host", "generated", 3, 0, "", 8, ""),
                # Rejected frame on destination must not break analysis
                ("0.041", "Net.node[2].host", "rejected", "", "", "A", "", "tooShort"),
                # Exact acc == T1 == gen + D at 0.045
                ("0.045", "Net.node[1].host", "received", 2, 0, "A", 10, ""),
                ("0.045", "Net.node[1].host", "accepted", 2, 0, "A", 10, ""),
            ]
            manifest_path, events_path = _write_fixture(root, rows=rows)
            exp = {
                "schemaVersion": 1,
                "configs": {
                    "Reference": {
                        "runNumber": 0,
                        "seedSet": 0,
                        "T0": "0",
                        "Tg": "0.045",
                        "T1": "0.045",
                        "streams": [
                            {"streamId": 1, "source": "Net.node[0].host", "destinations": ["Net.node[1].host", "Net.node[2].host"], "deadline": "0.005"},
                            {"streamId": 2, "source": "Net.node[0].host", "destinations": ["Net.node[1].host"], "deadline": "0.005"},
                            {"streamId": 3, "source": "Net.node[0].host", "destinations": ["Net.node[2].host"], "deadline": "0.010"},
                        ],
                    }
                },
            }
            exp_path = root / "experiment.json"
            exp_path.write_text(json.dumps(exp), encoding="utf-8")
            cfg = load_experiment_config(exp_path, "Reference")
            res = analyze_application_run(manifest_path, events_path, cfg)
            s1 = res["streams"]["1:Net.node[2].host"]
            self.assertEqual(s1["deadline"]["eligibleCount"], 4)
            self.assertEqual(s1["deadline"]["missedCount"], 2)
            self.assertEqual(Decimal(s1["deadline"]["missRatio"]), Decimal("0.5"))
            self.assertEqual(s1["cohortCount"], 4)
            self.assertEqual(s1["deliveredCount"], 3)
            self.assertEqual(s1["lateAfterDeadlineCount"], 1)
            self.assertEqual(Decimal(s1["deliveryRatio"]), Decimal("0.75"))
            self.assertEqual(Decimal(s1["latency"]["min"]), Decimal("0.003"))
            self.assertEqual(Decimal(s1["latency"]["max"]), Decimal("0.006"))
            self.assertEqual(s1["channelLatency"]["A"]["count"], 3)
            self.assertEqual(s1["channelLatency"]["B"]["count"], 1)
            # 3 * 10 bytes * 8 = 240 bits over 0.045s
            self.assertEqual(Decimal(s1["goodputBps"]), Decimal(240) / Decimal("0.045"))
            self.assertFalse(s1["warmupAcceptedBeforeT0"])

            # Second destination for stream 1 (never received)
            s1_d1 = res["streams"]["1:Net.node[1].host"]
            self.assertEqual(s1_d1["deliveredCount"], 0)
            self.assertEqual(s1_d1["deadline"]["missedCount"], 4)

            s2 = res["streams"]["2:Net.node[1].host"]
            self.assertEqual(s2["deadline"]["eligibleCount"], 1)
            self.assertEqual(s2["deadline"]["missedCount"], 0)
            self.assertEqual(Decimal(s2["deadline"]["missRatio"]), Decimal("0"))
            self.assertEqual(s2["deliveredCount"], 1)
            self.assertEqual(Decimal(s2["latency"]["mean"]), Decimal("0.005"))
            # Exact acc == T1 excluded from [T0, T1) goodput!
            self.assertEqual(Decimal(s2["goodputBps"]), Decimal("0"))

            s3 = res["streams"]["3:Net.node[2].host"]
            self.assertEqual(s3["deadline"]["eligibleCount"], 0)
            self.assertIsNone(s3["deadline"]["missRatio"])

    def test_validation_rejects_incomplete_or_missing_subscription(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            manifest_path, events_path = _write_fixture(root, manifest_overrides={"completed": False})
            cfg = {
                "configName": "Reference",
                "runNumber": 0,
                "seedSet": 0,
                "T0": "0",
                "T1": "0.045",
                "streams": [{"streamId": 1, "source": "Net.node[0].host", "destinations": ["Net.node[2].host"]}],
            }
            with self.assertRaisesRegex(ValueError, "completed=true"):
                analyze_application_run(manifest_path, events_path, cfg)

            manifest_path, events_path = _write_fixture(root)
            analyze_application_run(manifest_path, events_path, cfg)  # valid empty trace
            cfg_missing = dict(cfg)
            cfg_missing["streams"] = [{"streamId": 1, "source": "Net.node[0].host", "destinations": ["Net.unsubscribed.host"]}]
            with self.assertRaisesRegex(ValueError, "Destination.*not present"):
                analyze_application_run(manifest_path, events_path, cfg_missing)

    def test_aoi_reference_and_boundaries(self):
        # Reference: accept gen=0 at 3ms, gen=5 at 8ms, delayed gen=0 at 10ms (ignored), T1=13ms
        # -> mean (27.5 + 27.5)/10 = 5.5 ms, max 8 ms.
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            rows = [
                ("0", "Net.node[0].host", "generated", 1, 0, "", 8, ""),
                ("0.003", "Net.node[2].host", "accepted", 1, 0, "A", 8, ""),
                ("0.005", "Net.node[0].host", "generated", 1, 1, "", 8, ""),
                ("0.008", "Net.node[2].host", "accepted", 1, 1, "A", 8, ""),
                ("0.010", "Net.node[2].host", "accepted", 1, 0, "B", 8, ""),
            ]
            manifest_path, events_path = _write_fixture(root, rows=rows)
            cfg = {
                "configName": "Reference",
                "runNumber": 0,
                "seedSet": 0,
                "T0": "0",
                "T1": "0.013",
                "streams": [{"streamId": 1, "source": "Net.node[0].host", "destinations": ["Net.node[2].host"]}],
            }
            aoi = analyze_application_run(manifest_path, events_path, cfg)["streams"]["1:Net.node[2].host"]["aoi"]
            self.assertEqual(Decimal(aoi["meanAoI"]), Decimal("0.0055"))
            self.assertEqual(Decimal(aoi["maxObservedAge"]), Decimal("0.008"))
            self.assertEqual(Decimal(aoi["effectiveDuration"]), Decimal("0.010"))

        # Pre-T0 warmup, pre-T0 generation accepted inside (T0, T1), exact T0 & T1 boundaries, and empty delivery.
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            rows = [
                # Stream 1: warmup at exact T0=5ms with gen=2ms (age(5+)=3ms -> age(15-)=13ms, mean=8ms)
                ("0.002", "Net.node[0].host", "generated", 1, 0, "", 8, ""),
                # Stream 2: generated at 2ms (<T0), accepted at 7ms (in (T0, T1)) -> t_start=7ms, eff=8ms, age 5..13ms -> mean 9ms
                ("0.002", "Net.node[0].host", "generated", 2, 0, "", 8, ""),
                ("0.005", "Net.node[2].host", "accepted", 1, 0, "A", 8, ""),
                ("0.007", "Net.node[2].host", "accepted", 2, 0, "A", 8, ""),
                # Stream 3: only accepted at exact T1=15ms -> eff=0, None
                ("0.010", "Net.node[0].host", "generated", 3, 0, "", 8, ""),
                ("0.015", "Net.node[2].host", "accepted", 3, 0, "A", 8, ""),
            ]
            manifest_path, events_path = _write_fixture(root, rows=rows)
            cfg = {
                "configName": "Reference",
                "runNumber": 0,
                "seedSet": 0,
                "T0": "0.005",
                "T1": "0.015",
                "streams": [
                    {"streamId": 1, "source": "Net.node[0].host", "destinations": ["Net.node[2].host"]},
                    {"streamId": 2, "source": "Net.node[0].host", "destinations": ["Net.node[2].host"]},
                    {"streamId": 3, "source": "Net.node[0].host", "destinations": ["Net.node[2].host"]},
                    {"streamId": 4, "source": "Net.node[0].host", "destinations": ["Net.node[2].host"]},
                ],
            }
            streams = analyze_application_run(manifest_path, events_path, cfg)["streams"]
            self.assertEqual(Decimal(streams["1:Net.node[2].host"]["aoi"]["effectiveDuration"]), Decimal("0.010"))
            self.assertEqual(Decimal(streams["1:Net.node[2].host"]["aoi"]["meanAoI"]), Decimal("0.008"))
            self.assertEqual(Decimal(streams["1:Net.node[2].host"]["aoi"]["maxObservedAge"]), Decimal("0.013"))
            self.assertEqual(Decimal(streams["2:Net.node[2].host"]["aoi"]["effectiveDuration"]), Decimal("0.008"))
            self.assertEqual(Decimal(streams["2:Net.node[2].host"]["aoi"]["meanAoI"]), Decimal("0.009"))
            self.assertEqual(Decimal(streams["2:Net.node[2].host"]["aoi"]["maxObservedAge"]), Decimal("0.013"))
            self.assertIsNone(streams["3:Net.node[2].host"]["aoi"]["meanAoI"])
            self.assertEqual(Decimal(streams["3:Net.node[2].host"]["aoi"]["effectiveDuration"]), Decimal("0"))
            self.assertIsNone(streams["4:Net.node[2].host"]["aoi"]["meanAoI"])


if __name__ == "__main__":
    unittest.main()
