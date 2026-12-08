#!/usr/bin/env python3
"""Offline analysis of FlexRay application-level latency, deadline misses, goodput, and Age of Information."""

import argparse
import csv
from decimal import Decimal
import json
import math
from pathlib import Path


def _dec(value, field_name="value"):
    try:
        d = Decimal(str(value))
    except Exception as exc:
        raise ValueError(f"Invalid decimal for {field_name}: {value!r}") from exc
    if not d.is_finite():
        raise ValueError(f"Non-finite decimal for {field_name}: {value!r}")
    return d


def _dec_str(d):
    if d is None:
        return None
    normalized = d.normalize()
    s = format(normalized, "f")
    if "." in s:
        s = s.rstrip("0").rstrip(".")
    return s if s != "-0" else "0"


def load_experiment_config(experiment_path, config_name):
    data = json.loads(Path(experiment_path).read_text(encoding="utf-8"))
    if data.get("schemaVersion") != 1:
        raise ValueError(f"Unsupported experiment schemaVersion: {data.get('schemaVersion')!r}")
    configs = data.get("configs")
    if not isinstance(configs, dict) or config_name not in configs:
        raise ValueError(f"Config {config_name!r} not found in experiment {experiment_path}")
    cfg = dict(configs[config_name])
    cfg.setdefault("configName", config_name)
    return cfg


def _validate_manifest(manifest, cfg):
    if manifest.get("schemaVersion") != 1:
        raise ValueError(f"Unsupported manifest schemaVersion: {manifest.get('schemaVersion')!r}")
    if manifest.get("completed") is not True:
        raise ValueError("Manifest is not marked completed=true")
    if "configName" in cfg and manifest.get("configName") != cfg["configName"]:
        raise ValueError(f"Manifest configName {manifest.get('configName')!r} != expected {cfg['configName']!r}")
    if manifest.get("runNumber") != cfg.get("runNumber"):
        raise ValueError(f"Manifest runNumber {manifest.get('runNumber')!r} != expected {cfg.get('runNumber')!r}")
    if manifest.get("seedSet") != cfg.get("seedSet"):
        raise ValueError(f"Manifest seedSet {manifest.get('seedSet')!r} != expected {cfg.get('seedSet')!r}")

    T0 = _dec(cfg["T0"], "T0")
    T1 = _dec(cfg["T1"], "T1")
    Tg = _dec(cfg.get("Tg", cfg["T1"]), "Tg")
    if T0 < Decimal(0) or not (T0 <= Tg <= T1) or T1 <= T0:
        raise ValueError(f"Invalid analysis window bounds T0={T0}, Tg={Tg}, T1={T1}")

    trace_start = _dec(manifest.get("traceStart"), "traceStart")
    finish_time = _dec(manifest.get("finishTime"), "finishTime")
    if trace_start > T0 or finish_time < T1:
        raise ValueError(f"Trace interval [{trace_start}, {finish_time}] does not cover [{T0}, {T1}]")

    app_sources = set(manifest.get("sources", {}).get("application", []))
    for stream in cfg.get("streams", []):
        src = stream["source"]
        if src not in app_sources:
            raise ValueError(f"Generating source {src!r} not present in manifest sources.application")
        for dest in stream.get("destinations", []):
            if dest not in app_sources:
                raise ValueError(f"Destination {dest!r} not present in manifest sources.application")

    return T0, Tg, T1


def _parse_events(events_path, cfg):
    expected_header = ["time", "source", "event", "streamId", "sequence", "channel", "usefulBytes", "rejectionReason"]
    stream_expected_source = {int(s["streamId"]): s["source"] for s in cfg.get("streams", [])}
    seen_gen_source = {}
    generated = {}  # (stream_id, seq) -> (gen_time, useful_bytes, source)
    events = []
    prev_time = None

    with Path(events_path).open("r", encoding="utf-8", newline="") as f:
        reader = csv.reader(f, delimiter="\t")
        try:
            header = next(reader)
        except StopIteration as exc:
            raise ValueError(f"Empty application events TSV: {events_path}") from exc
        if header != expected_header:
            raise ValueError(f"Unexpected TSV header {header!r}, expected {expected_header!r}")

        for line_no, row in enumerate(reader, start=2):
            if len(row) != 8:
                raise ValueError(f"Line {line_no}: expected 8 TSV columns, got {len(row)}")
            t_str, source, ev, sid_str, seq_str, ch, ub_str, reason = row
            t = _dec(t_str, f"time@{line_no}")
            if prev_time is not None and t < prev_time:
                raise ValueError(f"Non-monotonic timestamp {t} < {prev_time} at line {line_no}")
            prev_time = t

            sid = int(sid_str) if sid_str != "" else None
            seq = int(seq_str) if seq_str != "" else None
            ub = int(ub_str) if ub_str != "" else None

            if ev == "generated":
                if sid is None or seq is None or ub is None:
                    raise ValueError(f"Line {line_no}: incomplete generated row")
                if sid in stream_expected_source and source != stream_expected_source[sid]:
                    raise ValueError(f"Line {line_no}: unexpected generating host {source!r} for stream {sid}")
                prev_src = seen_gen_source.setdefault(sid, source)
                if prev_src != source:
                    raise ValueError(f"Multiple generating hosts for stream {sid}: {prev_src!r} vs {source!r}")
                if (sid, seq) in generated:
                    raise ValueError(f"Duplicate generation record for ({sid}, {seq}) at line {line_no}")
                generated[(sid, seq)] = (t, ub, source)
            elif ev in ("received", "accepted"):
                if sid is None or seq is None:
                    raise ValueError(f"Line {line_no}: {ev} missing streamId or sequence")
                if (sid, seq) not in generated:
                    raise ValueError(f"Line {line_no}: {ev} references unknown generation ({sid}, {seq})")
                gen_time = generated[(sid, seq)][0]
                if t < gen_time:
                    raise ValueError(f"Line {line_no}: negative latency ({t} < {gen_time}) for ({sid}, {seq})")
                if ub is None:
                    ub = generated[(sid, seq)][1]

            events.append((t, source, ev, sid, seq, ch, ub, reason))

    return generated, events


