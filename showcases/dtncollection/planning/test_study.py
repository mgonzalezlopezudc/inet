import sqlite3
import struct
import tempfile
import unittest
from pathlib import Path

from study import decode_batch, encode_batch, fragments, put_records, read_capture, recover, simulate


class StudyTest(unittest.TestCase):
    def test_all_pairs_and_compression(self):
        wires = [b"a" * 75, b"xyz" * 15]
        batch = encode_batch(wires)
        parts = fragments(batch)
        for pair in ((0, 1), (0, 2), (1, 2)):
            self.assertEqual(decode_batch(recover({i: parts[i] for i in pair}, len(batch))), wires)
        self.assertIsNone(recover({0: parts[0]}, len(batch)))
        self.assertLess(len(batch), sum(map(len, wires)))

    def test_persistence_conflict_and_contacts(self):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "store.db"
            wire = struct.pack(">BIQQH", 1, 42, 0, 64_000_000_000, 2) + b"ab"
            with sqlite3.connect(path) as db:
                put_records(db, [(42, 0, 64, wire)], 150)
            with sqlite3.connect(path) as db:
                self.assertEqual(db.execute("SELECT wire FROM observations").fetchone()[0], wire)
                put_records(db, [(42, 0, 64, wire)], 150)
                with self.assertRaises(ValueError):
                    put_records(db, [(42, 0, 64, wire + b"x")], 150)
                fail = simulate(db, 0, "adaptive", 1, 1, 3, 1000, 150, 42, stop_after=1)
                self.assertEqual(fail["delivered"], 0)
                self.assertEqual(fail["transmissions"], 2)

    def test_batch_and_restart(self):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "restart.db"
            records = [(42, i, 64, struct.pack(">BIQQH", 1, 42, i, 64_000_000_000, 1) + b"x") for i in range(3)]
            with sqlite3.connect(path) as db:
                put_records(db, records, 150)
                first = simulate(db, 0, "fixed", 0, 1, 3, 1000, 150, 42, stop_after=1)
                self.assertEqual(first["delivered"], 0)
                self.assertEqual(db.execute("SELECT COUNT(*) FROM pieces").fetchone()[0], 1)
            with sqlite3.connect(path) as db:
                second = simulate(db, 0, "fixed", 0, 1, 3, 1000, 150, 42)
                self.assertEqual(second["delivered"], 3)
                self.assertEqual(len([e for e in second["events"] if e["event"] == "delivered"]), 3)
                again = simulate(db, 0, "fixed", 0, 1, 3, 1000, 150, 42)
                self.assertEqual(again["transmissions"], 0)
                with self.assertRaisesRegex(ValueError, "different simulation parameters"):
                    simulate(db, 1, "fixed", 0, 1, 3, 1000, 150, 42)

    def test_corrupt_fragment_is_rejected(self):
        with sqlite3.connect(":memory:") as db:
            wire = struct.pack(">BIQQH", 1, 42, 0, 0, 1) + b"x"
            put_records(db, [(42, 0, 0, wire)], 500)
            simulate(db, 0, "fixed", 0, 1, 3, 1000, 500, 42, stop_after=1)
            db.execute("UPDATE pieces SET data=?", (b"tamper",))
            with self.assertRaisesRegex(ValueError, "Malformed stored coding piece"):
                simulate(db, 0, "fixed", 0, 1, 3, 1000, 500, 42)

    def test_capture(self):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "trace.csv"
            wire = struct.pack(">BIQQH", 1, 42, 1, 2_000_000_000, 1) + b"x"
            path.write_text("kind,origin,timeSeconds,recordHex,total\nsent,42,2," + wire.hex() + ",\n")
            self.assertEqual(read_capture(path)[0], (42, 1, 2.0, wire))


if __name__ == "__main__":
    unittest.main()
