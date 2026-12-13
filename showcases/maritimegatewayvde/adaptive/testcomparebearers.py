# SPDX-License-Identifier: LGPL-3.0-or-later

import csv
import importlib.util
import io
import sys
import tempfile
import unittest
from collections import Counter
from fractions import Fraction
from pathlib import Path

SPEC = importlib.util.spec_from_file_location("compare_bearers", Path(__file__).with_name("compare-bearers.py"))
comparison = importlib.util.module_from_spec(SPEC)
sys.modules[SPEC.name] = comparison
SPEC.loader.exec_module(comparison)


ORIGIN = 42
SCALE = -12
TICKS = 10**-SCALE
HORIZON = Fraction(123)


def row(event, time, identity=None, bearer="", request="", result="", wire="", ready=""):
    origin, sequence = identity or ("", "")
    tick = Fraction(time) * TICKS
    assert tick.denominator == 1
    return [event, tick.numerator, SCALE, origin, sequence, bearer, request, result, wire, ready]


def wire(generation, sequence=0, payload=b"0123456789"):
    return (comparison.HEADER.pack(1, ORIGIN, sequence, generation * 10**9, len(payload)) + payload).hex()


def rows_for_records(*, generations=(63,), source="acoustic", backhaul="udp", receipt_time=None,
                     duplicates=False, refuse=False, service_result=0):
    rows = [row("queue", 0, result=0)]
    for sequence, generation in enumerate(generations):
        identity = (ORIGIN, sequence)
        observation = wire(generation, sequence)
        if refuse:
            rows.append(row("refused", generation, identity, wire=observation))
            continue
        route_time = generation + 1
        request = sequence if backhaul in ("ter", "sat") else ""
        rows.extend((
            row("sent", generation, identity, source, wire=observation, ready=3),
            row("admission", route_time, identity, wire=observation),
            row("queue", route_time, result=1),
            row("handoff", route_time, identity, backhaul, request, wire=observation, ready=7),
            row("queue", route_time, result=0),
        ))
        if receipt_time is not None:
            rows.append(row("receipt", receipt_time, identity, wire=observation))
            if duplicates:
                rows.append(row("receipt", receipt_time + Fraction(1, TICKS), identity, wire=observation))
        if request != "":
            rows.append(row("completion", route_time + 2, identity, backhaul, request, result=service_result))
    rows.sort(key=lambda item: item[1])
    rows.extend((
        row("sourceTotal", HORIZON, (ORIGIN, ""), result=len(generations)),
        row("sinkTotal", HORIZON, result=sum(item[0] == "receipt" for item in rows)),
        row("finished", HORIZON),
    ))
    return rows


def to_csv(rows):
    output = io.StringIO(newline="")
    writer = csv.writer(output)
    writer.writerow(comparison.COLUMNS)
    writer.writerows(rows)
    return output.getvalue()


def parse(rows):
    return comparison.read_trace(io.StringIO(to_csv(rows), newline=""))


