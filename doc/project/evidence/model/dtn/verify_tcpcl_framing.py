# SPDX-License-Identifier: LGPL-3.0-or-later

"""Check two extension-free RFC 9174 segments against local BP fixture bytes."""

import argparse
import re
import socket
import ssl
import struct
import time
from contextlib import ExitStack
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


def check_bespoke(messages, acknowledgments, bundle):
    from bespokebpv7 import TCPCLStreamParser
    from bespokebpv7.tcpcl_messages import TCPCLv4XferAck, TCPCLv4XferSegment

    segments = []
    for wire in messages:
        message = TCPCLv4XferSegment()
        message.unpack(wire[1:])
        assert bytes(message) == wire[1:]
        segments.append(message)
    assert [(item.s_flag, item.e_flag, item.transfer_id) for item in segments] == [
        (True, False, 7), (False, True, 7)
    ]
    assert b"".join(item.payload for item in segments) == bundle
    for wire, length in zip(acknowledgments, (20, 59), strict=True):
        message = TCPCLv4XferAck()
        message.unpack(wire[1:])
        assert message.transfer_id == 7 and message.acknowledged_length == length
        assert bytes(message) == wire[1:]
    # This version's outer wrapper expects its own per-message magic and size.
    # The independent check is therefore limited to message bodies.
    assert TCPCLStreamParser().feed(b"".join(messages)) == []
    print("Bespoke BPv7 decoded and re-encoded both segment and ACK bodies")


def receive_exact(stream, expected_bytes, chunk_size):
    remaining = expected_bytes
    while remaining:
        chunk = stream.recv(min(remaining, chunk_size))
        if not chunk:
            raise EOFError(f"TCP closed with {remaining} bytes outstanding")
        remaining -= len(chunk)
        yield chunk


def session_init(keepalive, segment_mru, transfer_mru, node):
    return struct.pack("!BHQQH", 7, keepalive, segment_mru, transfer_mru, len(node)) + node + bytes(4)


def check_loopback(messages, acknowledgments, expected):
    """Exercise the fixture bytes over a real local TCP stream."""
    contact = b"dtn!\x04\x00"

    active_init = session_init(0, 100, 1000, b"ipn:10.0")
    passive_init = session_init(15, 39, 59, b"ipn:11.0")
    with socket.socket() as listener:
        listener.bind(("127.0.0.1", 0))
        listener.listen(1)
        with socket.create_connection(listener.getsockname(), timeout=2) as active:
            passive, _ = listener.accept()
            with passive:
                passive.settimeout(2)
                for sender, receiver in ((active, passive), (passive, active)):
                    sender.sendall(contact)
                    assert b"".join(receive_exact(receiver, 6, 1)) == contact
                active.sendall(active_init)
                passive.sendall(passive_init)
                received_active = b"".join(receive_exact(passive, len(active_init), 2))
                assert received_active == active_init
                received_init = b"".join(receive_exact(active, len(passive_init), 3))
                assert received_init == passive_init
                # The destination's advertised limits govern this direction.
                kind, idle, segment_mru, transfer_mru, node_size = struct.unpack_from("!BHQQH", received_init)
                assert (kind, idle, node_size) == (7, 15, 8)
                assert min(idle, struct.unpack_from("!H", received_active, 1)[0]) == 0
                assert max(len(data) for _, _, data in expected) == segment_mru
                assert sum(len(data) for _, _, data in expected) == transfer_mru
                active.sendall(b"".join(messages))
                actual = receive_exact(passive, sum(map(len, messages)), 7)
                assert decode_fixture_segments(actual) == expected
                passive.sendall(b"".join(acknowledgments))
                assert b"".join(receive_exact(active, 36, 1)) == b"".join(acknowledgments)
                active.sendall(b"\x05\x00\x00")
                assert b"".join(receive_exact(passive, 3, 1)) == b"\x05\x00\x00"
                passive.sendall(b"\x05\x01\x00")
                assert b"".join(receive_exact(active, 3, 1)) == b"\x05\x01\x00"
                active.shutdown(socket.SHUT_WR)
                assert passive.recv(1) == b""
                passive.shutdown(socket.SHUT_WR)
                assert active.recv(1) == b""
    print("TCP loopback contact, session limits, coalesced transfers, ACKs and termination passed")


