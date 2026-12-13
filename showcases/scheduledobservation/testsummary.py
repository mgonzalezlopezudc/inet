#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later

import csv
import tempfile
import unittest
from pathlib import Path

from summarize import PATH, summarize

FIELDS = ("event", "tick", "origin", "sequence", "creation_tick", "contact",
          "service_finish_tick", "forecast_arrival_tick", "wire_bytes",
          "status", "x", "y", "z", "expiry_tick")


class SummaryTest(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.addCleanup(self.temporary.cleanup)
        self.directory = Path(self.temporary.name)

    def write(self, name, extra=()):
        rows = [dict(event="estimate", tick=0, status=1),
                dict(event="estimate", tick=3_000_000_000, status=5, x=85, y=65, z=-11, expiry_tick=8_000_000_000),
                dict(event="estimate", tick=8_000_000_000, status=1)]
        for i in range(4):
            creation = 2_430_000_000 + i * 2_000_000_000
            rows.append(dict(event=PATH[0], tick=creation, origin=42, sequence=i, creation_tick=creation))
            if name == "DbrLive" and i in (1, 3):
                for kind, tick in zip(PATH[1:], (creation + 1_000_000_000, creation + 1_100_000_000,
                                                 creation + 1_200_000_000, 11_000_000_000 + i * 10_000_000,
                                                 14_000_000_000 + i * 10_000_000,
                                                 14_010_000_000 + i * 10_000_000,
                                                 14_020_000_000 + i * 10_000_000)):
                    row = dict(event=kind, tick=tick, origin=42, sequence=i, creation_tick=creation)
                    if kind in ("surfaceClaModule", "relayClaModule"):
                        row.update(contact="surface-relay" if kind == "surfaceClaModule" else "relay-shore",
                                   service_finish_tick=tick + 1_000_000, forecast_arrival_tick=tick + 2_000_000)
                    rows.append(row)
        rows.extend(extra)
        rows.sort(key=lambda row: row["tick"])
        rows.append(dict(event="finish", tick=40_000_000_000))
        with (self.directory / (name + "-#0.csv")).open("w", newline="") as stream:
            writer = csv.DictWriter(stream, FIELDS)
            writer.writeheader()
            writer.writerows(rows)

    def test_delivery_and_position(self):
        self.write("DbrLive")
        result = summarize("DbrLive", self.directory)
        self.assertEqual(result[1:5], (4, 2, 2, 0.5))
        self.assertEqual(result[6:], (0.125, 0))

    def test_no_relay(self):
        self.write("NoRelay")
        self.assertEqual(summarize("NoRelay", self.directory)[1:5], (4, 0, 0, 0))

    def test_unmatched_shore_record(self):
        self.write("NoFix", [dict(event="shoreSinkModule", tick=15_000_000_000,
                                  origin=42, sequence=0, creation_tick=2_430_000_000)])
        with self.assertRaises(ValueError):
            summarize("NoFix", self.directory)

    def test_wrong_contact(self):
        self.write("DbrLive")
        path = self.directory / "DbrLive-#0.csv"
        path.write_text(path.read_text().replace("surface-relay", "relay-shore", 1))
        with self.assertRaises(ValueError):
            summarize("DbrLive", self.directory)


if __name__ == "__main__":
    unittest.main()
