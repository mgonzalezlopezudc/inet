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
| 6 | The static relay sends count 24 with limit 24 at 0.7 s and 0.8 s. The sink delivers once at the limit. |
| 7 | The nonlocal relay refuses a bundle whose Hop Count is already at its limit. |
| 8 | With Hop Count forwarding disabled, the relay refuses a nonlocal Hop Count bundle. |
| 9 | The static relay advances Age to 499 ms and Hop Count to 24 in one forwarded copy. |
| 10 | The 74 B input fits. The CBOR Hop Count grows by one byte and the UDP convergence layer refuses the resulting 75 B copy. |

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

## Hop Count forwarding controls

```mermaid
sequenceDiagram
    participant S as Raw UDP sender
    participant R as Static relay
    participant D as Registered destination
    S->>R: CRC-32C Hop Count 23, limit 24
    R->>D: Count 24 at the first contact
    Note over D: Deliver at the limit
    R->>D: Count 24 at the second contact
    Note over D: Suppress replay
```

Independent CBOR and CRC-32C vectors check the full wire bytes on each
submission. The first forwarded value grows from one to two CBOR bytes.
The exact output also retains the received block number and flags.
The simultaneous Age case checks that one growing block cannot corrupt
the other. The unit test covers both extension orders. The two admission
refusals leave no forwarding record. The size refusal preserves the
original retained bundle.
[RFC 9171 §4.4.3](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.4.3)

The parent release library, `14fbfc7579`, ran the same fixture with
the current NED declarations. The two-contact and combined Age cases
(6 and 9) had no relay transfer or sink delivery. In case 10 the parent
refused before retaining the bundle. The current relay retains it and
refuses the larger serialized copy at the configured convergence byte
cap. Exhausted-limit and opt-in-disabled refusals (7 and 8) and the
six previous cases passed against both revisions. All eleven cases
passed in current debug and release builds.

The Hop Count wire controls exercise UDP directly. TCPCL uses the
same forwarding preparation path and has separate regression coverage.

## X-25 CRC-16 receive controls

A raw sender offers three independent cases through the same UDP relay
and registered destination. The valid case uses a 16-bit X-25 CRC
for both primary and payload. The relay forwards the bytes intact and
the sink receives the ADU once. One case changes the primary CRC.
Another changes the payload while retaining its original checksum.
Neither corrupt input leaves a forwarding record at the relay.

All fourteen scenarios passed in debug and release. A separate run
linked the same fixture against the parent release library,
`9c935f193e`. Its valid CRC-16 case failed the expected transfer and
delivery count because the relay refused the format before retention.
The existing CRC-32C control and both corrupt-input refusal controls
passed against the parent and updated libraries.

```mermaid
sequenceDiagram
    participant S as Raw UDP sender
    participant R as Static relay
    participant D as Registered destination
    S->>R: Valid CRC-16 data bundle
    R->>D: Identical wire at the contact
    S->>R: Separate controls with one bad CRC
    Note over R: Each control is refused before retention
```

[RFC 9171 §§4.2.1–4.2.2](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.2.1) · [Independent check values](../../../doc/project/evidence/protocol/bpv7/standards.md#independent-wire-vectors).

## Previous Node forwarding controls

```mermaid
sequenceDiagram
    participant S as Raw UDP sender
    participant R as Static relay
    participant D as Registered destination
    S->>R: Whole bundle at 0.2 s
    Note over R: Retain the original bytes until the contact
    R->>D: Updated metadata at 0.7 s
    Note over D: Deliver the original payload once
```

The three forwarding cases compare the exact submitted wire bytes with
independently generated CRC-32C vectors. In case 14, Age and Hop Count
occupy canonical numbers 2 and 3. The relay attaches
`dtn://relay/` as block 4, advances Age to 499 ms and advances Hop Count
to 24. Case 15 replaces an incoming `ipn:23.0` block with the relay EID
using the same block number 5 in two contacts. Both submissions carry
identical bytes and the destination delivers once. Case 16 uses the
default configuration and removes the incoming block before submitting
the original data.
Case 0 in `BundleContacts.test` also enables attachment at the
originating node and compares its unmodified wire.

Cases 17–19 cover a corrupted Previous Node CRC, two Previous Node
blocks with distinct block numbers, and an `ipn` endpoint with a
nonzero service number. All three are refused before retention.
Case 20 accepts the incoming bundle but refuses the grown outgoing
copy at the 74 B convergence cap. The retained original remains
available to the agent.

The parent release library, `54548f1ffd`, ran the same fixture with the
current NED declarations. Case 14 failed the wire comparison because
the parent sent only Age and Hop Count. Cases 15 and 16 recorded no
transfer or delivery because the parent refused Previous Node at
admission. The parent sent the shorter wire in case 20. The unchanged
case 0 and the three malformed controls passed against both revisions.
All 21 wire cases, 14 contact cases and the codec unit fixture passed
with the updated debug and release libraries.

[RFC 9171 §§4.4.1 and 5.4](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.4.1) · [Codec and scope](../../../doc/project/evidence/protocol/bpv7/standards.md#previous-node-profile).
