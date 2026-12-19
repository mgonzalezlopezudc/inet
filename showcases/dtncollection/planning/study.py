#!/usr/bin/env python3
"""Explore deadline-aware contact plans using recorded INET observation bytes."""
import argparse
import csv
import hashlib
import json
import math
import sqlite3
import struct
import zlib
from pathlib import Path

HEADER = struct.Struct(">BIQQH")


def read_capture(path):
    records = []
    with open(path, newline="") as stream:
        for row in csv.DictReader(stream):
            if row["kind"] != "sent":
                continue
            wire = bytes.fromhex(row["recordHex"])
            version, source, sequence, ns, length = HEADER.unpack_from(wire)
            if version != 1 or len(wire) != HEADER.size + length:
                raise ValueError("Malformed observation")
            records.append((source, sequence, ns / 1e9, wire))
    if not records or len({(r[0], r[1]) for r in records}) != len(records):
        raise ValueError("Capture requires distinct sent observations")
    return records


def put_records(db, records, lifetime):
    db.execute("CREATE TABLE IF NOT EXISTS observations (source INTEGER, sequence INTEGER, created REAL, deadline REAL, wire BLOB, PRIMARY KEY(source, sequence))")
    db.execute("CREATE TABLE IF NOT EXISTS batches (policy TEXT, batch INTEGER, members TEXT, payload BLOB, deadline REAL, attempts INTEGER, delivered INTEGER, PRIMARY KEY(policy,batch))")
    db.execute("CREATE TABLE IF NOT EXISTS pieces (policy TEXT, batch INTEGER, part INTEGER, data BLOB, PRIMARY KEY(policy,batch,part))")
    db.execute("CREATE TABLE IF NOT EXISTS progress (policy TEXT PRIMARY KEY, next_contact INTEGER)")
    db.execute("CREATE TABLE IF NOT EXISTS configurations (policy TEXT PRIMARY KEY, parameters TEXT)")
    for source, seq, created, wire in records:
        existing = db.execute("SELECT created, deadline, wire FROM observations WHERE source=? AND sequence=?", (source, seq)).fetchone()
        item = (created, created + lifetime, wire)
        if existing and existing != item:
            raise ValueError("Conflicting observation identity")
        db.execute("INSERT OR IGNORE INTO observations VALUES (?,?,?,?,?)", (source, seq, *item))
    db.commit()


def encode_batch(records):
    return zlib.compress(b"".join(struct.pack(">I", len(wire)) + wire for wire in records))


def decode_batch(payload):
    data = zlib.decompress(payload)
    records = []
    while data:
        if len(data) < 4:
            raise ValueError("Truncated batch")
        length = struct.unpack_from(">I", data)[0]
        if length > len(data) - 4:
            raise ValueError("Truncated record")
        records.append(data[4:4+length])
        data = data[4+length:]
    return records


def fragments(data):
    size = (len(data) + 1) // 2
    a = data[:size].ljust(size, b"\0")
    b = data[size:].ljust(size, b"\0")
    return (a, b, bytes(x ^ y for x, y in zip(a, b)))


def recover(pieces, length):
    if len(pieces) < 2:
        return None
    if 0 not in pieces:
        pieces = dict(pieces)
        pieces[0] = bytes(x ^ y for x, y in zip(pieces[1], pieces[2]))
    if 1 not in pieces:
        pieces = dict(pieces)
        pieces[1] = bytes(x ^ y for x, y in zip(pieces[0], pieces[2]))
    return (pieces[0] + pieces[1])[:length]


def draw(seed, contact, slot):
    """A stable opportunity shared by both policies, independent of send count."""
    digest = hashlib.sha256(f"{seed}/{contact}/{slot}".encode()).digest()
    return int.from_bytes(digest[:8], "big") / 2**64