def _latency_summary(samples):
    if not samples:
        return {"count": 0, "mean": None, "min": None, "max": None, "p95": None}
    ordered = sorted(samples)
    n = len(ordered)
    p95_idx = max(0, min(n - 1, math.ceil(0.95 * n) - 1))
    total = sum(ordered, Decimal(0))
    return {
        "count": n,
        "mean": _dec_str(total / Decimal(n)),
        "min": _dec_str(ordered[0]),
        "max": _dec_str(ordered[-1]),
        "p95": _dec_str(ordered[p95_idx]),
    }


def _compute_aoi(accepted_events, stream_msgs, T0, T1):
    # accepted_events: list of (acc_time, seq) in file order with acc_time <= T1
    pre_t0 = [(t, stream_msgs[seq][0]) for t, seq in accepted_events if t <= T0]
    if pre_t0:
        t_start = T0
        freshest_gen = max(gen_t for _, gen_t in pre_t0)
        start_idx = 0
        while start_idx < len(accepted_events) and accepted_events[start_idx][0] <= T0:
            start_idx += 1
        in_window = accepted_events[start_idx:]
    else:
        in_window = [(t, seq) for t, seq in accepted_events if T0 < t < T1]
        if not in_window:
            return {
                "meanAoI": None,
                "maxObservedAge": None,
                "effectiveDuration": "0",
                "trajectory": [],
            }
        first_acc_t, first_seq = in_window[0]
        t_start = first_acc_t
        freshest_gen = stream_msgs[first_seq][0]
        in_window = in_window[1:]

    t_prev = t_start
    area = Decimal(0)
    init_age = t_start - freshest_gen
    max_age = init_age
    trajectory = [{"time": _dec_str(t_start), "ageBefore": None, "ageAfter": _dec_str(init_age)}]

    for acc_t, seq in in_window:
        if not (t_start < acc_t < T1):
            continue
        gen_t = stream_msgs[seq][0]
        if gen_t <= freshest_gen:
            continue
        dt = acc_t - t_prev
        a0 = t_prev - freshest_gen
        a1 = acc_t - freshest_gen
        area += dt * (a0 + a1) / Decimal(2)
        if a1 > max_age:
            max_age = a1
        freshest_gen = gen_t
        t_prev = acc_t
        after_age = acc_t - freshest_gen
        trajectory.append({"time": _dec_str(acc_t), "ageBefore": _dec_str(a1), "ageAfter": _dec_str(after_age)})

    dt_end = T1 - t_prev
    a0_end = t_prev - freshest_gen
    a1_end = T1 - freshest_gen
    area += dt_end * (a0_end + a1_end) / Decimal(2)
    if a1_end > max_age:
        max_age = a1_end
    trajectory.append({"time": _dec_str(T1), "ageBefore": _dec_str(a1_end), "ageAfter": None})

    eff_dur = T1 - t_start
    if eff_dur <= Decimal(0):
        return {
            "meanAoI": None,
            "maxObservedAge": None,
            "effectiveDuration": "0",
            "trajectory": [],
        }
    return {
        "meanAoI": _dec_str(area / eff_dur),
        "maxObservedAge": _dec_str(max_age),
        "effectiveDuration": _dec_str(eff_dur),
        "trajectory": trajectory,
    }


