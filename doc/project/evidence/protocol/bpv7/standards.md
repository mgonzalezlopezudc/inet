# Selected BPv7 wire encoding

> **Kind:** reference · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [U9 plan](../../../../../plan/pending/u9-delay-tolerant-networking.md)

The U9-C1 codec implements a restricted wire profile for INET research. The following table distinguishes implemented wire behavior from requirements for a complete bundle protocol agent.

| Requirement | Profile behavior and evidence |
|---|---|
| [RFC 9171 §4.1](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.1) | Mandatory indefinite outer array, primary first, exactly one payload last, unique block numbers and shortest unsigned integers and definite lengths. The decoder consumes the entire input. Inner indefinite arrays in the selected grammar are structurally checked and refused as outside the profile. |
| [§§4.2.1–4.2.2](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.2.1), [§§4.3.1–4.3.2](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.3.1) | The codec emits CRC-32C and accepts X-25 CRC-16 on the primary and payload blocks of plain whole data bundles. Both wire CRCs use network byte order. The calculation keeps the CBOR byte-string head and zeroes only the value bytes, as clarified by [verified erratum 8043](https://errata.rfc-editor.org/id/8043). |
| [§§4.2.3–4.2.4](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.2.3) | Local encoding emits the must-not-fragment bundle flag and zero payload flags. Decoding ignores unrecognized flags for decisions and returns their raw values as metadata. Bundle bit 21 and block bit 7 are unassigned in the [IANA registries](https://www.iana.org/assignments/bundle/bundle.xhtml). Administrative records requesting a reception report receive a malformed disposition. Application acknowledgement requests are recognized and refused by policy. |
| [§4.2.5](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.2.5) | Bounded lowercase ASCII `dtn://node/` source and `dtn://node/service` destination coexist with numeric routable `ipn` endpoints. The report-to address is Null. See the [IPN endpoint profile](#ipn-endpoint-profile). |
| [§§4.2.6–4.2.7](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.2.6), [§5.5](https://www.rfc-editor.org/rfc/rfc9171.html#section-5.5) | Decode checks an accurate nonzero creation time against caller-supplied DTN time. For a zero timestamp it uses the one required Bundle Age block. Age equal to lifetime remains eligible. A later age expires. |
| [§§4.2.8 and 4.3.2](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.3.2) | The opaque ADU uses an untagged definite-length byte string. An indefinite payload string is malformed under §4.3.2. The parser distinguishes a CBOR tag 24 wrapper outside the selected profile from the selected plain encoding. [Reported erratum 8645](https://errata.rfc-editor.org/id/8645) discusses the relationship between the block bytes and their content. |
| [§4.4](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.4) | The bounded profile advances a CRC-32C Bundle Age block at convergence-layer handoff. Opt-in static forwarding advances Hop Count. Static forwarding removes an incoming Previous Node block and may attach the current relay's ID. The reader checks the outer canonical fields and located CRC-32C values for unsupported extension blocks. |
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

## Bundle Age profile

The existing local producer continues to use the configured accurate
clock. An incoming CRC-32C Age block carries one shortest-form CBOR
unsigned value in milliseconds. There can be only one Age block even
when the bundle uses different canonical block numbers. A nonzero
creation time supplies expiry on the configured accurate clock. When
creation is zero the first expired instant is ingress DTN time plus
the remaining lifetime plus one millisecond. Replay within a retained
identity does not refresh expiry. The zero-timestamp profile relies
on the age reported by the configured sender.

The configured UDP convergence layer adds local residence as the
difference of the ingress and handoff DTN millisecond buckets. It
re-encodes and recalculates the Age block CRC before checking the
updated datagram size. The rest of the bundle remains byte-identical.
The model accounts for the residence it knows locally. Remote transit
time is available only through the input age or an accurate creation
timestamp. The [native fixture](../../../../../tests/protocol/dtn/bundle-format.md#bundle-age-forwarding-control)
checks exact relay bytes and independently confirms one sink delivery
through two real wired links. [RFC 9171 §§4.4.2, 5.4 and 5.5](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.4.2)

## Hop Count forwarding profile

The bundle agent's `forwardHopCount` option admits nonlocal, unprotected
whole data bundles with a CRC-32C Hop Count block when the count is
strictly below the limit. Local delivery accepts equality with the
limit regardless of that option. Ineligible bundles are refused before
retention. This profile does not generate a Hop limit exceeded status
report. The option uses configured static forwarding and is incompatible
with blind UDP replication, Spray-and-Wait, and configured protection.

The agent prepares each outgoing copy from the immutable received wire.
It preserves the limit, adds one to the received count, and recalculates
the block CRC-32C. If an Age block is present, the handoff also advances
it by the known residence time. The convergence layer checks the resulting
wire length. Repeated contact submissions derive the same next count
from the original record. The local producer and the store's existing
identity-conflict policy remain outside this extension.

The [UDP protocol fixture](../../../../../tests/protocol/dtn/bundle-format.md#hop-count-forwarding-controls)
checks two transmissions of one retained record, delivery at the limit,
refusal at a nonlocal relay with an exhausted limit, opt-in disabled,
Age coexistence, and refusal when CBOR growth exceeds the permitted wire
length. The codec fixture checks matching output with both block orders.
[RFC 9171 §4.4.3](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.4.3)

All eight native DTN protocol fixtures and the codec and store fixtures
passed in debug and release. A control reused the UDP fixture and
configuration with the pre-change release library. It passed the six
original cases and both remote admission-refusal cases. The library
refused the newly eligible transfers before retention, so the two
relay cases and the rewritten-wire size control failed as expected.

## Previous Node profile

The bounded profile recognizes one CRC-32C type-6 block with a
`dtn` or `ipn` administrative node endpoint on unprotected whole data
bundles. A static relay strips the previous node from each outgoing
copy. With `attachPreviousNode` enabled, it attaches its own node ID
when forwarding a received bundle. Source bundles omit the block.
The source and payload stay byte-identical across forwarding.
[RFC 9171 §§4.4.1 and 5.4](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.4.1).

Replacement reuses the vacated canonical block number. Fresh insertion
chooses the smallest unused number starting at two. Both paths calculate
CRC-32C before applying convergence-layer limits. The relay retains
the received bundle unchanged and applies Previous Node, Age and Hop
Count changes to each outgoing copy using the original block offsets.
The same preparation path serves UDP and TCPCL.

The bounded profile treats an incoming node ID as descriptive metadata.
Static routes remain authoritative. For the same retained bundle
identity, the store compares the validated wire outside the Previous
Node block. The comparison preserves the first retained copy and its
expiry. Differences elsewhere remain conflicts. Protection, blind
replication and credit transfers require separate Previous Node policies.
[Native UDP Previous Node controls](../../../../../tests/protocol/dtn/bundle-format.md#previous-node-forwarding-controls).
[Native TCPCL Previous Node duplicates](../../../../../tests/protocol/dtn/bundle-tcp-previous-node.md).

## Independent wire vectors

The receive-only X-25 CRC-16 control uses the standard reflected CCITT
polynomial with initialization and final XOR of `0xffff`. The golden
primary and payload checksums are `315d` and `e60e` respectively.
They were generated by reflecting the input and result around Python's
`binascii.crc_hqx`, with the two CRC value bytes set to zero.
The same calculation yields `906e` for `123456789`.
The native fixture forwards the valid wire intact and refuses a bad
primary CRC and a damaged payload separately. The existing CRC-32C
producer, fragment, administrative, security and mutable extension
profiles retain their prior acceptance rules.
[UDP wire controls](../../../../../tests/protocol/dtn/bundle-format.md#x-25-crc-16-receive-controls).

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

## Scheduled UDP forwarding

[RFC 9171 §5.4](https://www.rfc-editor.org/rfc/rfc9171.html#section-5.4)
leaves route selection to the implementation. The static graph, estimated
service time, peer filtering and one local attempt are INET research choices.
They imply neither CCSDS SABR conformance nor successful remote receipt.
The [routing cases](../../../../../tests/protocol/dtn/bundle-scheduled-routing.md)
exercise a limited node mapping, including only decimal two-component IPN
addresses in the supported range. [RFC 9758](https://www.rfc-editor.org/rfc/rfc9758.html)
defines broader IPN semantics. Existing encoding, status-report policy and
identity retention remain in force.
