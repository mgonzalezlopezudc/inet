# SPDX-License-Identifier: LGPL-3.0-or-later
"""Exercise the observatory capture and result checks without an INET build."""

import csv
import json
from pathlib import Path
import struct
import tempfile
import unittest

from observatory import feedback, read_records, read_results, seconds


class ObservatoryTest(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.directory = Path(temporary.name)
        self.trace = self.directory / "Demo-0.csv"
        # A two-byte record created at 0.1 s and received 1 ns before its deadline.
        self.wire = (struct.pack(">BIQQH", 1, 42, 0, 100000000, 2) + b"ab").hex()
        self.rows = [
            ["kind", "origin", "timeSeconds", "recordHex", "total"],
            ["source", 42, "", "", ""], ["source", 202, "", "", ""],
            ["sent", 42, "0.1", self.wire, ""],
            ["ingress0", "", "0.11", self.wire, ""],
            ["egress0", "", "0.12", self.wire, ""],
            ["ingress1", "", "0.13", self.wire, ""],
            ["ingress3", "", "0.14", self.wire, ""],
            ["bundle3", "", "0.15", self.wire, ""],
            ["received", "", "0.299999999", self.wire, ""],
            ["sourceTotal", 42, "", "", 1], ["sourceTotal", 202, "", "", 0],
            ["sinkTotal", "", "", "", 1], ["finished", "", "1", "", ""],
        ]

    def write_trace(self, rows):
        with self.trace.open("w", newline="") as stream:
            csv.writer(stream).writerows(rows)

    def parse(self, rows):
        self.write_trace(rows)
        return read_records(self.trace, "200ms")

    def test_delivery_paths_and_first_receipt(self):
        records, horizon = self.parse(self.rows)
        self.assertEqual(horizon, 1)
        self.assertEqual(len(records), 1)
        self.assertEqual(records[0]["created"], 0.1)
        self.assertEqual(records[0]["deadline"], 0.3)
        self.assertEqual(records[0]["received"], 0.299999999)
        coastal = [["ingress2", "", "0.13", self.wire, ""], ["egress2", "", "0.13", self.wire, ""]]
        self.assertEqual(self.parse(self.rows[:6] + coastal + self.rows[7:])[0][0]["received"], 0.299999999)
        self.rows.insert(9, ["received", "", "0.2", self.wire, ""])
        self.rows[-2][-1] = 2
        self.assertEqual(self.parse(self.rows)[0][0]["received"], 0.2)

    def test_refused_or_lost(self):
        for kind in ("sent", "refused"):
            self.rows[3][0] = kind
            self.rows[-2][-1] = 0
            self.assertIsNone(self.parse(self.rows[:4] + self.rows[-4:])[0][0]["received"])
        self.rows[-2][-1] = 1
        with self.assertRaisesRegex(ValueError, "out-of-order"):
            self.parse(self.rows)

    def test_malformed_and_conflicting_records(self):
        for wire in ("xx", "01", "02" + self.wire[2:], self.wire[:-2], self.wire + "00",
                     self.wire[:-2] + "ff"):
            with self.subTest(wire=wire), self.assertRaises(ValueError):
                self.rows[9][3] = wire
                self.parse(self.rows)

    def test_identity_and_event_order(self):
        for row, field, value in [(3, 1, 202), (3, 2, "0.099999999"), (4, 2, "nan"),
                                  (5, 2, "0.105"), (7, 0, "unknown"), (8, 0, "received")]:
            with self.subTest(row=row, value=value), self.assertRaises(ValueError):
                rows = [r.copy() for r in self.rows]
                rows[row][field] = value
                self.parse(rows)
        for missing in range(1, len(self.rows)):
            with self.subTest(missing=missing), self.assertRaises(ValueError):
                self.parse(self.rows[:missing] + self.rows[missing+1:])

    def test_duplicate_declarations_events_and_totals(self):
        for index in (1, 3, 10, 11, 12, 13):
            with self.subTest(index=index), self.assertRaises(ValueError):
                self.parse(self.rows[:index+1] + self.rows[index:])
        for index in (10, 12):
            rows = [r.copy() for r in self.rows]
            rows[index][-1] = 2
            with self.subTest(index=index), self.assertRaises(ValueError):
                self.parse(rows)

    def test_exact_expiry_and_late_duplicate(self):
        self.rows[9][2] = "0.3"
        with self.assertRaisesRegex(ValueError, "Expired"):
            self.parse(self.rows)
        self.rows.insert(9, ["received", "", "0.2", self.wire, ""])
        self.rows[-2][-1] = 2
        with self.assertRaisesRegex(ValueError, "Expired"):
            self.parse(self.rows)

    def test_time_units_and_invalid_age(self):
        for value in ("0.2", "0.2s", "200ms", "200000us", "2e8ns"):
            self.assertEqual(float(seconds(value)), 0.2)
        self.write_trace(self.rows)
        for value in ("", "0s", "-200ms", "nan", "inf", "1e999s", "200m", "1ss"):
            with self.subTest(value=value), self.assertRaises(ValueError):
                read_records(self.trace, value)

    def test_config_cannot_be_a_path(self):
        for config in ("", "..", "/tmp/file", "../file", "a/b", r"a\b", "a.b", "Name\n"):
            with self.subTest(config=config), self.assertRaisesRegex(ValueError, "Invalid configuration"):
                read_results(self.directory, config)

    def write_results(self):
        self.write_trace(self.rows)
        self.sca = self.directory / "Demo-#0.sca"
        self.vec = self.directory / "Demo-#0.vec"
        header = ("version 3\nrun Demo-0\nattr configname Demo\nattr network SmartOceanObservatory\n"
                  "attr runnumber 0\n")
        lines = [header]
        for key, value in [
                ("shore.app[1] maxRecordAge", "200ms"),
                ("groundRelay.app[0] contacts", "0 0.1 1"),
                ("gateway.app[0] availability", "0s 500ms"),
                ("gateway.app[0] satAvailability", "0s 1s"),
                ("source.app[0] opticalAvailability", "0s 1s"),
                ("source.app[0] sourceId", "42"), ("auv.app[0] sourceId", "202")]:
            if " " in value:
                value = json.dumps(json.dumps(value))
            lines.append(f"par SmartOceanObservatory.{key} {value}\n")
        for key, value in [("source.app[0] generated", 1), ("auv.app[0] generated", 0),
                           ("gateway.app[0] accepted", 1), ("sat[0].satApp groundHandoffs", 1),
                           ("shore.app[1] unique", 1), ("shore.app[1] duplicates", 0),
                           ("shore.app[1] received", 1), ("shore.app[1] conflicts", 0)]:
            lines.append(f"scalar SmartOceanObservatory.{key} {value}\n")
        vectors = [header, "vector 0 SmartOceanObservatory.ship[0].satMac activeSatelliteId:vector ETV\n0 1 0 1\n"]
        for index, node in enumerate(("source", "gateway", "auv"), 1):
            module = f"SmartOceanObservatory.{node}.energyStorage"
            lines.append(f"par {module} initialCapacity 10J\n")
            vectors.append(f"vector {index} {module} residualEnergyCapacity:vector ETV\n{index} 2 0.5 9\n")
        vectors.append("vector 4 SmartOceanObservatory.shore.app[1] observationDelay:vector ETV\n"
                       "4 3 0.299999999 0.199999999\n")
        self.sca.write_text("".join(lines))
        self.vec.write_text("".join(vectors))

    def test_result_join_and_independent_counters(self):
        self.write_results()
        run = read_results(self.directory, "Demo")
        self.assertEqual(run["counts"], (1, 1, 1, 0))
        self.assertEqual(run["radioJoules"], 3)
        self.assertEqual(run["links"]["udp"], [(0, 0.5)])
        original = self.sca.read_text()
        for name in ("generated", "accepted", "unique", "duplicates", "received", "conflicts", "groundHandoffs"):
            with self.subTest(name=name), self.assertRaises(ValueError):
                self.sca.write_text(original.replace(f" {name} ", f" {name} 9"))
                read_results(self.directory, "Demo")

    def test_mismatched_results_and_bad_samples(self):
        self.write_results()
        original = self.vec.read_text()
        for old, new in [("run Demo-0", "run another"), ("configname Demo", "configname Wrong"),
                         ("0.5 9", "2 9"), ("0.5 9", "0.5 nan"), ("0.5 9", "0.5 9\n1 3 0.4 8")]:
            with self.subTest(new=new), self.assertRaises(ValueError):
                self.vec.write_text(original.replace(old, new))
                read_results(self.directory, "Demo")

    def test_duplicate_measurements(self):
        self.write_results()
        for path, prefix in [(self.vec, "vector "), (self.sca, "par "), (self.sca, "scalar ")]:
            original = path.read_text()
            repeated = next(line for line in original.splitlines() if line.startswith(prefix))
            path.write_text(original + repeated + "\n")
            with self.subTest(prefix=prefix), self.assertRaisesRegex(ValueError, "Duplicate"):
                read_results(self.directory, "Demo")
            path.write_text(original)

    def test_wrong_capture_with_same_totals(self):
        self.write_results()
        self.rows[9][2] = "0.29"
        self.write_trace(self.rows)
        with self.assertRaisesRegex(ValueError, "shore delay vector"):
            read_results(self.directory, "Demo")

    def test_exported_network_name(self):
        self.write_results()
        for path in (self.sca, self.vec):
            path.write_text(path.read_text().replace("attr network SmartOceanObservatory",
                "attr network inet.showcases.maritimecapstone.SmartOceanObservatory"))
        read_results(self.directory, "Demo")
        self.vec.write_text(self.vec.read_text().replace("inet.showcases.maritimecapstone.", "other."))
        with self.assertRaisesRegex(ValueError, "Unexpected run"):
            read_results(self.directory, "Demo")

    def test_feedback_excludes_censored_and_ambiguous_attempts(self):
        record = dict(events=[["egress0", 70]], deadline=90, received=71)
        coastal = dict(config="Observatory", horizon=100, records=[
            record, dict(record, deadline=101, received=None), dict(record, events=record["events"] * 2)])
        satellite = dict(config="CoastalOutage", horizon=100, records=[record, dict(record, received=None)])
        ini = feedback([coastal, satellite])
        self.assertIn("udpDeliveryProbability = 0.666666667", ini)
        self.assertIn("satDeliveryProbability = 0.500000000", ini)
        self.assertIn("satEstimatedDelay = 1.000000000s", ini)
        with self.assertRaises(ValueError):
            feedback([coastal])
