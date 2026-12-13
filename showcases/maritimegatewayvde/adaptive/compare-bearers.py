#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later

"""Check matched maritime bearer traces and report per-run delivery and cost."""

import argparse
import csv
import hashlib
import io
import json
import re
import sys
from collections import Counter
from dataclasses import dataclass, field
from fractions import Fraction
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[3] / "examples/maritimegateway/scripts"))
from observation_freshness import HEADER, Observation, freshness, natural, read_observation


COLUMNS = ("event", "time_ticks", "scale_exp", "source_id", "sequence", "bearer",
           "request_id", "result", "wire_hex", "ready_mask")
SOURCE_BEARERS = ("acoustic", "optical")
GATEWAY_BEARERS = ("udp", "ter", "sat")
BEARERS = SOURCE_BEARERS + GATEWAY_BEARERS
ACKNOWLEDGED = frozenset(("ter", "sat"))
GATEWAY_MASKS = {"udp": 1, "ter": 2, "sat": 4}
EVALUATION_COST = dict(zip(BEARERS, map(Fraction, ("2", "0.5", "0.1", "1", "3"))))
DELAYS = tuple(map(Fraction, (4, 1, 1, 5, 12)))
AGREEMENT_PROBABILITIES = tuple(map(Fraction, ("0.95", "0.65", "0.90", "0.98", "0.85")))
DISCRIMINATION_PROBABILITIES = tuple(map(Fraction, ("0.95", "0.10", "0.10", "0.95", "0.90")))
DISCRIMINATION_COST = tuple(map(Fraction, ("2", "0.05", "1", "3", "0.5")))
POLICIES = ("Earliest", "WeightedDelay", "WeightedEnergy")
FULL_CONFIGS = ("Legacy",) + POLICIES
PREFIXES = ("Agreement", "Source", "Gateway")
CONFIGS = FULL_CONFIGS + tuple(prefix + policy for prefix in PREFIXES for policy in POLICIES)
FULL_GENERATIONS = (63, 66, 69, 72)
CONTROL_GENERATIONS = (63,)
EXPECTED_ORIGIN = 42


class CaptureError(ValueError):
    """The capture cannot establish the requested comparison."""


@dataclass(frozen=True)
class Offer:
    record: Observation
    bearer: str
    ready_mask: int


@dataclass(frozen=True)
class Handoff:
    time: Fraction
    bearer: str
    request: int | None
    ready_mask: int | None


@dataclass
class Trace:
    offers: dict = field(default_factory=dict)
    admissions: dict = field(default_factory=dict)
    handoffs: dict = field(default_factory=dict)
    completions: dict = field(default_factory=dict)
    receipts: list = field(default_factory=list)
    queue: list = field(default_factory=list)
    source_totals: dict = field(default_factory=dict)
    sink_total: int | None = None
    finished_at: Fraction | None = None
    scale: int | None = None


def require(condition, message):
    if not condition:
        raise CaptureError(message)


def row_identity(origin, sequence):
    origin, sequence = natural(origin), natural(sequence)
    require(0 < origin < 2**32 and sequence < 2**64, "Observation identity is outside its wire range")
    return (origin, sequence)


def complete_lines(stream):
    for line in stream:
        require(line.endswith("\n"), "Incomplete final capture row")
        yield line


