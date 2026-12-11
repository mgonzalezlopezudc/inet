# SPDX-License-Identifier: LGPL-3.0-or-later

import csv
import io
import struct
import unittest
from fractions import Fraction

from observation_freshness import analyze, read_capture


NANOSECONDS = 10**9


def record(sequence, generated, origin=42, payload=b"temperature"):
    return (struct.pack("!BIQQH", 1, origin, sequence, generated * NANOSECONDS,
                        len(payload)) + payload).hex()


def source(sequence, generated, origin=42):
    return ("sent", origin, generated, record(sequence, generated, origin), "")


def sink(sequence, generated, delivery, origin=42, payload=b"temperature"):
    return ("received", "", delivery, record(sequence, generated, origin, payload), "")


def capture(events, generated, received, stop=20):
    stream = io.StringIO()
    writer = csv.writer(stream)
    writer.writerow(("kind", "origin", "timeSeconds", "recordHex", "total"))
    for origin in generated:
        writer.writerow(("source", origin, "", "", ""))
    writer.writerows(events)
    for origin, count in generated.items():
        if count is not None:
            writer.writerow(("sourceTotal", origin, "", "", count))
    if received is not None:
        writer.writerow(("sinkTotal", "", "", "", received))
    if stop is not None:
        writer.writerow(("finished", "", stop, "", ""))
    stream.seek(0)
    return read_capture(stream)


class ObservationFreshnessTest(unittest.TestCase):
    def setUp(self):
        self.samples = [source(0, 2), source(1, 7), source(2, 10), source(3, 18)]
        self.deliveries = [sink(0, 2, 5), sink(1, 7, 10), sink(2, 10, 15)]

    def evaluate(self, events=None, generated=None, received=3, start=0, stop=20):
        return analyze(capture(events if events is not None else self.samples + self.deliveries,
                               generated if generated is not None else {42: 4}, received, stop),
                       start=start, horizon=20, deadline=4)

    def test_exact_area_and_warmup(self):
        result = self.evaluate()
        age = result["origins"][42]
        self.assertEqual(age["areaSecondsSquared"], Fraction(185, 2))
        self.assertEqual(age["meanSeconds"], Fraction(37, 6))
        self.assertEqual(age["coverage"], Fraction(3, 4))
        self.assertEqual(age["peakSeconds"], 10)
        deadline = result["deadline"]
        self.assertEqual((deadline["timely"], deadline["late"], deadline["matured"],
                          deadline["censored"]), (2, 1, 3, 1))
        warm = self.evaluate(start=8)
        self.assertEqual(warm["origins"][42]["areaSecondsSquared"], 79)
        self.assertEqual(warm["origins"][42]["coverage"], 1)
        self.assertEqual((warm["deadline"]["matured"], warm["deadline"]["late"]), (1, 1))

    def test_duplicates_conflicts_and_stale(self):
        events = (self.samples + self.deliveries + [source(4, 3), sink(4, 3, 12),
                  sink(4, 3, 14), sink(4, 4, 16, payload=b"nonsense")])
        result = self.evaluate(events, {42: 5}, 6)
        self.assertEqual(result["origins"][42]["areaSecondsSquared"], Fraction(185, 2))
        self.assertEqual(result["receipts"], {"unique": 4, "duplicates": 2, "conflicts": 1})
        self.assertEqual((result["deadline"]["matured"], result["deadline"]["late"]), (4, 2))

    def test_horizon_equality_and_missing(self):
        events = [source(0, 16), source(1, 5), source(2, 19), sink(0, 16, 20)]
        result = self.evaluate(events, {42: 3}, 1)
        age = result["origins"][42]
        self.assertEqual((age["coverage"], age["meanSeconds"], age["peakSeconds"]), (0, None, None))
        deadline = result["deadline"]
        self.assertEqual((deadline["timely"], deadline["missing"], deadline["censored"]), (1, 1, 1))
        censored = self.evaluate([source(2, 19)], {42: 1}, 0)["deadline"]
        self.assertIsNone(censored["successRatio"])
        self.assertEqual(censored["matured"], 0)
        with self.assertRaises(ValueError):
            self.evaluate(start=20)

    def test_sink_capture_gap_invalidates_age_and_deadline(self):
        result = self.evaluate(self.samples + self.deliveries[::2])
        self.assertIsNone(result["origins"][42])
        self.assertIsNone(result["deadline"]["successRatio"])
        self.assertEqual(result["deadline"]["unknown"], 1)

    def test_refusal_counts_as_generation_without_delivery(self):
        events = [("refused", 42, 2, record(0, 2), "")]
        result = self.evaluate(events, {42: 1}, 0)
        self.assertTrue(result["deadlineCaptureComplete"])
        self.assertEqual(result["deadline"]["missing"], 1)
        self.assertEqual(result["deadline"]["successRatio"], 0)
        self.assertEqual(result["origins"][42]["coverage"], 0)

    def test_source_capture_gap_and_wrong_identity_preserve_age(self):
        for samples in (self.samples[1:], [source(61, 2)] + self.samples[1:]):
            with self.subTest(samples=samples):
                result = self.evaluate(samples + self.deliveries)
                self.assertEqual(result["origins"][42]["areaSecondsSquared"], Fraction(185, 2))
                self.assertIsNone(result["deadline"]["successRatio"])

    def test_sink_counts_before_cohort_filtering_and_same_tick(self):
        result = self.evaluate(self.samples + self.deliveries + [source(0, 9, 17),
                               sink(0, 9, 10, 17), sink(0, 9, 10, 63),
                               source(4, 8), sink(4, 8, 10)], {42: 5, 17: 1}, 6)
        self.assertEqual(result["origins"][42]["areaSecondsSquared"], Fraction(175, 2))
        self.assertEqual(result["origins"][17]["coverage"], Fraction(1, 2))
        self.assertIsNotNone(result["deadline"]["successRatio"])
        self.assertEqual(result["receipts"]["unique"], 5)

    def test_unfinished_capture_and_invalid_timestamp(self):
        result = self.evaluate(stop=None)
        self.assertIsNone(result["origins"][42])
        self.assertIsNone(result["deadline"]["successRatio"])
        with self.assertRaises(ValueError):
            self.evaluate([sink(0, 3, 2)], {42: 0}, 1)

    def test_truncated_last_row_preserves_prefix(self):
        prefix = ("kind,origin,timeSeconds,recordHex,total\nsource,42,,,\n"
                  f"sent,42,1,{record(1, 1)},\nsourceTotal,42,,,1\nsinkTotal,,,,0\n")
        incomplete = read_capture(io.StringIO(prefix + "finished,,"))
        result = analyze(incomplete, start=0, horizon=20, deadline=4)
        self.assertEqual(result["deadline"]["unknown"], 1)
        self.assertIsNone(result["deadline"]["successRatio"])
        with self.assertRaises(ValueError):
            read_capture(io.StringIO(prefix + "finished,,\n"))


if __name__ == "__main__":
    unittest.main()
