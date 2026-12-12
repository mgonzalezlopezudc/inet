# SPDX-License-Identifier: LGPL-3.0-or-later

"""Bounded reference reassembly and qualification controls for U15-C4."""

import struct
import zlib
from dataclasses import dataclass, field


HEADER = struct.Struct("!I Q I H H I")
VERSION = 1 << 24
SEGMENT_BYTES = 170
MAX_OBJECT_BYTES = 65536


def segment_count(length):
    return (length + SEGMENT_BYTES - 1) // SEGMENT_BYTES


def encode_segments(object_id, data):
    count = segment_count(len(data))
    checksum = zlib.crc32(data)
    return [
        HEADER.pack(VERSION, object_id, len(data), index, count, checksum)
        + data[index * SEGMENT_BYTES:(index + 1) * SEGMENT_BYTES]
        for index in range(count)
    ]


@dataclass
class Object:
    generation: int
    deadline: int
    size: int
    count: int
    checksum: int
    parts: dict = field(default_factory=dict)


class Reassembly:
    """Reference receiver. Inputs are payloads from validated outer observations."""

    def __init__(self, maximum_age, *, active_limit=4, byte_limit=262144, identity_limit=16):
        self.maximum_age = maximum_age
        self.active_limit = active_limit
        self.byte_limit = byte_limit
        self.identity_limit = identity_limit
        self.active = {}
        self.markers = {}
        self.reserved = 0

    def remove(self, key):
        entry = self.active.pop(key)
        self.reserved -= entry.size
        return entry

    def expire(self, now):
        for key in [key for key, entry in self.active.items() if entry.deadline <= now]:
            self.remove(key)
        for key in [key for key, deadline in self.markers.items() if deadline <= now]:
            del self.markers[key]

    def receive(self, origin, generation, wire, now):
        self.expire(now)
        if len(wire) < HEADER.size or not 0 < origin < 2**32 or not 0 <= generation <= now:
            return "malformed"
        version, object_id, size, index, count, checksum = HEADER.unpack_from(wire)
        data = wire[HEADER.size:]
        if (
            version != VERSION or not 0 < size <= MAX_OBJECT_BYTES or count != segment_count(size)
            or index >= count or len(data) != min(SEGMENT_BYTES, size - index * SEGMENT_BYTES)
        ):
            return "malformed"
        deadline = generation + self.maximum_age
        if now >= deadline:
            return "expired"
        key = origin, object_id
        if key in self.markers:
            return "closed identity"
        entry = self.active.get(key)
        if entry is None:
            if (
                len(self.active) >= self.active_limit or self.reserved + size > self.byte_limit
                or len(self.active) + len(self.markers) >= self.identity_limit
            ):
                return "capacity"
            entry = Object(generation, deadline, size, count, checksum)
            self.active[key] = entry
            self.reserved += size
        same_metadata = (generation, size, count, checksum) == (
            entry.generation, entry.size, entry.count, entry.checksum
        )
        if not same_metadata or (index in entry.parts and entry.parts[index] != data):
            self.markers[key] = self.remove(key).deadline
            return "conflict"
        if index in entry.parts:
            return "duplicate"
        entry.parts[index] = data
        if len(entry.parts) != count:
            return "pending"
        self.markers[key] = self.remove(key).deadline
        complete = b"".join(entry.parts[i] for i in range(count))
        return complete if zlib.crc32(complete) == checksum else "checksum"


def main():
    assert encode_segments(7, b"123456789")[0].hex() == (
        "0100000000000000000000070000000900000001cbf43926313233343536373839"
    )
    for size, count, tail in [(170, 1, 170), (171, 2, 1), (65536, 386, 86)]:
        data = bytes((i % 251 for i in range(size)))
        parts = encode_segments(7, data)
        assert len(parts) == count and len(parts[-1]) == HEADER.size + tail
        check = Reassembly(10)
        for part in reversed(parts[1:]):
            assert check.receive(42, 0, part, 1) == "pending"
            assert check.receive(42, 0, part, 2) == "duplicate"
        assert check.receive(42, 0, parts[0], 9) == data
        assert check.receive(42, 0, parts[0], 9) == "closed identity"
        assert check.reserved == 0

    first, last = encode_segments(7, b"x" * 171)
    wrong_tail = last[:-1] + b"y"
    check = Reassembly(10)
    assert check.receive(42, 0, first, 1) == "pending"
    assert check.receive(42, 0, first[:-1], 2) == "malformed"
    assert check.receive(42, 0, first[:-1] + b"y", 2) == "conflict"
    assert check.reserved == 0 and check.receive(42, 0, last, 3) == "closed identity"
    check = Reassembly(10)
    assert check.receive(42, 0, first, 1) == "pending"
    assert check.receive(42, 0, wrong_tail, 2) == "checksum"
    assert check.receive(42, 0, last, 2) == "closed identity"
    check = Reassembly(10)
    assert check.receive(42, 0, first, 1) == "pending"
    assert check.receive(42, 0, first, 9) == "duplicate"
    assert check.receive(42, 0, last, 10) == "expired"
    assert check.reserved == 0
    assert check.receive(42, 10, first, 11) == "pending"

    check = Reassembly(10)
    large = encode_segments(7, bytes(MAX_OBJECT_BYTES))[0]
    for origin in range(1, 5):
        assert check.receive(origin, 0, large, 1) == "pending"
    assert check.reserved == 262144
    assert check.receive(5, 0, first, 1) == "capacity"
    assert check.receive(5, 10, first, 10) == "pending"
    assert check.reserved == 171
    check = Reassembly(10, byte_limit=170)
    assert check.receive(42, 0, first, 1) == "capacity"

    check = Reassembly(10, identity_limit=1)
    assert check.receive(42, 0, first, 1) == "pending"
    assert check.receive(43, 0, first, 1) == "capacity"
    assert check.receive(42, 0, last, 1) == b"x" * 171
    assert check.receive(43, 0, first, 1) == "capacity"
    assert check.receive(43, 10, first, 10) == "pending"
    print("Bulk wire, reorder, duplicate, conflict, checksum, expiry and capacity controls passed")


if __name__ == "__main__":
    main()
