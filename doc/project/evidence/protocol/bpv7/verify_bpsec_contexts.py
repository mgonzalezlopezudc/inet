#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later

"""Reproduce the public payload protection fixtures in RFC 9173 Appendix A."""

import argparse
import hmac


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
    args = parser.parse_args()
    verify_integrity()
    if args.aes:
        verify_confidentiality()


if __name__ == "__main__":
    main()
