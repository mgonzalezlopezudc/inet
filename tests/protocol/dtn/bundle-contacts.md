# Configured UDP bundle contacts

The fixture connects three IPv4 hosts by two PPP links. It disables IPv4 forwarding on the middle host. The relay's bundle agent retains the first wire record and its local convergence layer submits that record in a later configured window. The UDP convergence layer makes one local disposition per attempt. Submitting a datagram starts pacing and resolves the attempt for that peer and window. Destination delivery requires a separate application handoff.

```mermaid
sequenceDiagram
  participant A as Sensor
  participant B as Relay
  participant C as Sink
  Note over A: Bundle accepted at 1 s
  A->>B: UDP submission at 5 s
  Note over B: Received at 5.001752 s and stored
  B->>C: UDP submission at 25 s
  Note over C: Local delivery at 25.001752 s
```

Both links have 1 ms propagation delay and a 1 Mbit/s data rate. The 59 B bundle, 28 B of UDP and IPv4 headers and 7 B of modeled PPP framing give 0.752 ms of serialization and 1.752 ms total. The observer reconciles each ingress and egress with the expected event time and verifies the relay preserved the original wire record.

| Case | Expected result |
|---|---|
| 0 | One submission at each of 5 s and 25 s. One sink handoff at 25.001752 s. |
| 1 | With a 15 s lifetime the relay copy expires at 16.001 s. No second submission. |
| 2 | A 60 B bundle fits the CLA's configured path cap. The actual interface can carry 87 B of IPv4, so IPv4 discards the submitted 88 B datagram with DF set. |
| 3 | The 5 s submission arrives after its first window closes at 5.001 s. The relay accepts it and later forwards normally. |
| 4 | Adjacent windows allow submissions at 5 s and 6 s. The relay suppresses the duplicate and forwards a single record. |
| 5 | The oldest record exceeds the 59 B local cap. The refusal yields one refusal marker and no pacing charge. The following record submits at the same tick. |
| 6 | The source has no contact and submits nothing. |
| 7 | A 5.9 s submission holds the shared pacing clock until 6.9 s. The second peer opens at 6 s, but its submission waits until 6.9 s. Its UDP port deliberately has no consumer. |

Configuration lists ordered IPv4 address, port and path MTU triples, per-destination static routes and exact half-open windows in decimal seconds. The configured path MTU is the fixture's declared egress budget. The IPv4 DF bit also protects against fragmentation when the actual route has a smaller MTU. Receiver tuple checks precede BPA parsing. The model supplies local pacing and submission disposition for the research profile. General BPA forwarding and standardized Internet convergence layers are separate work. [RFC 9171 §7](https://www.rfc-editor.org/rfc/rfc9171.html#section-7).
