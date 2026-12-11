# SPDX-License-Identifier: LGPL-3.0-or-later

"""Check two extension-free RFC 9174 segments against local BP fixture bytes."""

import re
import struct
from pathlib import Path


ROOT = Path(__file__).resolve().parents[5]


def decode_fixture_segments(chunks):
    """Decode only this experiment's XFER_SEGMENT messages and empty extensions."""
    data = bytearray()
    frames = []
    for chunk in chunks:
        data.extend(chunk)
        while len(data) >= 10:
            message_type, flags, transfer = struct.unpack_from("!BBQ", data)
            assert message_type == 1
            start = flags & 2
            header_bytes = 22 if start else 18
            if len(data) < header_bytes:
                break
            if start:
                assert struct.unpack_from("!I", data, 10)[0] == 0
            payload_bytes = struct.unpack_from("!Q", data, header_bytes - 8)[0]
            frame_bytes = header_bytes + payload_bytes
            if len(data) < frame_bytes:
                break
            frames.append((flags, transfer, bytes(data[header_bytes:frame_bytes])))
            del data[:frame_bytes]
    assert not data, "truncated fixture"
    return frames


def main():
    test = (ROOT / "tests/unit/BundleEncoding_1.test").read_text(encoding="utf-8")
    bundle = bytes.fromhex(re.search(r'const auto golden = fromHex\("([0-9a-f]+)"', test)[1])
    assert len(bundle) == 59
    first = bytes.fromhex("01020000000000000007000000000000000000000014")
    last = bytes.fromhex("010100000000000000070000000000000027")
    stream = first + bundle[:20] + last + bundle[20:]
    expected = [(2, 7, bundle[:20]), (1, 7, bundle[20:])]
    for cut in range(len(stream) + 1):
        assert decode_fixture_segments((stream[:cut], stream[cut:])) == expected
    assert decode_fixture_segments(bytes([octet]) for octet in stream) == expected
    acknowledged = 0
    acks = []
    for flags, transfer, payload in expected:
        acknowledged += len(payload)
        acks.append(struct.pack("!BBQQ", 2, flags, transfer, acknowledged).hex())
    assert acks == ["020200000000000000070000000000000014", "02010000000000000007000000000000003b"]
    print(f"{len(stream) + 1} two-chunk splits and the octet-at-a-time case passed")


if __name__ == "__main__":
    main()