def append_crc32c(block):
    prefix = block + b"\x44"
    crc = 0xFFFFFFFF
    for octet in prefix + bytes(4):
        crc ^= octet
        for _ in range(8):
            crc = (crc >> 1) ^ (0x82F63B78 if crc & 1 else 0)
    return prefix + struct.pack("!I", crc ^ 0xFFFFFFFF)


def check_hdtn_sink(port, tls_files=None):
    """Drive a local HDTN bpsink with node 11 and an advertised segment MRU below 64 B."""
    creation_ms = time.time_ns() // 1_000_000 - 946_684_800_000
    primary = bytes.fromhex("890704028202820b018202820a01820100821b")
    primary += struct.pack("!Q", creation_ms) + bytes.fromhex("0019ea60")
    payload = bytes.fromhex("86010100025820") + bytes(range(1, 33))
    bundle = b"\x9f" + append_crc32c(primary) + append_crc32c(payload) + b"\xff"

    with ExitStack() as stack:
        conn = stack.enter_context(socket.create_connection(("127.0.0.1", port), timeout=5))

        def exact(length):
            return b"".join(receive_exact(conn, length, 7))

        conn.sendall(b"dtn!\x04" + bytes([tls_files is not None]))
        contact = exact(6)
        assert contact[:5] == b"dtn!\x04" and contact[5] in (0, 1)
        if tls_files is not None:
            assert contact[5] == 1
            ca, cert, key = tls_files
            context = ssl.create_default_context(cafile=ca)
            context.minimum_version = ssl.TLSVersion.TLSv1_3
            context.load_cert_chain(cert, key)
            certificate_requests = []

            def observe_handshake(_, direction, __, kind, message, ___):
                if direction == "read" and kind.name == "HANDSHAKE" and message.name == "CERTIFICATE_REQUEST":
                    certificate_requests.append(message)

            # CPython diagnostic hook. Only message types are observed.
            context._msg_callback = observe_handshake
            conn = stack.enter_context(context.wrap_socket(conn, server_hostname="127.0.0.1"))
            assert conn.version() == "TLSv1.3"
            print(f"TLS 1.3 peer certificate verified for loopback; client certificate requested: {bool(certificate_requests)}")
        conn.sendall(session_init(0, 128, 4096, b"ipn:10.0"))
        message, _, segment_mru, transfer_mru, node_length = struct.unpack("!BHQQH", exact(21))
        node = exact(node_length)
        extensions_length, = struct.unpack("!I", exact(4))
        assert message == 7 and node == b"ipn:11.0" and extensions_length == 0
        assert 0 < segment_mru < len(bundle) and len(bundle) <= transfer_mru

        for offset in range(0, len(bundle), segment_mru):
            segment = bundle[offset:offset + segment_mru]
            flags = (2 if offset == 0 else 0) | (1 if offset + len(segment) == len(bundle) else 0)
            header = struct.pack("!BBQ", 1, flags, 7)
            if flags & 2:
                header += bytes(4)
            conn.sendall(header + struct.pack("!Q", len(segment)) + segment)
            assert exact(18) == struct.pack("!BBQQ", 2, flags, 7, offset + len(segment))
        conn.sendall(b"\x05\x00\x00")
        assert exact(3) == b"\x05\x01\x00"

    print(f"HDTN {node.decode()} accepted {len(bundle)} BP bytes with {segment_mru} B segments")


