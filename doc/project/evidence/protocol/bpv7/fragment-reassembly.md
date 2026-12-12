# Bounded local BPv7 fragment reassembly

> **Kind:** report · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [U9](../../../../../plan/pending/u9-delay-tolerant-networking.md)

`BundleProtocolAgent.maxReassemblyBytes` enables local reassembly
for CRC-32C bundles with a nonzero creation timestamp and the payload
as their sole canonical block. The agent groups accepted fragments by
source node and creation timestamp, including the timestamp sequence.
Each group must agree on destination, total ADU length and expiry.
The decoder validates both CRCs and every fragment extent before the
agent allocates reassembly storage. [RFC 9171 §§4.3.1 and 5.9](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.3.1).

The first arrival contributes bytes wherever the ADU has no material
extent. Later fragments contribute only uncovered bytes. Delivery
requires every byte and an active local service, and works even when
the offset-zero fragment arrives last. A compatible complete bundle
can also fill the remaining positions. The agent releases the ADU
buffer after delivery and retains its identity through the exclusive
expiry tick. [RFC 9171 §5.9](https://www.rfc-editor.org/rfc/rfc9171.html#section-5.9).

The configured ADU-byte budget bounds allocated payload storage. A
coverage bitmap accompanies each allocation. `maxReassemblies`
bounds the combined number of active and completed entries. Expiry
releases incomplete entries and tombstones. Lifecycle stop or crash
discards volatile state. This profile covers reassembly at configured
local services.

## Origination and relay

`fragmentPayloadBytes` enables proactive fragmentation of locally
produced remote bundles above that payload size. The source checks the
record, identity and wire-byte budgets for the whole fragment set before
admitting it. The producer receives one result for the original ADU.
Each stored fragment uses the source and creation timestamp plus its
offset and payload length. A relay with `forwardFragments` enabled
validates and stores each fragment independently. Its UDP CLA paces
fragments through regular contacts as separate, unmodified bundles.
The source must choose a payload cap that leaves room for BP, UDP and
IPv4 headers along the configured route. Extension blocks on
fragments and credit transfer over fragments remain outside this
profile. [RFC 9171 §§4.2.7 and 5.8](https://www.rfc-editor.org/rfc/rfc9171.html#section-5.8).

The [two-contact fixture](../../../../../tests/protocol/dtn/BundleContacts.test)
originates three one-byte fragments. It compares each forwarded wire
image with the received bytes and checks a single ADU delivery at
27.001768 s. Two controls exercise atomic refusal at the source's
record limit and an incomplete ADU when only the first fragment fits
the contact.

## Refragmentation at a relay

A relay with `forwardFragments` and `refragmentPayloadBytes` set
can split oversized incoming fragments on admission. It retains
the original source, creation timestamp, destination, lifetime and
total ADU length. Child offsets stay relative to the original ADU.
The store admits the entire replacement set atomically and retains
the parent identity until expiry. An accepted parent replay creates
no additional children.

The [contact fixture](../../../../../tests/protocol/dtn/BundleContacts.test)
sends a five-byte ADU in three parent fragments, replays those
parents in the next contact, and forwards five one-byte children.
The destination delivers once at 29.001768 s. A one-record relay
cannot admit either two-child set and forwards only the final
one-byte parent. The destination keeps that incomplete ADU pending.

The [native fixture](../../../../../tests/protocol/dtn/BundleReassembly.test)
injects independent CBOR and CRC-32C vectors at the bundle ingress.
It sends `CDE` at offset 2 before `ABZ` at offset 0 and expects
`ABCDE`. It also exercises delayed service registration, arrival at
exclusive expiry, inconsistent lengths, invalid extents, conflicting
flags, a bad CRC, replay after release and separate byte and entry
bounds.

## TCP convergence layer

Set `BundleTcpCla.allowBundleFragments` on both peers. Each transfer
carries one complete fragment bundle, potentially over several TCPCL
segments. A final XFER_ACK follows admission to local reassembly or
the relay store. Payload delivery still waits for complete ADU
coverage. A fragment that adds no material gets Completed. An assembly
or store capacity refusal gets No Resources. An invalid or disabled
fragment gets Not Acceptable. The receiver uses the same bounds and
replay state for both UDP and TCPCL input.

The [TCPCL fixture](../../../../../tests/protocol/dtn/BundleTcpSession.test)
exercises a native sender with three stored fragments, a receiver
with insufficient reassembly memory, and a receiver with fragment
support disabled. An independent wire peer sends offsets 2, 2, 4 and 0.
It checks three final acknowledgments and one Completed refusal.
The sink delivers `BCDEF` once. The existing TCPCL transfer MRUs and
session limits apply. TCPCL does not initiate reactive fragmentation.
[RFC 9171 §5.9](https://www.rfc-editor.org/rfc/rfc9171.html#section-5.9) ·
[RFC 9174 §5.2](https://www.rfc-editor.org/rfc/rfc9174.html#section-5.2).
