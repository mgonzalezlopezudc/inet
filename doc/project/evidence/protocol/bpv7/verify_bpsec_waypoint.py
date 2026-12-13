#!/usr/bin/env python3
"""Emit BPv7 waypoint controls for the scoped three-node BIB experiment."""

import argparse
from dataclasses import dataclass, replace
import hmac
import json
import subprocess

from verify_bpsec_contexts import primary_and_payload_vectors


PRIMARY = bytes.fromhex("8807040082016a2f2f73696e6b2f6170708201692f2f73656e736f722f820100821907d000199c40")
SOURCE = bytes.fromhex("8201692f2f73656e736f722f")
KEY = bytes(range(48))
SCOPE = b"\x07"


def small_uint(value):
    if not 0 <= value <= 255:
        raise ValueError(f"value outside the fixture's CBOR range: {value}")
    return bytes([value]) if value < 24 else bytes([0x18, value])


def byte_string(value):
    return bytes([0x40 + len(value)]) + value if len(value) < 24 else bytes([0x58, len(value)]) + value


def crc32c(value):
    remainder = 0xFFFFFFFF
    for item in value:
        remainder ^= item
        for _ in range(8):
            remainder = (remainder >> 1) ^ (0x82F63B78 if remainder & 1 else 0)
    return (remainder ^ 0xFFFFFFFF).to_bytes(4, "big")


@dataclass(frozen=True)
class CanonicalBlock:
    type: int
    number: int
    data: bytes
    flags: int = 0

    def header(self):
        return b"".join(small_uint(value) for value in (self.type, self.number, self.flags))

    def encode(self, with_crc):
        if not with_crc:
            return b"\x85" + self.header() + b"\x00" + byte_string(self.data)
        wire = b"\x86" + self.header() + b"\x02" + byte_string(self.data) + b"\x44" + bytes(4)
        return wire[:-4] + crc32c(wire)


def hop_count(count):
    return CanonicalBlock(10, 3, b"\x82" + small_uint(24) + small_uint(count))


def bib(targets, signatures):
    # RFC 9172 §3.6 encodes the ASB as a sequence of its top-level items.
    target_array = bytes([0x80 + len(targets), *targets])
    context = b"\x01\x01" + SOURCE + bytes.fromhex("82820106820307")
    results = bytes([0x80 + len(signatures)]) + b"".join(
        b"\x81\x82\x01" + byte_string(value) for value in signatures
    )
    return CanonicalBlock(11, 2, target_array + context + results)


def integrity_inputs(primary, payload, integrity, hop, targets):
    blocks = {1: payload, 3: hop}
    for number in targets:
        if number == 0:
            yield SCOPE + integrity.header() + primary
        else:
            block = blocks[number]
            yield SCOPE + primary + block.header() + integrity.header() + byte_string(block.data)


def signatures(inputs):
    return tuple(hmac.digest(KEY, value, "sha384") for value in inputs)


def encode(primary, payload, integrity, hop=None, hop_is_target=False):
    blocks = [] if hop is None else [hop.encode(with_crc=not hop_is_target)]
    blocks.extend((integrity.encode(with_crc=True), payload.encode(with_crc=False)))
    return b"\x9f" + primary + b"".join(blocks) + b"\xff"


def verify_controls():
    assert crc32c(b"123456789").hex() == "e3069283"
    payload = CanonicalBlock(1, 1, b"\xaa")
    initial_hop, forwarded_hop = hop_count(23), hop_count(24)
    target_numbers = (0, 1)
    integrity_header = bib(target_numbers, ())
    original_inputs = tuple(integrity_inputs(PRIMARY, payload, integrity_header, initial_hop, target_numbers))
    expected_results = signatures(original_inputs)
    integrity = bib(target_numbers, expected_results)
    # With no hop block this must be the established, independently pinned destination-only vector.
    assert encode(PRIMARY, payload, integrity).hex() == primary_and_payload_vectors()["both"]["wire"]
    before = encode(PRIMARY, payload, integrity, initial_hop)
    after = encode(PRIMARY, payload, integrity, forwarded_hop)
    assert initial_hop.encode(True) != forwarded_hop.encode(True)
    assert len(after) == len(before) + 1
    assert before.replace(initial_hop.encode(True), forwarded_hop.encode(True), 1) == after

    vectors = {}
    cases = (
        ("arrival", PRIMARY, payload, integrity, initial_hop, target_numbers, expected_results, (True, True)),
        ("hop_advanced", PRIMARY, payload, integrity, forwarded_hop, target_numbers, expected_results, (True, True)),
        ("payload_changed", PRIMARY, replace(payload, data=b"\xab"), integrity, forwarded_hop, target_numbers,
         expected_results, (True, False)),
        ("primary_lifetime_changed", PRIMARY[:-1] + b"\x41", payload, integrity, forwarded_hop, target_numbers,
         expected_results, (False, False)),
        ("bib_renumbered", PRIMARY, payload, replace(integrity, number=4), forwarded_hop, target_numbers,
         expected_results, (False, False)),
    )
    hop_targets = (0, 1, 3)
    hop_results = signatures(integrity_inputs(PRIMARY, payload, integrity_header, initial_hop, hop_targets))
    hop_bib = bib(hop_targets, hop_results)
    cases += (
        ("hop_also_protected", PRIMARY, payload, hop_bib, initial_hop, hop_targets, hop_results, (True, True, True)),
        ("protected_hop_advanced", PRIMARY, payload, hop_bib, forwarded_hop, hop_targets, hop_results,
         (True, True, False)),
    )
    for name, primary, current_payload, current_bib, hop, targets, old_results, expected in cases:
        inputs = tuple(integrity_inputs(primary, current_payload, current_bib, hop, targets))
        observed = tuple(
            hmac.compare_digest(new, old)
            for new, old in zip(signatures(inputs), old_results, strict=True)
        )
        assert observed == expected, (name, observed, expected)
        vectors[name] = {
            "wire": encode(primary, current_payload, current_bib, hop, hop_is_target=3 in targets).hex(),
            "targets": targets,
            "inputs": [value.hex() for value in inputs],
            "wire_results": [value.hex() for value in old_results],
            "matches": observed,
        }
    return vectors


def verify_openssl(vectors):
    for name, vector in vectors.items():
        matches = []
        for value, result in zip(vector["inputs"], vector["wire_results"], strict=True):
            output = subprocess.run(
                ["openssl", "dgst", "-sha384", "-mac", "HMAC", "-macopt", f"hexkey:{KEY.hex()}", "-binary"],
                input=bytes.fromhex(value), capture_output=True, check=True,
            ).stdout
            matches.append(output.hex() == result)
        assert tuple(matches) == vector["matches"], (name, matches, vector["matches"])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--vectors", action="store_true", help="emit the inputs and complete bundle wire images")
    parser.add_argument("--openssl", action="store_true", help="independently recalculate every HMAC with OpenSSL")
    args = parser.parse_args()
    vectors = verify_controls()
    if args.openssl:
        verify_openssl(vectors)
    if args.vectors:
        print(json.dumps({"key": KEY.hex(), "cases": vectors}, indent=2))
    else:
        print("Seven BPSec waypoint controls verified")


if __name__ == "__main__":
    main()
