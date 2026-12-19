# BPSec waypoint over UDP

> **Kind:** report · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** —

A scripted source sends one independently generated protected bundle to
a keyless relay. The relay uses the native bundle agent and UDP CLA.
The registered destination uses the production OpenSSL provider.

```mermaid
sequenceDiagram
    participant S as Scripted UDP source
    participant R as Keyless relay BPA
    participant D as Protected destination
    S->>R: 207 B, Hop Count 23, BIB for primary and payload
    Note over R: Retain the protected wire
    R->>D: 208 B, Hop Count 24, original BIB
    Note over D: Verify both HMACs and deliver aa
```

The source sends at 1.2 s through the first PPP link. The relay contact
opens at 1.5 s. The primary creation time is DTN 2000 ms and lifetime
40,000 ms. Both modeled links have 1 Mbps bitrate and 1 ms propagation
delay. The relay observer checks the entire submitted wire against the
independently generated 208-byte image. The destination checks the ADU,
source creation time, sequence, and delivery count.

| Case | Stimulus | Expected result |
|---|---|---|
| 0 | Enable both waypoint and destination profiles | One 207-byte ingress, one exact 208-byte forwarding submission, one authenticated destination delivery |
| 1 | Limit relay submission to 207 B | Retain the ingress, refuse the grown outgoing image, and submit nothing |
| 2 | Corrupt the Hop Count block | Refuse at the relay with no outgoing submission |
| 3 | Offer the vector whose BIB also targets Hop Count | Refuse at the relay with no outgoing submission |
| 4 | Change the payload while leaving the BIB intact | Submit the changed wire once and refuse it at the security acceptor |
| 5 | Disable the waypoint profile | Refuse the protected ingress and submit nothing |
| 6 | Disable the destination Hop Count profile | Submit the exact protected wire and refuse it at the destination |
| 7 | Set the waypoint's exclusive residence limit to 100 ms | Admit one 207-byte record, expire it before contact, and submit nothing |
| 8 | Send the accepted vector from the configured downstream peer | The waypoint's UDP tuple check refuses it before BPA admission |

All nine scenarios passed in both debug and release builds with seed 0.
The fixture compiled the production `BundleSecurity.cc` into each test
runner and linked OpenSSL `libcrypto`. The two-target BIB and protected
Hop Count wire images were generated independently by the Python and
OpenSSL controls.

The preserved parent release library was run with the same fixture and
current NED declarations. Case 0 failed the forwarding and delivery
oracle because the relay refused the protected bundle before retention.
Case 5 passed. Artifacts are under
`/opt/workspace-opt/inet-bpsec-waypoint-native.pzO8QD`.

[Native fixture](BundleWaypoint.test) · [Independent wire controls](bpsec-waypoint-policy.md#wire-experiment).