def simulate(db, seed, policy, loss, contact_probability, duration, rate, lifetime, anomaly_source,
             frame_bytes=96, batch_size=3, stop_after=None):
    if not all(math.isfinite(v) for v in (loss, contact_probability, duration, rate)) or not 0 <= loss <= 1 or not 0 <= contact_probability <= 1 or duration <= 0 or rate <= 0:
        raise ValueError("Invalid contact parameters")
    if policy not in ("fixed", "adaptive") or frame_bytes <= 12 or batch_size <= 0:
        raise ValueError("Invalid policy or batch limits")
    settings = json.dumps([seed, loss, contact_probability, duration, rate, lifetime, anomaly_source,
                           frame_bytes, batch_size])
    existing = db.execute("SELECT parameters FROM configurations WHERE policy=?", (policy,)).fetchone()
    if existing and existing[0] != settings:
        raise ValueError("Cannot resume a policy with different simulation parameters")
    db.execute("INSERT OR IGNORE INTO configurations VALUES (?,?)", (policy, settings))
    observations = db.execute("SELECT source, sequence, created, deadline, wire FROM observations").fetchall()
    original = {(r[0], r[1]): r for r in observations}
    # Each opening is an independent Bernoulli event with a known probability.
    contacts = [80, 110, 140, 170, 200]
    sent = 0
    transferred = 0
    eventlog = []
    progress = db.execute("SELECT next_contact FROM progress WHERE policy=?", (policy,)).fetchone()
    begin = progress[0] if progress else 0
    for ci in range(begin, min(len(contacts), stop_after if stop_after is not None else len(contacts))):
        start = contacts[ci]
        if draw(seed, ci, -1) >= contact_probability:
            eventlog.append(dict(time=start, event="missed-contact"))
            db.execute("INSERT OR REPLACE INTO progress VALUES (?,?)", (policy, ci + 1))
            db.commit()
            continue
        batches = db.execute("SELECT batch,members,payload,deadline,attempts,delivered FROM batches WHERE policy=? ORDER BY batch", (policy,)).fetchall()
        assigned = set()
        for batch, members, payload, deadline, attempts, delivered in batches:
            ids = [tuple(x) for x in json.loads(members)]
            if not ids or any(i not in original or i in assigned for i in ids):
                raise ValueError("Malformed stored batch membership")
            assigned.update(ids)
            if decode_batch(payload) != [original[i][4] for i in ids] or deadline != min(original[i][3] for i in ids):
                raise ValueError("Malformed stored batch payload or deadline")
            for part, data in db.execute("SELECT part,data FROM pieces WHERE policy=? AND batch=?", (policy, batch)):
                if part not in (0, 1, 2) or data != fragments(payload)[part]:
                    raise ValueError("Malformed stored coding piece")
        eligible = [r for r in observations if r[2] <= start < r[3] and (r[0], r[1]) not in assigned]
        # Anomaly, urgency and generation time are explicit utility inputs.
        eligible.sort(key=lambda r: (-(r[0] == anomaly_source), r[3] - start, -r[2], r[0], r[1]))
        next_id = max([b[0] for b in batches], default=-1) + 1
        while eligible:
            group = []
            while eligible and len(group) < batch_size:
                candidate = group + [eligible[0]]
                if len(fragments(encode_batch([r[4] for r in candidate]))[0]) + 12 > frame_bytes:
                    if not group:
                        raise ValueError("An observation exceeds frame capacity")
                    break
                group.append(eligible.pop(0))
            members = json.dumps([[r[0], r[1]] for r in group])
            payload = encode_batch([r[4] for r in group])
            deadline = min(r[3] for r in group)
            db.execute("INSERT INTO batches VALUES (?,?,?,?,?,?,0)",
                       (policy, next_id, members, payload, deadline, 0))
            batches.append((next_id, members, payload, deadline, 0, 0))
            next_id += 1
        slot_duration = frame_bytes * 8 / rate
        slots = int(duration / slot_duration)
        slot = 0
        for batch_id, members, batch, deadline, attempts, delivered in batches:
            if delivered or start >= deadline:
                continue
            encoded = fragments(batch)
            parts = dict(db.execute("SELECT part,data FROM pieces WHERE policy=? AND batch=?", (policy, batch_id)))
            budget = 1 if policy == "fixed" else (3 if deadline - start <= 65 else 2)
            for _ in range(budget):
                index = attempts % 3
                length = len(encoded[index]) + 12
                if slot >= slots or start + (slot + 1) * slot_duration >= deadline:
                    break
                attempts += 1
                sent += 1
                transferred += length
                if draw(seed, ci, slot) >= loss:
                    db.execute("INSERT OR IGNORE INTO pieces VALUES (?,?,?,?)", (policy, batch_id, index, encoded[index]))
                    parts[index] = encoded[index]
                slot += 1
                restored = recover(parts, len(batch))
                if restored is not None:
                    ids = [tuple(x) for x in json.loads(members)]
                    if decode_batch(restored) != [original[i][4] for i in ids]:
                        raise ValueError("Recovered bytes differ from original")
                    db.execute("UPDATE batches SET delivered=1 WHERE policy=? AND batch=?", (policy, batch_id))
                    for source, seq in ids:
                        eventlog.append(dict(time=start + slot * slot_duration, event="delivered", source=source, sequence=seq))
                    break
            db.execute("UPDATE batches SET attempts=? WHERE policy=? AND batch=?", (attempts, policy, batch_id))
        db.execute("INSERT OR REPLACE INTO progress VALUES (?,?)", (policy, ci + 1))
        db.commit()
    delivered = sum(len(json.loads(x[0])) for x in db.execute("SELECT members FROM batches WHERE policy=? AND delivered=1", (policy,)))
    return dict(policy=policy, seed=seed, offered=len(observations), delivered=delivered,
                transmissions=sent, bytes=transferred, remaining=len(observations)-delivered,
                events=eventlog)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("capture", type=Path)
    parser.add_argument("--db", type=Path, required=True)
    parser.add_argument("--seed", type=int, default=0)
    parser.add_argument("--loss", type=float, default=.2)
    parser.add_argument("--contact-probability", type=float, default=.8)
    parser.add_argument("--duration", type=float, default=3)
    parser.add_argument("--rate", type=float, default=1000)
    parser.add_argument("--lifetime", type=float, default=150)
    parser.add_argument("--anomaly-source", type=int, default=42)
    parser.add_argument("--frame-bytes", type=int, default=96)
    parser.add_argument("--batch-size", type=int, default=3)
    parser.add_argument("--stop-after", type=int, help="Stop after this many contact opportunities, then resume with the same database")
    args = parser.parse_args()
    if not math.isfinite(args.lifetime) or args.lifetime <= 0:
        parser.error("lifetime must be finite and positive")
    records = read_capture(args.capture)
    with sqlite3.connect(args.db) as db:
        put_records(db, records, args.lifetime)
    # Reopen the database to exercise persistence across process restarts.
    with sqlite3.connect(args.db) as db:
        print(json.dumps([simulate(db, args.seed, p, args.loss, args.contact_probability,
                                   args.duration, args.rate, args.lifetime, args.anomaly_source,
                                   args.frame_bytes, args.batch_size, args.stop_after)
                          for p in ("fixed", "adaptive")], indent=2))


if __name__ == "__main__":
    main()