def read_trace(stream):
    trace = Trace()
    reader = csv.reader(complete_lines(stream), strict=True)
    require(tuple(next(reader, ())) == COLUMNS, "Invalid capture header")
    previous_time = Fraction(0)
    request_ids = {}
    for row in reader:
        try:
            require(len(row) == len(COLUMNS) and trace.finished_at is None, "Invalid or trailing capture row")
            event, tick, scale, origin, sequence, bearer, request, result, wire, ready = row
            require(re.fullmatch(r"-[0-9]+", scale), "Invalid simulation scale exponent")
            scale = int(scale)
            require(-18 <= scale <= -9 and trace.scale in (None, scale), "Conflicting or unsupported simulation scale")
            trace.scale = scale
            time = Fraction(natural(tick), 10**-scale)
            require(time >= previous_time, "Event times run backwards")
            previous_time = time
            if event == "queue":
                require(not any((origin, sequence, bearer, request, wire, ready)), "Invalid queue row")
                trace.queue.append((time, natural(result)))
                continue
            if event == "sourceTotal":
                key = natural(origin)
                require(key not in trace.source_totals and not any((sequence, bearer, request, wire, ready)),
                        "Invalid or duplicate source total")
                trace.source_totals[key] = natural(result)
                continue
            if event == "sinkTotal":
                require(trace.sink_total is None and not any((origin, sequence, bearer, request, wire, ready)),
                        "Invalid or duplicate sink total")
                trace.sink_total = natural(result)
                continue
            if event == "finished":
                require(not any((origin, sequence, bearer, request, result, wire, ready)), "Invalid final row")
                trace.finished_at = time
                continue
            identity = row_identity(origin, sequence)
            if event in ("sent", "refused"):
                require(identity not in trace.offers, f"Duplicate offered identity {identity}")
                require(not any((request, result)) and
                        (bearer in SOURCE_BEARERS if event == "sent" else not bearer and not ready), "Invalid source decision")
                mask = natural(ready) if event == "sent" else 0
                if event == "sent":
                    require(1 <= mask <= 3 and mask & (1 << SOURCE_BEARERS.index(bearer)),
                            "Selected source bearer is outside the readiness mask")
                record = read_observation(time, wire)
                require(record.identity == identity and record.generation == time, "Offer does not match wire identity/time")
                trace.offers[identity] = Offer(record, bearer, mask)
                continue
            offer = trace.offers.get(identity)
            require(offer is not None and offer.bearer, f"{event} without source handoff for {identity}")
            if event in ("admission", "handoff", "receipt"):
                record = read_observation(time, wire)
                require(record.identity == identity and record.wire == offer.record.wire,
                        f"Conflicting wire at {event} for {identity}")
            if event == "admission":
                require(identity not in trace.admissions and not any((bearer, request, result, ready)),
                        f"Invalid or duplicate gateway admission {identity}")
                trace.admissions[identity] = time
            elif event == "handoff":
                require(identity in trace.admissions and identity not in trace.handoffs and
                        bearer in GATEWAY_BEARERS and not result, f"Invalid or duplicate gateway handoff {identity}")
                request_id = natural(request) if bearer in ACKNOWLEDGED else None
                mask = natural(ready) if ready else None
                require(mask is None or 0 <= mask <= 7, "Invalid gateway readiness mask")
                require(mask in (None, 0) or mask & GATEWAY_MASKS[bearer], "Selected gateway bearer is outside the readiness mask")
                require(bearer in ACKNOWLEDGED or not request, "Unexpected UDP request ID")
                if request_id is not None:
                    request_key = (bearer, request_id)
                    require(request_key not in request_ids, f"Duplicate service request {request_key}")
                    request_ids[request_key] = identity
                trace.handoffs[identity] = Handoff(time, bearer, request_id, mask)
            elif event == "completion":
                request_key = (bearer, natural(request))
                require(request_ids.get(request_key) == identity and identity not in trace.completions and
                        not any((wire, ready)) and re.fullmatch(r"-1|[0-9]+", result),
                        f"Unmatched, duplicate or invalid service completion {request_key}")
                trace.completions[identity] = int(result)
            elif event == "receipt":
                require(identity in trace.handoffs and not any((bearer, request, result, ready)),
                        f"Invalid receipt or missing gateway handoff {identity}")
                trace.receipts.append(record)
            else:
                raise CaptureError(f"Unknown event {event!r}")
        except ValueError as error:
            raise CaptureError(f"Capture row {reader.line_num}: {error}") from error
    return trace


def validate_capture(trace, horizon):
    require(trace.finished_at == horizon, "Capture has no finish at the requested horizon")
    require(trace.sink_total == len(trace.receipts), "Missing or inconsistent sink total")
    offered_counts = Counter(identity[0] for identity in trace.offers)
    require(bool(offered_counts) and trace.source_totals == offered_counts, "Missing or inconsistent source total")
    require(bool(trace.queue) and trace.queue[0] == (0, 0), "Queue trace lacks an empty initial state")


def cohort(trace):
    return {identity: (offer.record.generation, offer.record.wire) for identity, offer in trace.offers.items()}


def validate_cohort(trace, generations):
    observed = sorted((identity, offer.record.generation, offer.record.wire[HEADER.size:])
                      for identity, offer in trace.offers.items())
    require(len(observed) == len(generations), "Unexpected number of offered records")
    require(all(identity == (EXPECTED_ORIGIN, sequence) and generation == expected and len(payload) == 10
                for sequence, ((identity, generation, payload), expected) in enumerate(zip(observed, generations))),
            "Offered source, sequence, generation schedule or payload size differs from the workload")


