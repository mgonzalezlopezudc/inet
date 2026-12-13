#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later

import csv
import tempfile
import unittest
from pathlib import Path

from summarize import summarize_runtime


FIELDS = ("event", "tick", "node", "origin", "sequence", "created_tick", "status",
          "x", "y", "z", "oldest_tick", "expiry_tick", "tx_id", "bytes")


class RuntimeSummaryTest(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.addCleanup(self.temporary.cleanup)
        self.directory = Path(self.temporary.name)

    def write(self, extra=(), valid=True):
        rows = [dict(event="estimate", tick=0, node="relay", status=1)]
        if valid:
            rows.extend([dict(event="estimate", tick=1_000_000_000, node="relay", status=5,
                              x=0, y=0, z=-4, oldest_tick=0, expiry_tick=7_000_000_000),
                         dict(event="estimate", tick=5_000_000_000, node="relay", status=1)])
        for i in range(4):
            tick = 2_430_000_000 + i * 2_000_000_000
            rows.append(dict(event="sent", tick=tick, node="sourceModule",
                             origin=42, sequence=i, created_tick=tick))
        rows += [dict(event="sent", tick=5_300_000_000, node="relayModule",
                      origin=42, sequence=1, created_tick=4_430_000_000),
                 dict(event="received", tick=5_370_000_000, node="sinkModule",
                      origin=42, sequence=1, created_tick=4_430_000_000),
                 dict(event="sent", tick=9_300_000_000, node="relayModule",
                      origin=42, sequence=3, created_tick=8_430_000_000),
                 dict(event="received", tick=9_370_000_000, node="sinkModule",
                      origin=42, sequence=3, created_tick=8_430_000_000),
                 dict(event="tx_start", tick=9_900_000_000, node="ranging/RuntimeRouting.relay.rangingRadio",
                      tx_id=5, bytes=34)]
        rows.extend(extra)
        rows.sort(key=lambda row: row["tick"])
        rows.append(dict(event="finish", tick=10_000_000_000))
        with (self.directory / "DbrLive-#0.csv").open("w", newline="") as stream:
            writer = csv.DictWriter(stream, FIELDS)
            writer.writeheader()
            writer.writerows(rows)

    def test_position_and_unfinished_transmission(self):
        self.write()
        row = summarize_runtime("DbrLive", self.directory)
        self.assertEqual(row[1:5], (4, 2, 2, 2))
        self.assertAlmostEqual(row[5], 0.94)
        self.assertAlmostEqual(row[7], 0.4)
        self.assertAlmostEqual(row[8], 86)
        self.assertEqual(row[9], 1)
        self.assertIn('"incomplete":1', row[10])

    def test_missing_position_has_undefined_error(self):
        self.write(valid=False)
        row = summarize_runtime("DbrLive", self.directory)
        self.assertEqual(row[7:9], (0, ""))

    def test_unmatched_record_rejected(self):
        self.write([dict(event="received", tick=6_000_000_000, node="sinkModule",
                         origin=42, sequence=2, created_tick=6_430_000_000)])
        with self.assertRaises(ValueError):
            summarize_runtime("DbrLive", self.directory)

    def test_unmatched_transmission_end_rejected(self):
        self.write([dict(event="tx_end", tick=3_000_000_000, node="ip/sink", tx_id=1, bytes=98)])
        with self.assertRaises(ValueError):
            summarize_runtime("DbrLive", self.directory)


if __name__ == "__main__":
    unittest.main()