class CompareBearersTest(unittest.TestCase):
    def test_deadline_is_exclusive_with_picosecond_ticks(self):
        tick = Fraction(1, TICKS)
        for offset, expected in ((-tick, "timely"), (Fraction(0), "late"), (tick, "late")):
            with self.subTest(offset=offset):
                trace = parse(rows_for_records(receipt_time=93 + offset))
                summary = comparison.summarize(trace, HORIZON, (50, 30))
                self.assertEqual(summary["deadlineSeconds"]["30"][expected], 1)
                self.assertEqual(summary["deadlineSeconds"]["50"]["timely"], 1)

    def test_service_outcome_and_first_receipt_are_independent(self):
        trace = parse(rows_for_records(backhaul="sat", receipt_time=65, duplicates=True, service_result=8))
        summary = comparison.summarize(trace, HORIZON, (50,))
        self.assertEqual(summary["serviceResultsByCode"]["sat"], {"8": 1})
        self.assertEqual(summary["uniqueShoreReceipts"], 1)
        self.assertEqual(summary["duplicateShoreReceipts"], 1)
        self.assertEqual(summary["deliveredApplicationBytes"], 10)
        self.assertEqual(summary["evaluationCostJoules"], 5)
        self.assertEqual(summary["evaluationCostJoulesPerDeliveredByte"], Fraction(1, 2))
        self.assertEqual(summary["deliveryDelaySeconds"]["values"], [2])
        self.assertEqual(summary["freshnessBySource"][ORIGIN]["definedSeconds"], 58)

    def test_service_without_delivery_charges_cost(self):
        trace = parse(rows_for_records(backhaul="ter", service_result=0))
        summary = comparison.summarize(trace, HORIZON, (50,))
        self.assertEqual(summary["acceptedHandoffsWithoutShoreReceipt"], 1)
        self.assertEqual(summary["serviceResultsByCode"]["ter"], {"0": 1})
        self.assertEqual(summary["evaluationCostJoules"], 3)
        self.assertIsNone(summary["evaluationCostJoulesPerDeliveredByte"])

    def test_refused_offer_counts_in_deadline_cohort(self):
        summary = comparison.summarize(parse(rows_for_records(refuse=True)), HORIZON, (50, 61))
        self.assertEqual(summary["offered"], 1)
        self.assertEqual(summary["sourceRefused"], 1)
        self.assertEqual(summary["deadlineSeconds"]["50"]["missing"], 1)
        self.assertEqual(summary["deadlineSeconds"]["61"]["rightCensored"], 1)
        self.assertEqual(summary["evaluationCostJoules"], 0)
        self.assertIsNone(summary["deliveryDelaySeconds"]["median"])

    def test_queue_is_integrated_as_piecewise_constant(self):
        result = comparison.queue_metrics([(0, 0), (1, 2), (2, 2), (3, 1), (5, 0)], Fraction(7))
        self.assertEqual(result["recordSeconds"], 6)
        self.assertEqual(result["peakRecords"], 2)
        self.assertEqual(result["meanRecords"], Fraction(6, 7))
        self.assertEqual(len(result["transitions"]), 4)

    def test_common_evaluation_cost_is_independent_of_policy(self):
        attempts = Counter(dict.fromkeys(comparison.BEARERS, 1))
        before = comparison.evaluation_cost(attempts)
        comparison.policy_order("WeightedEnergy", agreement=False)
        after = comparison.evaluation_cost(attempts)
        self.assertEqual(list(before.values()), list(map(Fraction, ("2", "0.5", "0.1", "1", "3"))))
        self.assertEqual(sum(before.values()), Fraction("6.6"))
        self.assertEqual(before, after)

    def test_agreement_and_discrimination_preferences(self):
        for policy in comparison.POLICIES:
            with self.subTest(policy=policy):
                order = comparison.policy_order(policy, agreement=True)
                self.assertEqual(order, {"source": ["optical", "acoustic"], "gateway": ["udp", "ter", "sat"]})
                good = parse(rows_for_records(source="optical", backhaul="udp"))
                comparison.check_control(good, "Agreement", policy)
        for policy, source, gateway in zip(comparison.POLICIES, ("optical", "acoustic", "optical"), ("udp", "ter", "sat")):
            with self.subTest(policy=policy):
                comparison.check_control(parse(rows_for_records(source=source, backhaul="udp")), "Source", policy)
                comparison.check_control(parse(rows_for_records(source="acoustic", backhaul=gateway)), "Gateway", policy)
                wrong = next(bearer for bearer in comparison.SOURCE_BEARERS if bearer != source)
                with self.assertRaisesRegex(comparison.CaptureError, "wrong source bearer"):
                    comparison.check_control(parse(rows_for_records(source=wrong, backhaul="udp")), "Source", policy)
                wrong = next(bearer for bearer in comparison.GATEWAY_BEARERS if bearer != gateway)
                with self.assertRaisesRegex(comparison.CaptureError, "wrong gateway bearer"):
                    comparison.check_control(parse(rows_for_records(source="acoustic", backhaul=wrong)), "Gateway", policy)

    def test_missing_decision_and_missing_readiness(self):
        source_rows = rows_for_records(source="optical")
        next(item for item in source_rows if item[0] == "sent")[-1] = 2
        with self.assertRaisesRegex(comparison.CaptureError, "simultaneous source choice"):
            comparison.check_control(parse(source_rows), "Source", "Earliest")
        trace = parse(rows_for_records(refuse=True))
        with self.assertRaisesRegex(comparison.CaptureError, "missing decision"):
            comparison.check_control(trace, "Gateway", "Earliest")
        rows = rows_for_records()
        next(item for item in rows if item[0] == "handoff")[-1] = 1
        with self.assertRaisesRegex(comparison.CaptureError, "simultaneous gateway choice"):
            comparison.check_control(parse(rows), "Gateway", "Earliest")

    def test_incomplete_capture_is_rejected(self):
        rows = rows_for_records(receipt_time=65)
        for deleted, diagnostic in (("sinkTotal", "sink total"), ("sourceTotal", "source total"), ("finished", "finish")):
            with self.subTest(deleted=deleted):
                trace = parse([item for item in rows if item[0] != deleted])
                with self.assertRaisesRegex(comparison.CaptureError, diagnostic):
                    comparison.summarize(trace, HORIZON, (50,))
        with self.assertRaisesRegex(comparison.CaptureError, "Incomplete final"):
            comparison.read_trace(io.StringIO(to_csv(rows).rstrip("\r\n")))

    def test_reject_duplicate_and_conflicting_wire(self):
        rows = rows_for_records(receipt_time=65)
        with self.assertRaisesRegex(comparison.CaptureError, "Duplicate offered identity"):
            parse(rows[:2] + [rows[1]] + rows[2:])
        next(item for item in rows if item[0] == "receipt")[-2] = wire(63, payload=b"abcdefghij")
        with self.assertRaisesRegex(comparison.CaptureError, "Conflicting wire"):
            parse(rows)

    def test_reject_mismatched_completion(self):
        rows = rows_for_records(backhaul="ter")
        next(item for item in rows if item[0] == "completion")[6] = 99
        with self.assertRaisesRegex(comparison.CaptureError, "Unmatched"):
            parse(rows)

    def test_require_matched_scalar_metadata_and_observed_totals(self):
        trace = parse(rows_for_records(backhaul="sat", receipt_time=65))
        data = b"""version 3
run AgreementWeightedEnergy-0-example
attr configname AgreementWeightedEnergy
attr network AdaptiveObservation
attr seedset 0
attr runnumber 0
attr repetition 0
scalar AdaptiveObservation.source.app[0] generated 1
scalar AdaptiveObservation.gateway.app[0] accepted 1
scalar AdaptiveObservation.gateway.app[0] submissionsAttempted 1
scalar AdaptiveObservation.gateway.app[0] vdeSubmitted 0
scalar AdaptiveObservation.gateway.app[0] satSubmitted 1
scalar AdaptiveObservation.gateway.app[0] queued 0
scalar AdaptiveObservation.shore.app[0] received 1
"""
        read_scalars = comparison.check_scalar_summary
        self.assertEqual(read_scalars(data, "AgreementWeightedEnergy", 0, trace), "AgreementWeightedEnergy-0-example")
        with self.assertRaisesRegex(comparison.CaptureError, "Unmatched scalar run metadata"):
            read_scalars(data, "AgreementWeightedEnergy", 1, trace)
        with self.assertRaisesRegex(comparison.CaptureError, "disagrees with capture"):
            read_scalars(data.replace(b"received 1", b"received 2"), "AgreementWeightedEnergy", 0, trace)

    def test_compare_requires_matched_workload_and_all_configurations(self):
        with tempfile.TemporaryDirectory() as temporary:
            directory = Path(temporary)
            for config in comparison.CONFIGS:
                if config in comparison.FULL_CONFIGS:
                    case = rows_for_records(generations=comparison.FULL_GENERATIONS)
                else:
                    prefix = next(prefix for prefix in comparison.PREFIXES if config.startswith(prefix))
                    policy = config[len(prefix):]
                    order = comparison.policy_order(policy, agreement=prefix == "Agreement")
                    source = "acoustic" if prefix == "Gateway" else order["source"][0]
                    backhaul = "udp" if prefix == "Source" else order["gateway"][0]
                    case = rows_for_records(source=source, backhaul=backhaul)
                (directory / f"{config}.csv").write_text(to_csv(case), encoding="utf-8")
            result = comparison.compare(directory, HORIZON, (50, 30))
            self.assertEqual(len(result["fullPath"]), 4)
            self.assertEqual(len(result["controlDecisions"]), 9)
            path = directory / "Legacy.csv"
            original = path.read_text()
            path.write_text(original.replace(wire(63), wire(63, payload=b"abcdefghij")), encoding="utf-8")
            with self.assertRaisesRegex(comparison.CaptureError, "unmatched offered cohort"):
                comparison.compare(directory, HORIZON, (50, 30))
            path.unlink()
            with self.assertRaisesRegex(comparison.CaptureError, "Legacy:"):
                comparison.compare(directory, HORIZON, (50, 30))


if __name__ == "__main__":
    unittest.main()