def evaluation_cost(attempts):
    return {bearer: attempts[bearer] * EVALUATION_COST[bearer] for bearer in BEARERS}


def deadline_metrics(offers, first_receipts, horizon, deadline):
    counts = dict.fromkeys(("matured", "timely", "late", "missing", "rightCensored"), 0)
    for identity, offer in offers.items():
        due = offer.record.generation + deadline
        if due > horizon:
            counts["rightCensored"] += 1
            continue
        counts["matured"] += 1
        receipt = first_receipts.get(identity)
        if receipt is None:
            counts["missing"] += 1
        else:
            counts["timely" if receipt.event_time < due else "late"] += 1
    counts["timelyRatio"] = (Fraction(counts["timely"], counts["matured"])
                              if counts["matured"] else None)
    return counts


def quantile(ordered, probability):
    if not ordered:
        return None
    index = (len(ordered) - 1) * probability
    lower = int(index)
    upper = min(lower + 1, len(ordered) - 1)
    return ordered[lower] + (ordered[upper] - ordered[lower]) * (index - lower)


def queue_metrics(samples, horizon):
    transitions = [samples[0]]
    for time, occupancy in samples[1:]:
        if occupancy != transitions[-1][1]:
            transitions.append((time, occupancy))
    area = sum(records * (stop - start)
               for (start, records), (stop, _) in zip(transitions, transitions[1:] + [(horizon, 0)]))
    return {"peakRecords": max(occupancy for _, occupancy in transitions),
            "meanRecords": area / horizon, "recordSeconds": area,
            "transitions": [{"timeSeconds": time, "records": occupancy} for time, occupancy in transitions]}


def summarize(trace, horizon, deadlines):
    validate_capture(trace, horizon)
    first_receipts = {}
    for receipt in trace.receipts:
        first_receipts.setdefault(receipt.identity, receipt)
    delay = sorted(receipt.event_time - receipt.generation for receipt in first_receipts.values())
    delivered_bytes = sum(len(receipt.wire) - HEADER.size for receipt in first_receipts.values())
    attempts = Counter(offer.bearer for offer in trace.offers.values() if offer.bearer)
    attempts.update(handoff.bearer for handoff in trace.handoffs.values())
    costs = evaluation_cost(attempts)
    service_results = {bearer: Counter() for bearer in ACKNOWLEDGED}
    for identity, handoff in trace.handoffs.items():
        if handoff.bearer in ACKNOWLEDGED:
            code = trace.completions.get(identity)
            service_results[handoff.bearer]["pending" if code is None else str(code)] += 1
    arrivals = {bearer: 0 for bearer in GATEWAY_BEARERS}
    for identity in first_receipts:
        arrivals[trace.handoffs[identity].bearer] += 1
    total_cost = sum(costs.values())
    origin_ids = sorted(trace.source_totals)
    paths = []
    for identity, offer in sorted(trace.offers.items()):
        service = trace.handoffs.get(identity)
        receipt = first_receipts.get(identity)
        paths.append({
            "sourceId": identity[0],
            "sequence": identity[1],
            "generationSeconds": offer.record.generation,
            "sourceBearer": offer.bearer or None,
            "gatewayAdmissionSeconds": trace.admissions.get(identity),
            "gatewayBearer": service.bearer if service else None,
            "gatewayHandoffSeconds": service.time if service else None,
            "gatewayRequestId": service.request if service else None,
            "serviceResult": trace.completions.get(identity),
            "firstShoreReceiptSeconds": receipt.event_time if receipt else None,
        })
    return {
        "offered": len(trace.offers),
        "sourceRefused": sum(not offer.bearer for offer in trace.offers.values()),
        "gatewayAdmitted": len(trace.admissions),
        "gatewayAdmittedWithoutHandoff": len(trace.admissions) - len(trace.handoffs),
        "attempts": {bearer: attempts[bearer] for bearer in BEARERS},
        "serviceResultsByCode": service_results,
        "acceptedHandoffsWithoutShoreReceipt": len(trace.handoffs) - len(first_receipts),
        "uniqueShoreReceipts": len(first_receipts),
        "duplicateShoreReceipts": len(trace.receipts) - len(first_receipts),
        "uniqueShoreReceiptsByGatewayBearer": arrivals,
        "deliveredApplicationBytes": delivered_bytes,
        "pathsByIdentity": paths,
        "firstShoreReceiptOrder": [receipt.identity for receipt in first_receipts.values()],
        "deliveryDelaySeconds": {
            "samples": len(delay), "values": delay, "min": quantile(delay, Fraction(0)),
            "median": quantile(delay, Fraction(1, 2)), "p95": quantile(delay, Fraction(95, 100)),
            "max": quantile(delay, Fraction(1)),
        },
        "deadlineSeconds": {str(limit): deadline_metrics(trace.offers, first_receipts, horizon, limit)
                            for limit in deadlines},
        "freshnessBySource": {
            origin: freshness([(receipt.event_time, receipt.generation) for receipt in first_receipts.values()
                               if receipt.origin == origin], Fraction(0), horizon)
            for origin in origin_ids
        },
        "evaluationCostJoules": total_cost,
        "evaluationCostJoulesByBearer": costs,
        "evaluationCostJoulesPerDeliveredByte": total_cost / delivered_bytes if delivered_bytes else None,
        "queue": queue_metrics(trace.queue, horizon),
    }