def analyze_application_run(manifest_path, events_path, experiment_config):
    manifest = json.loads(Path(manifest_path).read_text(encoding="utf-8"))
    T0, Tg, T1 = _validate_manifest(manifest, experiment_config)
    generated, events = _parse_events(events_path, experiment_config)

    window_duration = T1 - T0
    results = {}

    for stream in experiment_config.get("streams", []):
        sid = int(stream["streamId"])
        deadline = _dec(stream["deadline"], "deadline") if stream.get("deadline") is not None else None
        if deadline is not None and deadline < Decimal(0):
            raise ValueError(f"Negative deadline for stream {sid}")

        stream_msgs = {
            seq: (gen_time, ub)
            for (g_sid, seq), (gen_time, ub, _) in generated.items()
            if g_sid == sid
        }

        for dest in stream.get("destinations", []):
            first_acc = {}
            first_rcv = {"A": {}, "B": {}}
            acc_events_in_trace = []
            warmup_before_t0 = False

            for t, source, ev, e_sid, seq, ch, ub, _ in events:
                if e_sid != sid or source != dest:
                    continue
                if ev == "accepted":
                    if t <= T1:
                        acc_events_in_trace.append((t, seq))
                    if seq not in first_acc:
                        first_acc[seq] = t
                    if t < T0:
                        warmup_before_t0 = True
                elif ev == "received" and ch in first_rcv:
                    if seq not in first_rcv[ch]:
                        first_rcv[ch][seq] = t

            # Deadline miss ratio
            if deadline is not None:
                eligible = [
                    (seq, gen_time)
                    for seq, (gen_time, _) in stream_msgs.items()
                    if T0 <= gen_time < T1 and gen_time + deadline <= T1
                ]
                if not eligible:
                    deadline_metrics = {
                        "eligibleCount": 0,
                        "missedCount": None,
                        "missRatio": None,
                    }
                else:
                    missed = sum(
                        1
                        for seq, gen_time in eligible
                        if seq not in first_acc or first_acc[seq] > gen_time + deadline
                    )
                    deadline_metrics = {
                        "eligibleCount": len(eligible),
                        "missedCount": missed,
                        "missRatio": _dec_str(Decimal(missed) / Decimal(len(eligible))),
                    }
            else:
                deadline_metrics = {
                    "eligibleCount": 0,
                    "missedCount": None,
                    "missRatio": None,
                }

            # Logical delivery ratio and latency over cohort [T0, Tg)
            cohort = [
                (seq, gen_time)
                for seq, (gen_time, _) in stream_msgs.items()
                if T0 <= gen_time < Tg
            ]
            delivered_latencies = []
            late_after_deadline = 0
            for seq, gen_time in cohort:
                acc_t = first_acc.get(seq)
                if acc_t is not None and acc_t <= T1:
                    delivered_latencies.append(acc_t - gen_time)
                    if deadline is not None and acc_t > gen_time + deadline:
                        late_after_deadline += 1

            delivery_ratio = (
                _dec_str(Decimal(len(delivered_latencies)) / Decimal(len(cohort)))
                if cohort
                else None
            )

            channel_latency = {}
            for ch in ("A", "B"):
                ch_latencies = [
                    first_rcv[ch][seq] - gen_time
                    for seq, gen_time in cohort
                    if seq in first_rcv[ch] and first_rcv[ch][seq] <= T1
                ]
                channel_latency[ch] = _latency_summary(ch_latencies)

            # Goodput over unique sequences whose FIRST accepted falls in half-open [T0, T1)
            goodput_bits = sum(
                stream_msgs[seq][1] * 8
                for seq, acc_t in first_acc.items()
                if T0 <= acc_t < T1
            )
            goodput_bps = _dec_str(Decimal(goodput_bits) / window_duration)

            key = f"{sid}:{dest}"
            results[key] = {
                "streamId": sid,
                "destination": dest,
                "cohortCount": len(cohort),
                "deliveredCount": len(delivered_latencies),
                "lateAfterDeadlineCount": late_after_deadline,
                "deliveryRatio": delivery_ratio,
                "latency": _latency_summary(delivered_latencies),
                "channelLatency": channel_latency,
                "deadline": deadline_metrics,
                "goodputBps": goodput_bps,
                "warmupAcceptedBeforeT0": warmup_before_t0,
                "aoi": _compute_aoi(acc_events_in_trace, stream_msgs, T0, T1),
            }

    return {
        "schemaVersion": 1,
        "configName": experiment_config.get("configName", manifest.get("configName", "")),
        "T0": _dec_str(T0),
        "Tg": _dec_str(Tg),
        "T1": _dec_str(T1),
        "streams": results,
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--experiment", required=True, type=Path, help="Path to experiment.json")
    parser.add_argument("--config", required=True, help="Configuration name inside experiment.json")
    parser.add_argument("--prefix", required=True, type=Path, help="Recorder file prefix path (<dir>/<prefix>)")
    parser.add_argument("--json-out", type=Path, help="Optional path to write JSON summary")
    args = parser.parse_args()

    cfg = load_experiment_config(args.experiment, args.config)
    manifest_path = Path(f"{args.prefix}-manifest.json")
    events_path = Path(f"{args.prefix}-application-events.tsv")
    summary = analyze_application_run(manifest_path, events_path, cfg)
    output_text = json.dumps(summary, indent=2) + "\n"
    if args.json_out:
        args.json_out.parent.mkdir(parents=True, exist_ok=True)
        args.json_out.write_text(output_text, encoding="utf-8")
    else:
        print(output_text, end="")


if __name__ == "__main__":
    main()
