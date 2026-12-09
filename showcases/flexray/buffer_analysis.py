#!/usr/bin/env python3
"""Offline analysis of FlexRay controller buffer and snapshot outcome logs."""

import argparse
import csv
from decimal import Decimal
import json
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


def _int_field(value, field_name, line_no):
    if value == "":
        raise ValueError(f"Line {line_no}: missing required {field_name}")
    try:
        return int(value)
    except ValueError as exc:
        raise ValueError(f"Line {line_no}: invalid integer {value!r} for {field_name}") from exc


def _opt_int_field(value, field_name, line_no):
    if value == "":
        return None
    return _int_field(value, field_name, line_no)


def _validate_manifest_and_window(manifest, T0, T1):
    if manifest.get("schemaVersion") != 1:
        raise ValueError(f"Unsupported manifest schemaVersion: {manifest.get('schemaVersion')!r}")
    if manifest.get("completed") is not True:
        raise ValueError("Manifest is not marked completed=true")

    t0 = _dec(T0, "T0")
    t1 = _dec(T1, "T1")
    if t0 < Decimal(0) or t0 > t1:
        raise ValueError(f"Invalid analysis window bounds T0={t0}, T1={t1}")

    trace_start = _dec(manifest.get("traceStart"), "traceStart")
    finish_time = _dec(manifest.get("finishTime"), "finishTime")
    if trace_start > t0 or finish_time < t1:
        raise ValueError(f"Trace interval [{trace_start}, {finish_time}] does not cover [{t0}, {t1}]")

    buffer_sources = manifest.get("sources", {}).get("buffer")
    if not isinstance(buffer_sources, list) or not buffer_sources:
        raise ValueError("Manifest sources.buffer must be a non-empty list")

    run_id = manifest.get("runId")
    if run_id is None or run_id == "":
        raise ValueError("Manifest missing non-empty runId")

    return str(run_id), t0, t1


def _finalize_version(entry, terminal_time):
    if entry["isCurrent"] or entry["openSnapshots"] != 0 or entry["outcome"] is not None:
        return
    if entry["anyFrameSent"]:
        outcome = "sent"
    else:
        cause = entry["removalCause"]
        if cause == "superseded":
            outcome = "supersededWithoutSent"
        elif cause == "invalidated":
            outcome = "invalidatedWithoutSent"
        elif cause == "lifecycle":
            outcome = "clearedByLifecycleWithoutSent"
        else:
            raise ValueError(f"Unexpected removal cause without sent frame for {entry['key']}: {cause!r}")
    entry["outcome"] = outcome
    entry["terminalTime"] = terminal_time