def check_hdtn_source(port):
    """Receive one BPv7 transfer from the pinned HDTN generator on loopback."""
    import cbor2

    with socket.socket() as listener:
        listener.bind(("127.0.0.1", port))
        listener.listen(1)
        listener.settimeout(8)
        conn, _ = listener.accept()
        with conn:
            conn.settimeout(5)

            def exact(length):
                return b"".join(receive_exact(conn, length, 7))

            assert exact(6) == b"dtn!\x04\x00"
            conn.sendall(b"dtn!\x04\x00")
            message, _, _, _, node_length = struct.unpack("!BHQQH", exact(21))
            node = exact(node_length)
            assert message == 7 and node == b"ipn:10.0" and exact(4) == bytes(4)
            conn.sendall(session_init(0, 32, 4096, b"ipn:11.0"))
            bundle = bytearray()
            segment_lengths = []
            transfer_id = None
            transfer_length = None
            while True:
                kind, flags, identifier = struct.unpack("!BBQ", exact(10))
                assert kind == 1 and flags & ~3 == 0
                if transfer_id is None:
                    assert flags & 2
                    transfer_id = identifier
                    length, = struct.unpack("!I", exact(4))
                    assert length == 13
                    critical, extension, size, transfer_length = struct.unpack("!BHHQ", exact(length))
                    assert (critical, extension, size) == (1, 1, 8)
                    assert 0 < transfer_length <= 4096
                else:
                    assert identifier == transfer_id and not flags & 2
                length, = struct.unpack("!Q", exact(8))
                assert 0 < length <= 32 and len(bundle) + length <= transfer_length
                bundle.extend(exact(length))
                segment_lengths.append(length)
                conn.sendall(struct.pack("!BBQQ", 2, flags, identifier, len(bundle)))
                if flags & 1:
                    break
            assert len(bundle) == transfer_length and len(segment_lengths) >= 2
            decoded = cbor2.loads(bundle)
            assert decoded[0][0] == 7
            assert decoded[0][3:5] == [[2, [11, 1]], [2, [10, 1]]]
            assert decoded[-1][:2] == [1, 1] and len(decoded[-1][4]) == 32
            conn.sendall(b"\x05\x00\x00")
            assert exact(3) == b"\x05\x01\x00"
    print(f"HDTN {node.decode()} sent {len(bundle)} BP bytes with segment lengths {segment_lengths}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--bespoke", action="store_true", help="also check with pinned Bespoke BPv7")
    parser.add_argument("--loopback", action="store_true", help="also exercise the fixture over local TCP")
    parser.add_argument("--hdtn-sink", type=int, metavar="PORT", help="also use a running HDTN bpsink on localhost")
    parser.add_argument("--hdtn-sink-tls", nargs=3, metavar="PEM", help="require TLS for the HDTN sink probe; provide CA, client certificate and client key")
    parser.add_argument("--hdtn-source", type=int, metavar="PORT", help="also listen for HDTN bpgen on localhost")
    args = parser.parse_args()
    if args.hdtn_sink_tls and args.hdtn_sink is None:
        parser.error("--hdtn-sink-tls requires --hdtn-sink")
    test = (ROOT / "tests/unit/BundleEncoding_1.test").read_text(encoding="utf-8")
    bundle = bytes.fromhex(re.search(r'const auto golden = fromHex\("([0-9a-f]+)"', test)[1])
    assert len(bundle) == 59
    first = bytes.fromhex("01020000000000000007000000000000000000000014")
    last = bytes.fromhex("010100000000000000070000000000000027")
    messages = (first + bundle[:20], last + bundle[20:])
    stream = b"".join(messages)
    expected = [(2, 7, bundle[:20]), (1, 7, bundle[20:])]
    for cut in range(len(stream) + 1):
        assert decode_fixture_segments((stream[:cut], stream[cut:])) == expected
    assert decode_fixture_segments(bytes([octet]) for octet in stream) == expected
    acknowledged = 0
    acks = []
    for flags, transfer, payload in expected:
        acknowledged += len(payload)
        acks.append(struct.pack("!BBQQ", 2, flags, transfer, acknowledged))
    assert [ack.hex() for ack in acks] == [
        "020200000000000000070000000000000014", "02010000000000000007000000000000003b"
    ]
    print(f"{len(stream) + 1} two-chunk splits and the octet-at-a-time case passed")
    if args.bespoke:
        check_bespoke(messages, acks, bundle)
    if args.loopback:
        check_loopback(messages, acks, expected)
    if args.hdtn_sink is not None:
        check_hdtn_sink(args.hdtn_sink, args.hdtn_sink_tls)
    if args.hdtn_source is not None:
        check_hdtn_source(args.hdtn_source)


if __name__ == "__main__":
    main()
