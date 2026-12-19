"""Reconstruct a joint AIS track from receiver-local deliveries in one INET run."""

import argparse
from collections import defaultdict
from fractions import Fraction
import json
import math

from measurements import POSITION_MESSAGES, associate, read_run, unique_index
from tracking import aggregate_age_metrics, valid_position


def fuse(run, start_s=0, freshness_s=30, initial_error_m=0, speed_bound_mps=0,
         feed_delays_s=None, dropped_feeds=(), dropped_copies=()):
    """Keep the first valid delivery of each distinct transmission and audit copies.

    Time is kept in simulation ticks until reduction. The last fix carries a
    conditional position error bound assuming no subsequent motion information.
    """
    for value in (start_s, freshness_s, initial_error_m, speed_bound_mps):
        if not math.isfinite(value) or value < 0:
            raise ValueError("parameters must be nonnegative and finite")
    ticks = Fraction(10) ** -run.scale
    start = Fraction(str(start_s)) * ticks
    threshold = Fraction(str(freshness_s)) * ticks
    if not run.start <= start < run.end or start.denominator != 1 or threshold.denominator != 1:
        raise ValueError("choose a start within the run and times on its tick grid")
    stations = unique_index(run.records["STATION"], lambda s: s.station, "station")
    sources = unique_index((s for s in stations.values() if s.source), lambda s: s.mmsi, "source MMSI")
    receivers = {s.station: s.path for s in stations.values() if s.receiver}
    if not sources or not receivers:
        raise ValueError("at least one source and one receiver are required")
    feed_delays_s = feed_delays_s or {}
    if set(feed_delays_s) - set(receivers.values()) or set(dropped_feeds) - set(receivers.values()):
        raise ValueError("unknown feed")
    dropped_copies = set(map(tuple, dropped_copies))
    delays = {}
    for name in receivers.values():
        value = feed_delays_s.get(name, 0)
        if not math.isfinite(value) or value < 0:
            raise ValueError("feed delays must be finite and nonnegative")
        delay = Fraction(str(value)) * ticks
        if delay.denominator != 1:
            raise ValueError("feed delay must be on the run tick grid")
        delays[name] = delay.numerator
    transmissions, matches = associate(run)
    if any(len(pair) != 2 or pair[0] not in receivers.values() or
           (run.id, pair[1]) not in transmissions for pair in dropped_copies):
        raise ValueError("unknown feed or transmission in dropped copies")
    copies = defaultdict(list)
    for (run_id, tx, receiver), delivery in matches.items():
        if receiver not in receivers:
            raise ValueError(f"unknown receiver {receiver}")
        if valid_position(delivery):
            name = receivers[receiver]
            arrival = delivery.time + delays[name]
            if name not in dropped_feeds and (name, tx) not in dropped_copies and arrival <= run.end:
                copies[run_id, tx].append(delivery._replace(time=arrival))

    reports = []
    counts = dict.fromkeys(receivers.values(), 0)
    per_ship = defaultdict(list)
    tracks = {}
    newest = {}
    offered = 0
    for key, (tx, admission) in sorted(transmissions.items(), key=lambda item: item[1][0].start):
        if admission.message not in POSITION_MESSAGES:
            continue
        mmsi = admission.mmsi
        if mmsi not in sources or sources[mmsi].station != tx.station:
            raise ValueError("source station does not own the reported MMSI")
        # Include a completely unheard source in the coverage denominator.
        history = per_ship[mmsi]
        if start <= tx.start < run.end:
            offered += 1
        deliveries = sorted(copies[key], key=lambda d: (d.time, d.station))
        if not deliveries:
            continue
        first = deliveries[0]
        if first.time < tx.start or deliveries[-1].time > run.end:
            raise ValueError(f"invalid delivery time for transmission {tx.id}")
        if any((d.latitude, d.longitude, d.speed, d.course) !=
               (first.latitude, first.longitude, first.speed, first.course) for d in deliveries):
            raise ValueError(f"conflicting decoded copies for transmission {tx.id}")
        history.append((first.time, tx.start))
        age_s = float((run.end - tx.start) / ticks)
        if mmsi not in newest or tx.start > newest[mmsi]:
            newest[mmsi] = tx.start
            tracks[mmsi] = dict(latitude_deg=first.latitude / 600000, longitude_deg=first.longitude / 600000,
                                age_s=age_s, error_bound_m=initial_error_m + speed_bound_mps * age_s)
        if start <= tx.start < run.end:
            feeds = [receivers[d.station] for d in deliveries]
            for name in feeds:
                counts[name] += 1
            reports.append(dict(transmission=tx.id, mmsi=mmsi, sent_tick=tx.start,
                                first_tick=first.time, feeds=feeds))
    metrics = aggregate_age_metrics(per_ship.values(), start.numerator, run.end, threshold.numerator)
    return dict(run=run.id, scale=run.scale, offered=offered, unique=len(reports),
                duplicates=sum(counts.values()) - len(reports), per_receiver=counts,
                mean_age_s=float(metrics.mean / ticks) if metrics.mean is not None else None,
                fresh_fraction=float(metrics.freshness) if metrics.freshness is not None else None,
                final_tracks=tracks, reports=reports)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("capture")
    parser.add_argument("--start-s", type=float, default=0)
    parser.add_argument("--freshness-s", type=float, default=30)
    parser.add_argument("--initial-error-m", type=float, required=True)
    parser.add_argument("--speed-bound-mps", type=float, required=True)
    parser.add_argument("--feed-delays", default="{}", help="JSON object mapping receiver paths to delay in seconds")
    parser.add_argument("--drop-feed", action="append", default=[], help="Omit all deliveries from this receiver path")
    parser.add_argument("--drop-copies", default="[]", help="JSON array of [receiver path, transmission ID] pairs")
    args = parser.parse_args()
    result = fuse(read_run(args.capture), args.start_s, args.freshness_s, args.initial_error_m,
                  args.speed_bound_mps, json.loads(args.feed_delays), args.drop_feed,
                  json.loads(args.drop_copies))
    print(json.dumps(result, indent=2, allow_nan=False))


if __name__ == "__main__":
    main()
