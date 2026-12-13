#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later

"""Reproduce selected public protection fixtures in RFC 9173 Appendix A."""

import argparse
import hmac
import json


PRIMARY = bytes.fromhex("88070000820282010282028202018202820201820018281a000f4240")
PAYLOAD = bytes.fromhex("526561647920746f2067656e657261746520612033322d62797465207061796c6f6164")
KEY = bytes.fromhex("1a2b" * 8)


def verify_integrity():
    # Appendix A.1 and A.4 use the same 35 B payload with different scope and SHA variants.
    byte_string = b"\x58" + bytes([len(PAYLOAD)]) + PAYLOAD
    expected_a1 = bytes.fromhex(
        "3bdc69b3a34a2b5d3a8554368bd1e808f606219d2a10a846eae3886ae4ecc83c"
        "4ee550fdfb1cc636b904e2f1a73e303dcd4b6ccece003e95e8164dcc89a156e1"
    )
    assert hmac.compare_digest(hmac.digest(KEY, b"\x00" + byte_string, "sha512"), expected_a1)

    fields = [b"\x07", PRIMARY, b"\x01\x01\x00", b"\x0b\x03\x00", byte_string]
    expected_a4 = bytes.fromhex(
        "f75fe4c37f76f046165855bd5ff72fbfd4e3a64b4695c40e2b787da005ae819f"
        "0a2e30a2e8b325527de8aefb52e73d71"
    )
    assert hmac.compare_digest(hmac.digest(KEY, b"".join(fields), "sha384"), expected_a4)
    for index, field in enumerate(fields):
        tampered = fields.copy()
        tampered[index] = field[:-1] + bytes([field[-1] ^ 1])
        assert not hmac.compare_digest(hmac.digest(KEY, b"".join(tampered), "sha384"), expected_a4)
    print("RFC 9173 A.1 and A.4 HMAC results and five protected field mutations verified")


def verify_multiple_targets():
    # Appendix A.3.3 uses scope zero and HMAC-SHA-256 over the primary and Bundle Age blocks.
    primary_input = b"\x00" + PRIMARY
    age_input = bytes([0, 0x43, 0x19]) + (300).to_bytes(2, "big")
    inputs = {0: primary_input, 2: age_input}
    targets = (0, 2)
    results = (
        bytes.fromhex("8e059b8e71f7218264185a666bf3e453076f2b883f4dce9b3cdb6464ed0dcf0f"),
        bytes.fromhex("3ed614c0d97f49b3633627779aa18a338d212bf3c92b97759d9739cd50725596"),
    )

    def matching_results(targets, results, inputs):
        return tuple(
            hmac.compare_digest(hmac.digest(KEY, inputs[target], "sha256"), result)
            for target, result in zip(targets, results, strict=True)
        )

    assert matching_results(targets, results, inputs) == (True, True)
    # Appendix A.3.3 wraps the primary block in a byte string. Erratum 9192 reports the discrepancy.
    wrapped_primary = bytes([0, 0x58, len(PRIMARY)]) + PRIMARY
    published_result = bytes.fromhex("cac6ce8e4c5dae57988b757e49a6dd1431dc04763541b2845098265bc817241b")
    assert hmac.compare_digest(hmac.digest(KEY, wrapped_primary, "sha256"), published_result)
    assert not hmac.compare_digest(hmac.digest(KEY, primary_input, "sha256"), published_result)
    assert matching_results(targets[::-1], results[::-1], inputs) == (True, True)
    assert matching_results(targets[::-1], results, inputs) == (False, False)
    assert matching_results(targets, results[::-1], inputs) == (False, False)
    changed_lifetime = bytes([primary_input[-1] + 1])
    assert matching_results(targets, results, {**inputs, 0: primary_input[:-1] + changed_lifetime}) == (False, True)
    next_age_input = age_input[:-2] + (301).to_bytes(2, "big")
    assert matching_results(targets, results, {**inputs, 2: next_age_input}) == (True, False)
    print("RFC 9173 two-target HMAC results, reported erratum 9192 and independent mutations verified")


