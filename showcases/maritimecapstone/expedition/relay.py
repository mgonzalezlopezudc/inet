"""Contact-driven application records, custody and two-of-three recovery."""
from dataclasses import dataclass, field
import heapq
import sqlite3


def encode(data):
    half = (len(data) + 1) // 2
    left, right = data[:half], data[half:].ljust(half, b"\0")
    return left, right, bytes(a ^ b for a, b in zip(left, right))


def decode(parts, length):
    size = (length + 1) // 2
    if length < 0 or len(parts) < 2 or not set(parts) <= {0, 1, 2} or any(len(v) != size for v in parts.values()):
        raise ValueError("Invalid fragment set")
    pieces = dict(parts)
    if len(parts) == 2:
        first, second = parts.values()
        pieces[3 - sum(parts)] = bytes(a ^ b for a, b in zip(first, second))
    return (pieces[0] + pieces[1])[:length]


@dataclass
class Relay:
    path: str = ":memory:"
    events: list = field(default_factory=list)
    delivered: dict = field(default_factory=dict)
    confirmed: dict = field(default_factory=dict)
    pending: list = field(default_factory=list)

    def __post_init__(self):
        self.db = sqlite3.connect(self.path)
        self.db.execute("""CREATE TABLE IF NOT EXISTS queue
            (id INTEGER PRIMARY KEY AUTOINCREMENT, source INTEGER, class TEXT,
            created INTEGER, expiry INTEGER, retry INTEGER, data BLOB)""")

    def add(self, source, kind, now, data):
        lifetime = {"alarm": 20, "command": 30, "telemetry": 60, "bulk": 180}[kind]
        with self.db:
            row = self.db.execute("INSERT INTO queue VALUES(NULL,?,?,?,?,?,?)",
                                  (source, kind, now, now + lifetime, now, data))
        self.events.append((now, row.lastrowid, "queued", kind))
        return row.lastrowid

    def advance(self, now, paths, reverse=True):
        """Use (delay in ticks, available bytes, packet loss flag) per bearer."""
        with self.db:
            while self.pending and self.pending[0][0] <= now:
                time, key, action, bearer, source, created, expiry = heapq.heappop(self.pending)
                if time >= expiry:
                    continue
                self.events.append((time, key, action, bearer))
                if action == "received":
                    self.delivered.setdefault(key, time)
                    if reverse:
                        heapq.heappush(self.pending, (time + 1, key, "ack", bearer, source, created, expiry))
                else:
                    self.confirmed[source] = max(created, self.confirmed.get(source, -1))
                    self.db.execute("DELETE FROM queue WHERE id=?", (key,))
            for key, in self.db.execute("SELECT id FROM queue WHERE expiry<=?", (now,)):
                self.events.append((now, key, "expired", ""))
            self.db.execute("DELETE FROM queue WHERE expiry<=?", (now,))
            rows = self.db.execute("SELECT * FROM queue WHERE retry<=?", (now,)).fetchall()

            def rank(row):
                key, source, kind, created, expiry, _, data = row
                gain = max(0, created - self.confirmed.get(source, -1))
                if now % 7 == 0:
                    return (0, key)
                return ({"alarm": 0, "command": 1, "telemetry": 2, "bulk": 3}[kind],
                        -gain / max(1, len(data)), expiry, key)

            available = {name: capacity for name, (_, capacity, _) in paths.items()}
            for key, source, kind, created, expiry, _, data in sorted(rows, key=rank):
                copies = 2 if kind == "alarm" else 1
                for name in sorted(paths, key=lambda n: (paths[n][0], -available[n])):
                    delay, _, lost = paths[name]
                    if now + delay >= expiry or available[name] < len(data):
                        continue
                    available[name] -= len(data)
                    self.events.append((now, key, "loss" if lost else "sent", name))
                    if not lost:
                        heapq.heappush(self.pending, (now + delay, key, "received", name, source, created, expiry))
                    self.db.execute("UPDATE queue SET retry=MAX(retry, ?) WHERE id=?", (now + delay + 2, key))
                    copies -= 1
                    if not copies:
                        break
        return len(rows)
