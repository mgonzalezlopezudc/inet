# Selected BPv7 wire encoding

> **Kind:** reference · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [U9 plan](../../../../../plan/pending/u9-delay-tolerant-networking.md)

The U9-C1 codec implements a restricted wire profile for INET research. The following table distinguishes implemented wire behavior from requirements for a complete bundle protocol agent.

| Requirement | Profile behavior and evidence |
|---|---|
| [RFC 9171 §4.1](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.1) | Mandatory indefinite outer array, primary first, exactly one payload last, unique block numbers and shortest unsigned integers and definite lengths. The decoder consumes the entire input. Inner indefinite arrays in the selected grammar are structurally checked and refused as outside the profile. |
| [§§4.2.1–4.2.2](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.2.1), [§§4.3.1–4.3.2](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.3.1) | CRC-32C in network byte order. The CRC calculation keeps the CBOR byte-string head and zeroes only the value bytes, as clarified by [verified erratum 8043](https://errata.rfc-editor.org/id/8043). The primary requires a CRC when no BIB can target it. A CRC-16 value is recognized structurally and remains unvalidated. |
| [§§4.2.3–4.2.4](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.2.3) | Local encoding emits the must-not-fragment bundle flag and zero payload flags. Decoding ignores unrecognized flags for decisions and returns their raw values as metadata. Bundle bit 21 and block bit 7 are unassigned in the [IANA registries](https://www.iana.org/assignments/bundle/bundle.xhtml). Administrative records requesting a reception report receive a malformed disposition. Application acknowledgement requests are recognized and refused by policy. |
| [§4.2.5](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.2.5) | Bounded lowercase ASCII `dtn://node/` source and `dtn://node/service` destination coexist with numeric routable `ipn` endpoints. The report-to address is Null. See the [IPN endpoint profile](#ipn-endpoint-profile). |
| [§§4.2.6–4.2.7](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.2.6), [§5.5](https://www.rfc-editor.org/rfc/rfc9171.html#section-5.5) | Decode checks a nonzero creation time against caller-supplied DTN time in integer milliseconds. Age equal to lifetime is eligible. A later age expires. Reject a future time and an unrepresentable first-expired millisecond. A zero creation time without Bundle Age is malformed. The BPA will own simulation epoch conversion and expiry scheduling. |
| [§§4.2.8 and 4.3.2](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.3.2) | The opaque ADU uses an untagged definite-length byte string. An indefinite payload string is malformed under §4.3.2. The parser distinguishes a CBOR tag 24 wrapper outside the selected profile from the selected plain encoding. [Reported erratum 8645](https://errata.rfc-editor.org/id/8645) discusses the relationship between the block bytes and their content. |
| [§4.4](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.4) | Previous Node, Bundle Age, Hop Count and other extension semantics are deferred. The reader checks the outer canonical fields and any CRC-32C it can locate, then reports extension-bearing input as unsupported and unvalidated. |
| [§§5–8](https://www.rfc-editor.org/rfc/rfc9171.html#section-5) | Registration, forwarding and retention require later work. Full BPv7 processing, fragmentation, BPSec, interoperability and administrative records remain outside C1. [RFC 9713](https://www.rfc-editor.org/rfc/rfc9713.html) updates administrative record registry usage. Verified errata 8525 and 7337 address status reports and Appendix B presentation. |

## IPN endpoint profile

The model accepts routable numeric IPN endpoints and decodes both
definite-length scheme-specific arrays. It emits two elements for the
default allocator and three for a nondefault allocator. Both input forms
normalize to the same endpoint strings before source identity, service,
or route comparisons. The relay preserves the received wire bytes.
Allocator and node fit 32 bits and service fits 64. Null IPN report-to
decodes as `dtn:none`. The current profile refuses Null source and
destination and treats LocalNode addresses received on the wire as
invalid. Textual configuration accepts both numeric spellings for the
default allocator and rejects leading zeroes. The fixtures use one
administrative domain with manually assigned addresses.
[RFC 9758 §§3–6](https://www.rfc-editor.org/rfc/rfc9758.html#section-3)

The [wire control](../../../../../tests/protocol/dtn/bundle-format.md#ipn-endpoint-control)
verifies native UDP forwarding through two links and exact original
bytes at relay departure. The independent unit vectors verify output
for both allocator profiles and rejection of excess range and LocalNode
input.

## Independent wire vectors

Python `cbor2` 6.3.0 with canonical encoding and `google-crc32c` 1.9.1 independently confirmed the golden bundle and flag vectors. These were temporary verification tools. Neither is an INET dependency. This reproduces the 59-byte golden bundle and the two primary flag controls.

```python
import cbor2
import google_crc32c


def block(fields):
    encoded = cbor2.dumps([*fields, bytes(4)], canonical=True)
    return encoded[:-4] + google_crc32c.value(encoded).to_bytes(4, "big")


payload = block([1, 1, 0, 2, b"\xaa"])
for flags in (4, 0x24, 0x4006):
    primary = block([7, flags, 2, [1, "//sink/app"], [1, "//sensor/"], [1, 0], [1000, 0], 2000])
    print((b"\x9f" + primary + payload + b"\xff").hex())
```

In the golden bundle the primary CRC is `c1dee542` and the payload CRC is `6c831d64`. The CRC-32C standard check value for `123456789` is `e3069283`. The native unit test includes the full byte vectors, legal inner indefinite arrays, missing BIB and Bundle Age, exact length bounds, truncation, CRC corruption and lifetime boundaries. [BundleEncoding_1.test](../../../../../tests/unit/BundleEncoding_1.test).
