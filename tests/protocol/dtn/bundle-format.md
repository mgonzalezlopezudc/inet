# Selected BPv7 wire format over UDP

A raw UDP peer injects independent vectors into the deployed relay CLA. The relay admits the peer by IPv4 source address and bound UDP port, checks the datagram size and then hands the complete payload to the BPA. A later contact carries the sole accepted wire record to the sink. The observer compares the complete relay departure bytes and validates the sink's ADU and bundle identity.

| Case | Expected result |
|---|---|
| 0 | The exact golden vector delivers. The BPA rejects five controls covering corrupted CRC, zero creation without age, a missing primary CRC and BIB, an indefinite payload string and a bundle carrying an unsupported extension. |
| 1 | The 64 B vector arrives from the raw peer after its 0.2 s submission. The relay submits the exact same bytes at 0.7 s, including the unassigned bundle and payload flag bits. |
| 2 | The first copy arrives from an unconfigured source port. The CLA refuses it, then passes the authorized copy and the sink delivers once. |
| 3 | A well-formed 65 B bundle exceeds the receiving CLA's 64 B limit. The following 64 B vector fits and delivers. |
| 4 | Equivalent IPN encodings resolve to the intended endpoints. The relay preserves the input bytes. |
| 5 | A bundle with zero creation time and age zero arrives at 0.201832 s. At 0.7 s the relay forwards once with age 499 ms and the independently calculated CRC. The sink delivers the original ADU once. |

The test exercises the restricted wire profile over the real UDP, IPv4 and PPP paths. The selected encodings, registry scope, independent vectors and deferred BP requirements are recorded in the protocol evidence. [BPv7 format mapping](../../../doc/project/evidence/protocol/bpv7/standards.md).

## IPN endpoint control

`BundleFormat.test` also sends an independently encoded bundle with a
packed nondefault allocator destination, a three-element default
allocator source, and an IPN Null report-to endpoint. The actual UDP
convergence layer routes it to the configured station and preserves
the original bytes. The local service receives one record with the
normalized endpoint strings. The unit test separately checks default
allocator output, three-element output, both input forms, strict
numeric limits and refusal of a LocalNode endpoint received on the wire.
[RFC 9758 §§5–6](https://www.rfc-editor.org/rfc/rfc9758.html#section-5)

## Bundle Age forwarding control

The age-bearing fixture changes only the Age block. The independent
vector accounts for growth of the encoded unsigned value and the
block's CRC-32C. The native codec also checks the exact expiry boundary,
repeated Age blocks with distinct block numbers, and preservation of
the effective expiry when an equal residence interval advances the
wire age and the reference clock.
[RFC 9171 §§4.4.2 and 5.4](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.4.2)
