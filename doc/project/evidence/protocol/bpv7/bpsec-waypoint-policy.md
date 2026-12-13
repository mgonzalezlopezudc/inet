# BPSec integrity through a waypoint with Hop Count

> **Kind:** report · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [BPSec context qualification](bpsec-context-qualification.md)

The bounded research case uses a source, a keyless static waypoint, and
a destination security acceptor. The waypoint advances one Hop Count
block outside the end-to-end BIB target set. The destination verifies
the primary and payload results from the source. This separates bundle
forwarding from the security-acceptor role.

## Wire experiment

The ingress image combines the existing test-key HMAC-SHA-384 scope-seven
BIB at block 2 with a CRC-32C Hop Count at block 3. Targets 0 and 1
have CRC type zero. The BIB header is covered by both results. The
waypoint changes the Hop Count from 23 to 24 while retaining the limit
of 24. The encoding grows by one byte and its CRC changes. The primary,
payload, and BIB byte ranges stay identical. HMAC verification at the
destination still succeeds. The destination accepts local delivery at
the limit in the existing Hop Count profile.
[RFC 9171 §4.4.3](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.4.3) · [RFC 9172 §5.1](https://www.rfc-editor.org/rfc/rfc9172.html#section-5.1) · [RFC 9173 §§3.7–3.8](https://www.rfc-editor.org/rfc/rfc9173.html#section-3.7).

| Wire case | Bytes | Primary result | Payload result | Hop Count result |
|---|---:|---|---|---|
| Ingress, count 23 | 207 | Matches | Matches | No target |
| Forwarded, count 24 and updated CRC | 208 | Matches | Matches | No target |
| Forwarded, changed payload | 208 | Matches | Differs | No target |
| Forwarded, changed primary lifetime | 208 | Differs | Differs | No target |
| Forwarded, renumbered BIB with updated CRC | 208 | Differs | Differs | No target |
| Separate vector protecting block 3 as well | 256 | Matches | Matches | Matches |
| Separate vector after advancing protected block 3 | 257 | Matches | Matches | Differs |

The three-target vector uses CRC type zero for its covered Hop Count
block. An end-to-end policy that protects the mutable block cannot
carry its original hop HMAC through this update. The two-target policy
validates the primary and payload. The Hop Count CRC detects corruption
and does not authenticate its contents or its origin.

Run the [wire generator](verify_bpsec_waypoint.py) to compare the
canonical inputs and emit the complete byte images. The destination-only
image without Hop Count matches the pinned vector in the context
verifier. The seven cases passed through Python HMAC and independent
OpenSSL HMAC, including the result mismatch controls.

```sh
python3 doc/project/evidence/protocol/bpv7/verify_bpsec_waypoint.py --openssl
python3 doc/project/evidence/protocol/bpv7/verify_bpsec_waypoint.py --vectors
```

## Codec boundary on the research parent

A direct codec probe against the built debug and release libraries
at `d1ae5aec00` passed three vectors to ordinary decoding and to the
configured destination path. Ordinary decoding returned
`UNSUPPORTED_UNVALIDATED` for all three protected images. The
destination path accepted the pinned destination-only image and
called its verifier twice. It refused both Hop Count images before
calling the verifier. The C++ probe used a counting verifier stub to
locate the refusal. The independent HMAC check above supplies the
cryptographic evidence.
[Codec](../../../../../src/inet/applications/dtn/BundleEncoding.cc#L935) · [Probe command inputs and logs](bpsec-waypoint-policy.md#reproducing-the-codec-probe).

## Candidate policy and native acceptance

- **Admission.** `BundleProtocolAgent` selects the local role using the
  configured source and destination node IDs and the admitted UDP peer
  tuple. `BundleEncoding` owns block grammar, CRC checks, unique block
  numbers and BIB target bindings. The waypoint accepts one CRC-32C
  Hop Count block and one CRC-32C HMAC-SHA-384 BIB with scope seven
  and complete paired results for exactly 0 and 1. Its disposition
  means that structural checks passed. The endpoint names and age
  fields are unverified until destination acceptance.
- **Retention and forwarding.** The BPA retains the original serialized
  image within the existing record and byte bounds. Apply a local
  residence limit and check the advertised lifetime at admission and
  submission. `BundleStore` needs a validated input path because its
  current second decode uses the plain profile. `prepareForwardingData`
  can advance the validated Hop Count range in a copy. Apply the UDP
  cap to the resulting 208-byte image and preserve the original
  207-byte stored image. Retain the BIB without consuming its results.
  Keep the waypoint free of keys and security report generation.
  [Role and operation processing](https://www.rfc-editor.org/rfc/rfc9172.html#section-5.1).
- **Destination.** The acceptor checks its configured source and both
  target results before delivery. Validate the incoming Hop Count
  bound before reconstructing the CRC-protected internal bundle. Only
  the destination removes the BIB after verification in this topology.
  A bad payload can traverse the keyless waypoint and must fail at
  the destination. Security roles and ordinary delivery remain
  separate outcomes.
- **Fixture.** Use explicit contacts in a source–waypoint–destination
  chain and compare accepted and submitted wire by bundle identity.
  Confirm one delivery at the limit and one forward at 208 bytes.
  With the waypoint cap at 207 bytes, expect a local refusal and zero
  submissions. Reject a bad Hop Count CRC or a BIB covering Hop Count
  at the waypoint. Use the modified payload to verify that the
  keyless waypoint submits once and the destination never delivers.
  Run the existing direct protected fixture in both build modes.

This candidate is limited to one static UDP path, known simulation
clocks, and unfragmented whole data. It requires separate policy work
for forwarding with Bundle Age or Previous Node, key-bearing waypoint
verification, status reports, BCB, and other targets.

## Native configuration

Enable `bpsecWaypoint` on a dedicated BPA with the expected source
node and destination service in `bpsecWaypointSource` and
`bpsecWaypointDestination`. Its owning UDP CLA has exactly two peer
tuples and one static route for that destination. The unrouted tuple
is the upstream ingress. Only the routed tuple can carry outgoing
contacts. The waypoint carries no local services, producers, keys,
credit transfers, fragments, Previous Node attachment or reporting.
It validates both block CRCs and the BIB target/result structure before
retention. This structural admission is separate from authentication.

Set `bpsecWaypointMaxResidence` to a positive whole number of
milliseconds. The retained record expires at the earlier of the
advertised expiry and the admission DTN millisecond plus this limit.
The UDP CLA obtains a live forwarding record before preparing each
submission. Preparation uses the existing Hop Count rewrite on a
copy and the CLA applies its byte limit to that serialized result.

At the destination enable `acceptBpsecWaypointHopCount` on the local
BPA with the primary-and-payload integrity provider and the receiving
UDP CLA. Both HMACs must match before delivery. The destination accepts
Hop Count at its limit and removes the Hop Count and BIB when
reconstructing the ordinary local bundle.
The existing protected direct profile is also accepted by this
destination. Both opt-in switches default to false.

The [native UDP fixture](bpsec-waypoint-native.md) passed all nine cases
in debug and release with the OpenSSL provider. The parent release
library `d8d7852282` refused the positive ingress before retention
and passed the disabled-waypoint control. Separate release
initialization probes rejected zero residence, combined waypoint and
destination roles, and an outgoing window on the upstream peer.
All 12 DTN regression fixtures and the 22 direct-protection cases
also passed in each build mode.

### Reproducing the codec probe

Use the `arrival` and `hop_advanced` JSON wire images from
`--vectors` above, plus the `both` image from
`verify_bpsec_contexts.py --two-target-vectors`. Decode each at
DTN time 2001 ms using `BundleEncoding::decode`. Open the same
image at that tick with `BundleEncoding::openProtected` and an
`IBundleSecurity` stub configured for `dtn://sink/`, peer
`dtn://sensor/`, primary integrity enabled, and encryption disabled.
Count calls to `verify` and return true on each call.
Probe outputs and the temporary C++ harness are in
`/opt/workspace-opt/inet-bpsec-waypoint.zkviHW`.