def analyze_buffer_run(manifest_path, events_path, T0, T1) -> dict:
    """Replay buffer events up to T1 and classify terminal outcomes in [T0, T1] and pending versions at T1."""
    manifest = json.loads(Path(manifest_path).read_text(encoding="utf-8"))
    run_id, t0, t1 = _validate_manifest_and_window(manifest, T0, T1)

    expected_header = [
        "time", "source", "event", "slotId", "channel",
        "cycleRepetition", "cycleOffset", "version",
        "previousValidVersion", "frameSent", "reason",
    ]

    buffers = {}  # buffer_key -> current valid version int or None
    versions = {}  # version_key -> version state dict
    version_order = []
    write_rejected_by_reason = {}
    write_rejected_total = 0
    prev_time = None

    with Path(events_path).open("r", encoding="utf-8", newline="") as f:
        reader = csv.reader(f, delimiter="\t")
        try:
            header = next(reader)
        except StopIteration as exc:
            raise ValueError(f"Empty buffer events TSV: {events_path}") from exc
        if header != expected_header:
            raise ValueError(f"Unexpected TSV header {header!r}, expected {expected_header!r}")

        for line_no, row in enumerate(reader, start=2):
            if len(row) != 11:
                raise ValueError(f"Line {line_no}: expected 11 TSV columns, got {len(row)}")
            t_str, source, ev, slot_str, ch, rep_str, off_str, ver_str, prev_str, sent_str, reason = row
            t = _dec(t_str, f"time@{line_no}")
            if prev_time is not None and t < prev_time:
                raise ValueError(f"Non-monotonic timestamp {t} < {prev_time} at line {line_no}")
            prev_time = t

            if t > t1:
                # Never peek past T1 into future state transitions.
                continue

            if ev == "writeRejected":
                if t0 <= t <= t1:
                    write_rejected_by_reason[reason] = write_rejected_by_reason.get(reason, 0) + 1
                    write_rejected_total += 1
                continue

            slot_id = _int_field(slot_str, "slotId", line_no)
            if ch not in ("A", "B"):
                raise ValueError(f"Line {line_no}: invalid channel {ch!r}")
            cycle_rep = _int_field(rep_str, "cycleRepetition", line_no)
            cycle_off = _int_field(off_str, "cycleOffset", line_no)
            bk = (run_id, source, slot_id, ch, cycle_rep, cycle_off)

            if ev == "bufferUpdated":
                ver = _int_field(ver_str, "version", line_no)
                prev_ver = _opt_int_field(prev_str, "previousValidVersion", line_no)
                curr_ver = buffers.get(bk)
                if curr_ver is not None:
                    if prev_ver is not None and prev_ver != curr_ver:
                        raise ValueError(
                            f"Line {line_no}: previousValidVersion={prev_ver} mismatches active version {curr_ver}"
                        )
                    prev_entry = versions[bk + (curr_ver,)]
                    prev_entry["isCurrent"] = False
                    prev_entry["removalCause"] = "superseded"
                    _finalize_version(prev_entry, t)
                elif prev_ver is not None:
                    raise ValueError(
                        f"Line {line_no}: previousValidVersion={prev_ver} given with no active buffer version"
                    )

                vk = bk + (ver,)
                if vk in versions:
                    raise ValueError(f"Line {line_no}: duplicate buffer version key {vk}")
                entry = {
                    "key": vk,
                    "controller": source,
                    "slotId": slot_id,
                    "channel": ch,
                    "cycleRepetition": cycle_rep,
                    "cycleOffset": cycle_off,
                    "version": ver,
                    "createdTime": t,
                    "isCurrent": True,
                    "openSnapshots": 0,
                    "anyFrameSent": False,
                    "removalCause": None,
                    "outcome": None,
                    "terminalTime": None,
                }
                versions[vk] = entry
                version_order.append(vk)
                buffers[bk] = ver

            elif ev == "bufferInvalidated":
                _int_field(ver_str, "version", line_no)
                prev_ver = _opt_int_field(prev_str, "previousValidVersion", line_no)
                curr_ver = buffers.get(bk)
                if curr_ver is not None:
                    if prev_ver is not None and prev_ver != curr_ver:
                        raise ValueError(
                            f"Line {line_no}: previousValidVersion={prev_ver} mismatches active version {curr_ver}"
                        )
                    prev_entry = versions[bk + (curr_ver,)]
                    prev_entry["isCurrent"] = False
                    prev_entry["removalCause"] = "invalidated"
                    _finalize_version(prev_entry, t)
                elif prev_ver is not None:
                    raise ValueError(
                        f"Line {line_no}: previousValidVersion={prev_ver} given with no active buffer version"
                    )
                buffers[bk] = None

            elif ev == "snapshotSelected":
                ver = _int_field(ver_str, "version", line_no)
                vk = bk + (ver,)
                if vk not in versions:
                    raise ValueError(f"Line {line_no}: snapshotSelected for unknown version {vk}")
                versions[vk]["openSnapshots"] += 1

            elif ev == "snapshotResolved":
                ver = _int_field(ver_str, "version", line_no)
                frame_sent = _int_field(sent_str, "frameSent", line_no)
                if frame_sent not in (0, 1):
                    raise ValueError(f"Line {line_no}: invalid frameSent={frame_sent!r}")
                vk = bk + (ver,)
                if vk not in versions:
                    raise ValueError(f"Line {line_no}: snapshotResolved for unknown version {vk}")
                entry = versions[vk]
                if entry["openSnapshots"] <= 0:
                    raise ValueError(f"Line {line_no}: snapshotResolved without open snapshot for {vk}")
                entry["openSnapshots"] -= 1
                if frame_sent == 1:
                    entry["anyFrameSent"] = True
                _finalize_version(entry, t)

            elif ev == "bufferCleared":
                prev_ver = _int_field(prev_str, "previousValidVersion", line_no)
                curr_ver = buffers.get(bk)
                if curr_ver != prev_ver:
                    raise ValueError(
                        f"Line {line_no}: bufferCleared previousValidVersion={prev_ver} != active {curr_ver}"
                    )
                vk = bk + (prev_ver,)
                entry = versions[vk]
                if reason == "singleShotConsumed":
                    if not entry["anyFrameSent"]:
                        raise ValueError(
                            f"Line {line_no}: singleShotConsumed without prior frameSent == 1 for {vk}"
                        )
                    entry["removalCause"] = "singleShotConsumed"
                elif reason == "lifecycle":
                    entry["removalCause"] = "lifecycle"
                else:
                    raise ValueError(f"Line {line_no}: unknown bufferCleared reason {reason!r}")
                buffers[bk] = None
                entry["isCurrent"] = False
                _finalize_version(entry, t)

            else:
                raise ValueError(f"Line {line_no}: unknown buffer event {ev!r}")

    counts = {
        "sent": 0,
        "supersededWithoutSent": 0,
        "invalidatedWithoutSent": 0,
        "clearedByLifecycleWithoutSent": 0,
        "pending": 0,
    }
    terminal = []
    pending = []

    for vk in version_order:
        entry = versions[vk]
        if entry["outcome"] is None:
            counts["pending"] += 1
            pending.append({
                "controller": entry["controller"],
                "slotId": entry["slotId"],
                "channel": entry["channel"],
                "cycleRepetition": entry["cycleRepetition"],
                "cycleOffset": entry["cycleOffset"],
                "version": entry["version"],
                "isCurrent": entry["isCurrent"],
                "openSnapshots": entry["openSnapshots"],
                "anyFrameSent": entry["anyFrameSent"],
                "createdTime": _dec_str(entry["createdTime"]),
            })
        elif t0 <= entry["terminalTime"] <= t1:
            counts[entry["outcome"]] += 1
            terminal.append({
                "controller": entry["controller"],
                "slotId": entry["slotId"],
                "channel": entry["channel"],
                "cycleRepetition": entry["cycleRepetition"],
                "cycleOffset": entry["cycleOffset"],
                "version": entry["version"],
                "outcome": entry["outcome"],
                "terminalTime": _dec_str(entry["terminalTime"]),
            })

    return {
        "schemaVersion": 1,
        "runId": run_id,
        "configName": manifest.get("configName", ""),
        "T0": _dec_str(t0),
        "T1": _dec_str(t1),
        "counts": counts,
        "writeRejected": {
            "total": write_rejected_total,
            "byReason": write_rejected_by_reason,
        },
        "terminal": terminal,
        "pending": pending,
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--prefix", required=True, type=Path, help="Recorder file prefix path (<dir>/<prefix>)")
    parser.add_argument("--t0", required=True, help="Closed window start time T0 (s)")
    parser.add_argument("--t1", required=True, help="Closed window end time T1 (s)")
    parser.add_argument("--json-out", type=Path, help="Optional path to write JSON summary")
    args = parser.parse_args()

    manifest_path = Path(f"{args.prefix}-manifest.json")
    events_path = Path(f"{args.prefix}-buffer-events.tsv")
    summary = analyze_buffer_run(manifest_path, events_path, args.t0, args.t1)
    output_text = json.dumps(summary, indent=2) + "\n"
    if args.json_out:
        args.json_out.parent.mkdir(parents=True, exist_ok=True)
        args.json_out.write_text(output_text, encoding="utf-8")
    else:
        print(output_text, end="")


if __name__ == "__main__":
    main()
