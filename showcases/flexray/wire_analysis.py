#!/usr/bin/env python3
"""Offline directed inbound wire utilization analysis from FlexRay wire-events TSV logs."""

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


def _validate_manifest_and_window(manifest, T0, T1):
    if manifest.get("schemaVersion") != 1:
        raise ValueError(f"Unsupported manifest schemaVersion: {manifest.get('schemaVersion')!r}")
    if manifest.get("completed") is not True:
        raise ValueError("Manifest is not marked completed=true")

    t0 = _dec(T0, "T0")
    t1 = _dec(T1, "T1")
    if t0 < Decimal(0) or t0 >= t1:
        raise ValueError(f"Invalid analysis window bounds T0={t0}, T1={t1} (require 0 <= T0 < T1)")

    trace_start = _dec(manifest.get("traceStart"), "traceStart")
    finish_time = _dec(manifest.get("finishTime"), "finishTime")
    if trace_start > t0 or finish_time < t1:
        raise ValueError(f"Trace interval [{trace_start}, {finish_time}] does not cover [{t0}, {t1}]")

    wire_sources = manifest.get("sources", {}).get("wire")
    if not isinstance(wire_sources, list) or not wire_sources:
        raise ValueError("Manifest sources.wire must be a non-empty list")

    interruptions = manifest.get("wireOperationalInterruptions")
    if not isinstance(interruptions, dict):
        raise ValueError("Manifest wireOperationalInterruptions must be a JSON object")

    for phy in wire_sources:
        entries = interruptions.get(phy, [])
        if not isinstance(entries, list):
            raise ValueError(f"Invalid wireOperationalInterruptions entry for {phy!r}")
        for item in entries:
            item_t = _dec(item["time"] if isinstance(item, dict) else item, f"interruption@{phy}")
            if Decimal(0) <= item_t <= t1:
                raise ValueError(f"PHY {phy!r} experienced operational interruption at t={item_t} within [0, {t1}]")

    return list(wire_sources), t0, t1


def analyze_wire_run(manifest_path, events_path, T0, T1) -> dict:
    """Compute per-PHY directed inbound wire occupancy union over half-open [T0, T1)."""
    manifest = json.loads(Path(manifest_path).read_text(encoding="utf-8"))
    wire_sources, t0, t1 = _validate_manifest_and_window(manifest, T0, T1)
    wire_source_set = set(wire_sources)

    expected_header = ["time", "source", "event", "transmissionId", "duration", "isFrame"]
    intervals_by_phy = {phy: [] for phy in wire_sources}
    active_by_key = {}  # (source, tx_id) -> mutable interval record
    prev_time = None

    with Path(events_path).open("r", encoding="utf-8", newline="") as f:
        reader = csv.reader(f, delimiter="\t")
        try:
            header = next(reader)
        except StopIteration as exc:
            raise ValueError(f"Empty wire events TSV: {events_path}") from exc
        if header != expected_header:
            raise ValueError(f"Unexpected TSV header {header!r}, expected {expected_header!r}")

        for line_no, row in enumerate(reader, start=2):
            if len(row) != 6:
                raise ValueError(f"Line {line_no}: expected 6 TSV columns, got {len(row)}")
            t_str, source, ev, tx_str, dur_str, is_frame_str = row
            t = _dec(t_str, f"time@{line_no}")
            if prev_time is not None and t < prev_time:
                raise ValueError(f"Non-monotonic timestamp {t} < {prev_time} at line {line_no}")
            prev_time = t

            if source not in wire_source_set:
                raise ValueError(f"Line {line_no}: PHY {source!r} missing from manifest sources.wire")
            if tx_str == "":
                raise ValueError(f"Line {line_no}: missing transmissionId")
            try:
                tx_id = int(tx_str)
            except ValueError as exc:
                raise ValueError(f"Line {line_no}: invalid transmissionId {tx_str!r}") from exc
            if is_frame_str not in ("0", "1"):
                raise ValueError(f"Line {line_no}: invalid isFrame={is_frame_str!r}")
            is_frame = (is_frame_str == "1")

            key = (source, tx_id)
            if ev == "receptionStarted":
                dur = _dec(dur_str, f"duration@{line_no}")
                if dur < Decimal(0):
                    raise ValueError(f"Line {line_no}: negative duration {dur}")
                rec = {"start": t, "end": t + dur, "isFrame": is_frame}
                active_by_key[key] = rec
                intervals_by_phy[source].append(rec)
            elif ev == "receptionUpdated":
                if key not in active_by_key:
                    raise ValueError(f"Line {line_no}: receptionUpdated for unknown transmissionId {tx_id} on {source!r}")
                rec = active_by_key[key]
                rem = _dec(dur_str, f"remainingDuration@{line_no}")
                s, e = rec["start"], rec["end"]
                new_end = t + rem
                if rem < Decimal(0) or not (s <= t <= e) or new_end > e:
                    raise ValueError(
                        f"Line {line_no}: invalid receptionUpdated (start={s}, oldEnd={e}, u={t}, rem={rem}, newEnd={new_end})"
                    )
                rec["end"] = new_end
            else:
                raise ValueError(f"Line {line_no}: unknown wire event {ev!r}")

    window_dur = t1 - t0
    phys = {}
    for phy in wire_sources:
        clipped = []
        frame_count = 0
        symbol_count = 0
        for rec in intervals_by_phy[phy]:
            cs = max(rec["start"], t0)
            ce = min(rec["end"], t1)
            if cs < ce:
                clipped.append((cs, ce))
                if rec["isFrame"]:
                    frame_count += 1
                else:
                    symbol_count += 1
        clipped.sort(key=lambda item: (item[0], item[1]))
        merged = []
        for cs, ce in clipped:
            if not merged or cs > merged[-1][1]:
                merged.append([cs, ce])
            elif ce > merged[-1][1]:
                merged[-1][1] = ce

        occupied = sum((e - s for s, e in merged), Decimal(0))
        util = occupied / window_dur
        phys[phy] = {
            "utilization": _dec_str(util),
            "utilizationPercent": _dec_str(util * Decimal(100)),
            "occupiedDuration": _dec_str(occupied),
            "intervalCount": len(merged),
            "rawReceptionCount": len(clipped),
            "frameCount": frame_count,
            "symbolCount": symbol_count,
            "mergedIntervals": [[_dec_str(s), _dec_str(e)] for s, e in merged],
        }

    return {
        "schemaVersion": 1,
        "runId": manifest.get("runId", ""),
        "configName": manifest.get("configName", ""),
        "T0": _dec_str(t0),
        "T1": _dec_str(t1),
        "windowDuration": _dec_str(window_dur),
        "phys": phys,
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--prefix", required=True, type=Path, help="Recorder file prefix path (<dir>/<prefix>)")
    parser.add_argument("--t0", required=True, help="Half-open window start time T0 (s)")
    parser.add_argument("--t1", required=True, help="Half-open window end time T1 (s)")
    parser.add_argument("--json-out", type=Path, help="Optional path to write JSON summary")
    args = parser.parse_args()

    manifest_path = Path(f"{args.prefix}-manifest.json")
    events_path = Path(f"{args.prefix}-wire-events.tsv")
    summary = analyze_wire_run(manifest_path, events_path, args.t0, args.t1)
    output_text = json.dumps(summary, indent=2) + "\n"
    if args.json_out:
        args.json_out.parent.mkdir(parents=True, exist_ok=True)
        args.json_out.write_text(output_text, encoding="utf-8")
    else:
        print(output_text, end="")


if __name__ == "__main__":
    main()