def policy_order(policy, *, agreement=False):
    probabilities = ((Fraction(1),) * len(BEARERS) if policy == "Earliest" else
                     AGREEMENT_PROBABILITIES if agreement else DISCRIMINATION_PROBABILITIES)
    costs = tuple(EVALUATION_COST.values()) if agreement else DISCRIMINATION_COST
    metric = costs if policy == "WeightedEnergy" else DELAYS
    scores = tuple(p / cost for p, cost in zip(probabilities, metric))
    return {
        leg: sorted(names, key=lambda name: (-scores[BEARERS.index(name)], DELAYS[BEARERS.index(name)],
                                             costs[BEARERS.index(name)], BEARERS.index(name)))
        for leg, names in (("source", SOURCE_BEARERS), ("gateway", GATEWAY_BEARERS))
    }


def check_control(trace, prefix, policy):
    require(len(trace.offers) == 1, f"{prefix}{policy} must contain one offered record")
    (identity, offer), = trace.offers.items()
    handoff = trace.handoffs.get(identity)
    require(offer.bearer and handoff is not None, f"{prefix}{policy} has a missing decision")
    order = policy_order(policy, agreement=prefix == "Agreement")
    if prefix in ("Agreement", "Source"):
        require(offer.ready_mask == 3, f"{prefix}{policy} lacks a simultaneous source choice")
        require(offer.bearer == order["source"][0], f"{prefix}{policy} selected the wrong source bearer")
    if prefix in ("Agreement", "Gateway"):
        require(handoff.ready_mask == 7, f"{prefix}{policy} lacks a simultaneous gateway choice")
        require(handoff.bearer == order["gateway"][0], f"{prefix}{policy} selected the wrong gateway bearer")
    if prefix == "Source":
        require(handoff.bearer == "udp", f"{prefix}{policy} violated the pinned UDP backhaul")
    if prefix == "Gateway":
        require(offer.bearer == "acoustic", f"{prefix}{policy} violated the pinned acoustic source path")
    return {
        "sourceBearer": offer.bearer,
        "sourceReadyMask": offer.ready_mask,
        "gatewayBearer": handoff.bearer,
        "gatewayReadyMask": handoff.ready_mask,
        "gatewayHandoffSeconds": handoff.time,
        "predictedPreference": order,
    }


def check_scalar_summary(data, config, seed, trace):
    """Reconcile the capture with the selected scalar run and production counters."""
    network = "AdaptiveObservation"
    source = f"{network}.source.app[0]"
    gateway = f"{network}.gateway.app[0]"
    shore = f"{network}.shore.app[0]"
    gateway_attempts = Counter(handoff.bearer for handoff in trace.handoffs.values())
    expected = {
        (source, "generated"): len(trace.offers),
        (gateway, "accepted"): len(trace.admissions),
        (gateway, "submissionsAttempted"): len(trace.handoffs),
        (gateway, "vdeSubmitted"): gateway_attempts["ter"],
        (gateway, "satSubmitted"): gateway_attempts["sat"],
        (gateway, "queued"): trace.queue[-1][1],
        (shore, "received"): len(trace.receipts),
    }
    attrs, counters, run_ids = {}, {}, []
    checked_attrs = {"configname": config, "network": network, "seedset": str(seed),
                     "runnumber": "0", "repetition": "0"}
    for line in data.decode("utf-8").splitlines():
        parts = line.split()
        if parts and parts[0] == "run":
            require(len(parts) == 2, "Malformed scalar run ID")
            run_ids.append(parts[1])
        elif len(parts) == 3 and parts[0] == "attr" and parts[1] in checked_attrs:
            require(parts[1] not in attrs, f"Duplicate scalar run attribute {parts[1]}")
            attrs[parts[1]] = parts[2]
        elif len(parts) == 4 and parts[0] == "scalar" and tuple(parts[1:3]) in expected:
            key = tuple(parts[1:3])
            require(key not in counters, f"Duplicate scalar counter {key}")
            counters[key] = Fraction(parts[3])
    require(len(run_ids) == 1 and attrs == checked_attrs, f"Unmatched scalar run metadata {attrs}")
    for key, count in expected.items():
        require(counters.get(key) == count, f"Scalar counter {key} disagrees with capture")
    return run_ids[0]