def primary_and_payload_vectors():
    """Generate complete wire controls for a bounded destination-only profile."""
    primary = bytes.fromhex("8807040082016a2f2f73696e6b2f6170708201692f2f73656e736f722f820100821907d000199c40")
    security_source = bytes.fromhex("8201692f2f73656e736f722f")
    bib_header = b"\x0b\x02\x00"
    payload_header = b"\x01\x01\x00"
    payload = b"\xaa"
    key = bytes(range(48))
    signatures = (
        bytes.fromhex("7e4bbaab810f2274880ecf347fab954df49eac069df137b6fb553a5ab4c7bb588bfe4f39013b654860b2f1c878baa1d1"),
        bytes.fromhex("e49600e9cc65fc2ab2e36fd32bd5b8adc011d0f6df01c0a311922b3ccb4217885d5849403c4f39c7d6d960b955cb192f"),
    )
    wrapped_primary_signature = bytes.fromhex(
        "82e7596d8637283f4bd73b390d6e088fba7f502992b7e4583a009a5b0b90869618fbcfaafa0950c606a8970b4d82cf77"
    )

    def byte_string(data):
        length = len(data)
        head = bytes([0x40 + length]) if length < 24 else bytes([0x58, length])
        return head + data

    def crc32c(data):
        crc = 0xFFFFFFFF
        for byte in data:
            crc ^= byte
            for _ in range(8):
                crc = (crc >> 1) ^ (0x82F63B78 if crc & 1 else 0)
        return crc ^ 0xFFFFFFFF

    def verify(current_primary, current_payload, targets, results, source, verification_key):
        if source != security_source or sorted(targets) != [0, 1] or len(results) != len(targets):
            return "refuse-policy"
        # Scope seven omits the primary copy and target header when authenticating target zero.
        inputs = (
            b"\x07" + bib_header + current_primary,
            b"\x07" + current_primary + payload_header + bib_header + byte_string(current_payload),
        )
        matching = tuple(
            hmac.compare_digest(hmac.digest(verification_key, inputs[target], "sha384"), result)
            for target, result in zip(targets, results, strict=True)
        )
        return "accept" if all(matching) else "refuse-integrity"

    def encode(current_primary, current_payload, targets, results, source):
        # ASB is a sequence of CBOR items. Both protected targets carry CRC type zero.
        asb = bytes([0x80 + len(targets), *targets, 1, 1]) + source
        asb += bytes.fromhex("82820106820307")
        asb += bytes([0x80 + len(results)])
        asb += b"".join(b"\x81\x82\x01" + byte_string(result) for result in results)
        bib = b"\x86" + bib_header + b"\x02" + byte_string(asb) + b"\x44" + bytes(4)
        bib = bib[:-4] + crc32c(bib).to_bytes(4, "big")
        return b"\x9f" + current_primary + bib + b"\x85" + payload_header + b"\x00" + byte_string(current_payload) + b"\xff"

    assert crc32c(b"123456789") == 0xE3069283
    assert hmac.digest(key, b"\x07" + bib_header + byte_string(primary), "sha384") == wrapped_primary_signature
    controls = {
        "both": ("accept", {}),
        "reordered_pairs": ("accept", {"targets": (1, 0), "results": signatures[::-1]}),
        "swapped_results": ("refuse-integrity", {"results": signatures[::-1]}),
        "changed_lifetime": ("refuse-integrity", {"current_primary": primary[:-1] + b"\x41"}),
        "changed_payload": ("refuse-integrity", {"current_payload": b"\xab"}),
        "bad_second_result": ("refuse-integrity", {"results": (signatures[0], bytes(48))}),
        "missing_primary_target": ("refuse-policy", {"targets": (1,), "results": signatures[1:]}),
        "duplicate_payload_target": ("refuse-policy", {"targets": (1, 1), "results": (signatures[1], signatures[1])}),
        "too_few_results": ("refuse-policy", {"results": signatures[:1]}),
        "unknown_target": ("refuse-policy", {"targets": (0, 3)}),
        "wrong_source": ("refuse-policy", {"source": security_source[:-2] + b"x/"}),
        "wrong_key": ("refuse-integrity", {"verification_key": bytes(48)}),
        "wrapped_primary_result": ("refuse-integrity", {"results": (wrapped_primary_signature, signatures[1])}),
    }
    vectors = {}
    for name, (expected, changes) in controls.items():
        fields = dict(current_primary=primary, current_payload=payload, targets=(0, 1), results=signatures,
                      source=security_source)
        fields.update(changes)
        verification_key = fields.pop("verification_key", key)
        observed = verify(**fields, verification_key=verification_key)
        assert observed == expected, (name, observed, expected)
        vectors[name] = {
            "expected": expected,
            "wire": encode(**fields).hex(),
            "verification_key": verification_key.hex(),
        }
    return vectors


def verify_confidentiality():
    from cryptography.exceptions import InvalidTag
    from cryptography.hazmat.primitives.ciphers.aead import AESGCM

    # RFC 9173 A.3.4 uses AES-128-GCM with scope 0 and a fixed public IV.
    algorithm = AESGCM(bytes.fromhex("71776572747975696f70617364666768"))
    iv = bytes.fromhex("5477656c7665313231323132")
    aad = b"\x00"
    ciphertext_and_tag = bytes.fromhex(
        "3a09c1e63fe23a7f66a59c7303837241e070b02619fc59c5214a22f08cd70795e73e9a"
        "efa4b5ac0108e3816c5606479801bc04"
    )
    assert algorithm.encrypt(iv, PAYLOAD, aad) == ciphertext_and_tag
    assert algorithm.decrypt(iv, ciphertext_and_tag, aad) == PAYLOAD
    bad_tag = ciphertext_and_tag[:-1] + bytes([ciphertext_and_tag[-1] ^ 1])
    for data, associated in ((bad_tag, aad), (ciphertext_and_tag, b"\x01")):
        try:
            algorithm.decrypt(iv, data, associated)
        except InvalidTag:
            continue
        raise AssertionError("AES-GCM accepted modified tag or associated data")
    print("RFC 9173 A.3 AES-GCM result, inverse and authentication failures verified")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--aes", action="store_true", help="also check AES-GCM using cryptography")
    parser.add_argument("--two-target-vectors", action="store_true", help="emit the primary/payload wire controls as JSON")
    args = parser.parse_args()
    if args.two_target_vectors:
        print(json.dumps(primary_and_payload_vectors(), indent=2))
        return
    verify_integrity()
    verify_multiple_targets()
    vectors = primary_and_payload_vectors()
    print(f"Primary/payload BIB wire profile: {len(vectors)} independent policy and integrity controls verified")
    if args.aes:
        verify_confidentiality()


if __name__ == "__main__":
    main()