def compare(directory, horizon, deadlines, *, seed=None):
    traces, inputs = {}, {}
    for config in CONFIGS:
        path = directory / f"{config}.csv"
        try:
            data = path.read_bytes()
            with io.StringIO(data.decode("utf-8"), newline="") as stream:
                trace = read_trace(stream)
            validate_capture(trace, horizon)
            validate_cohort(trace, FULL_GENERATIONS if config in FULL_CONFIGS else CONTROL_GENERATIONS)
            traces[config] = trace
            inputs[config] = {"file": str(path), "sha256": hashlib.sha256(data).hexdigest()}
            if seed is not None:
                scalar_path = path.with_suffix(".sca")
                scalar_data = scalar_path.read_bytes()
                inputs[config]["runId"] = check_scalar_summary(scalar_data, config, seed, trace)
                inputs[config]["scalarFile"] = str(scalar_path)
                inputs[config]["scalarSha256"] = hashlib.sha256(scalar_data).hexdigest()
        except (OSError, ValueError, csv.Error) as error:
            raise CaptureError(f"{config}: {error}") from error
    for group in (FULL_CONFIGS,) + tuple(tuple(prefix + policy for policy in POLICIES) for prefix in PREFIXES):
        baseline = cohort(traces[group[0]])
        for config in group[1:]:
            require(cohort(traces[config]) == baseline, f"{config} has an unmatched offered cohort")
    controls = {}
    for prefix in PREFIXES:
        for policy in POLICIES:
            config = prefix + policy
            controls[config] = check_control(traces[config], prefix, policy)
    gateway_arrivals = [tuple(traces["Gateway" + policy].admissions.values()) for policy in POLICIES]
    require(len(set(gateway_arrivals)) == 1 and len(gateway_arrivals[0]) == 1,
            "Gateway discrimination controls do not have matched ingress")
    return {
        "status": "complete",
        "inputs": inputs,
        "horizonSeconds": horizon,
        "runsPerCondition": 1,
        "independentRunUncertainty": None,
        "configuredFullPathPreference": {policy: policy_order(policy) for policy in POLICIES},
        "fullPath": {config: summarize(traces[config], horizon, deadlines) for config in FULL_CONFIGS},
        "controlDecisions": controls,
        "controlOutcomes": {config: summarize(traces[config], horizon, deadlines) for config in controls},
    }


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path, help="directory with one CSV per deterministic configuration")
    parser.add_argument("--horizon", type=Fraction, default=Fraction(123), help="analysis end in seconds")
    parser.add_argument("--deadline", type=Fraction, default=Fraction(50), help="primary deadline in seconds")
    parser.add_argument("--secondary-deadline", type=Fraction, default=Fraction(30), help="secondary deadline in seconds")
    parser.add_argument("--mode", choices=("debug", "release"), required=True)
    parser.add_argument("--seed", type=int, required=True, help="seed set used to produce all inputs")
    parser.add_argument("--revision", required=True, help="checkout revision used to produce all inputs")
    args = parser.parse_args(argv)
    if not 0 < args.deadline <= args.horizon or not 0 < args.secondary_deadline <= args.horizon or args.seed < 0:
        parser.error("Require positive deadlines within the horizon and a nonnegative seed")
    metadata = {"mode": args.mode, "seedSet": args.seed, "revision": args.revision}
    try:
        result = compare(args.directory, args.horizon, (args.deadline, args.secondary_deadline), seed=args.seed)
    except (CaptureError, csv.Error) as error:
        print(json.dumps({"status": "unknown", "runMetadata": metadata, "error": str(error)}, indent=2))
        return 1
    print(json.dumps({"runMetadata": metadata, **result}, indent=2, default=float))
    return 0


if __name__ == "__main__":
    sys.exit(main())
