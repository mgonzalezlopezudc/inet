# Scheduled UDP forwarding

> **Kind:** procedure · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [BPv7 standards ledger](../../../doc/project/evidence/protocol/bpv7/standards.md), [implementation plan D3](../../../plan/pending/maritime-next-five.md#d3-commit-series)

[BundleScheduledRouting.test](BundleScheduledRouting.test) exercises the opt-in contact-plan policy from producer admission to UDP handoff and consumer delivery. [BundleScheduledTcpConflict.test](BundleScheduledTcpConflict.test) covers the unsupported combination with TCPCL. The planned parent has static, blind and credit-based UDP forwarding. Its contact windows are local, without a prediction through future remote contacts or a per-contact logical byte budget. The scheduled configuration is absent on that parent.

The fixture uses the BPv7 creation timestamp and lifetime for identity and expiry. The test vectors use CRC-32C over each complete block with the CRC field's data bytes zeroed for the calculation. The half-open contact schedule and local service accounting are INET research policy. [RFC 9171 §§4.2.7 and 5.5](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.2.7), [verified CRC erratum](https://www.rfc-editor.org/errata/eid8043).

The fixture uses three nodes, labeled A, B and D, with node IDs `ipn:1.0`, `ipn:2.0` and `ipn:3.0`. D registers service `ipn:3.1`. Every node uses nanosecond simulation ticks and a 1000 ms DTN epoch offset. A 59-byte BPv7 bundle uses 87 bytes of logical contact capacity, including 28 bytes of UDP and IPv4 overhead. At 696 bit/s that takes one second. A 94-byte PPP frame on the 1 Mbit/s physical link takes 752 µs, and propagation takes another millisecond. The forecast and physical link observations therefore use different times.

The production producer path requests a bundle with payload bytes 0 through 15. The first handoff and every copy on the baseline route must match the independent 59-byte vector. The probe checks the handoff's copied contact details, physical PPP frame length and departure time, receiving CLA packet bytes and application delivery. Unexpected extra observations fail, including a handoff after a continuous retention interval has already seen one. For the precise ingress races it injects a packet with the configured peer tuple into the existing UDP convergence-layer callback. The callback still validates the tuple and forwards the packet to the production BPA. Observations from that injection establish callback and BPA behavior. Ordinary transmissions and arrivals between the three nodes use PPP.

```mermaid
sequenceDiagram
    participant A as A / source BPA and CLA
    participant B as B / relay BPA and CLA
    participant D as D / destination BPA
    A->>A: Admit sequence zero at 0 s
    A->>B: UDP submission at 0 s, forecast final arrival at 5 s
    B->>B: Native ingress at 0.001752 s
    B->>D: UDP submission at 3 s, logical completion at 4 s
    D->>D: Deliver the original ADU at 3.001752 s
```

| Runs | Stimulus | Required observation |
|---|---|---|
| 0 | Offer one ADU at zero. A can use B immediately or D at 6 s. | A uses B at zero and B uses D at 3 s. D receives and delivers the correct payload once at 3.001752 s. |
| 1–2 | Admit two identities at zero. A→D closes at 1 s or 1.75 s. | Exactly one handoff succeeds. In run 2 the pace alone would admit a second handoff at 0.25 s. The spent contact cursor prevents it. Both retained copies expire. |
| 3–4 | Stop and start the same CLA or BPA, then admit a fresh identity at 0.501 s. | The original reservation still fills the usable portion of [0,1.75). No additional handoff occurs. |
| 5–6 | Stop and start the same CLA or BPA with a second contact opening at 1 s. | The two-second pace persists across restart. The fresh identity departs at 2 s and arrives 1.752 ms later. |
| 7–8 | Inject a wire from peer E and restart the CLA or BPA. After BPA restart reinject the same wire. | Continuous retention suppresses resubmission across CLA restart. BPA clear permits a fresh handoff at 2 s, and D suppresses the repeated identity. |
| 9 | Retain a bundle with first contact at 1 s. Stop the CLA before it opens and start it at 1.25 s. | Exactly one handoff at 1.25 s. |
| 10–11 | Use a direct peer with 86-byte budget. In run 11 add a later two-hop route with 87-byte peers. | No direct handoff or size refusal. With the alternative A sends to B at 1 s, and D receives through B at 3.001752 s. |
| 12–14 | Inject a new CRC-valid wire with the same identity and a longer lifetime at the original exclusive expiry, before or after the expiry event, and one tick before expiry. | At equality a new record can submit when the pace ends at 2 s. The earlier injection conflicts and cannot alter the retained record. |
| 15–16 | Stop the CLA after one handoff and end respectively one tick before and after the BPA expiry. | The flagged forwarding record exists on the early side and disappears on the late side, even with no CLA restart. |
| 17 | Supply a contact that cannot finish before exclusive expiry. | No handoff. BPA expiry removes the record. |
| 18–22 | Use registered ingress peer E with no plan edge, and offer a Previous Node block, allocator-qualified source, allocator-qualified cross-node report-to, zero creation with an Age block, or an unrepresentable lifetime. | Every datagram passes the tuple gate. No scheduled submission occurs. Previous Node, the allocator-qualified source and zero creation reach the scheduled egress boundary with enough MTU. The cross-node report-to and unrepresentable lifetime fail BPA admission. |
| 23–28 | Enable one incompatible policy on an otherwise scheduled configuration. | The deliberate initialization failures cover both static deletion modes, residence cap, Spray-and-Wait, Previous Node attachment and Hop Count forwarding. |
| 29–32 | Enable fragment forwarding, add refragmentation, configure source fragmentation or set a reassembly budget. | Each configuration fails the scheduled UDP compatibility check. |
| 33–36 | Enable blind replication, static routes, static contacts or plan version 2. | Each configuration fails the scheduled UDP compatibility check. |
| 37–38 | Bind the source as its own peer or omit the required first hop. | Initialization reports an invalid peer or a disagreement between the plan and the peer bindings, respectively. |

Runs 39 and 40 repeat the single handoff from runs 15 and 16. At 0.4 s
the persistent origin BPA stops while the UDP CLA stays up. The BPA keeps
the record and cancels its expiry timer. In this fixture, the BPA finishes
before its CLA and purges any expired records. The CLA then counts the
retained records marked as attempted. A query that hides offline records
would incorrectly return zero in run 39.

| Origin scalar | Run 39 at 1.500999999 s | Run 40 at 1.501000001 s |
|---|---:|---:|
| `agent.storedRecords` | 1 | 0 |
| `agent.expiredOffline` | 0 | 1 |
| `cla.submissionMarkers` | 1 | 0 |

Runs 41 and 42 stop the persistent agent at 0.4 s with one submitted
bundle, a second waiting for UDP pacing and an inbound bundle that expires
at 1.501 s. Both runs end at 3 s with two stored records and one offline
expiry. Run 41 stays offline and retains one submission marker. Run 42
restarts at 1.75 s and sends only the waiting bundle at 2 s, leaving two
markers. The fixture checks the wire bytes and deliveries as well as counts.

Run 43 points the origin agent's `udpClaModule` at the relay's UDP
adapter. The origin adapter still sends incoming bundles to its local
agent. Scheduled routing requires the agent to point back to that same
adapter, so startup must reject the configuration. The full batch has
27 successful runs and 17 expected configuration errors.

The mixed TCPCL fixture initializes TCPCL before both the agent and UDP in one run and after both in the other. Both CLAs point to the same BPA, and the BPA points back to scheduled UDP. Each run must produce the dedicated TCPCL incompatibility diagnostic at initialization. A simulation setup failure with a different diagnostic fails the test. The existing [TCPCL Previous Node fixture](BundleTcpPreviousNode.test) exercises normal behavior without scheduling.

```mermaid
sequenceDiagram
    participant T as TCPCL local initialization
    participant A as BPA configuration
    participant U as UDP CLA parameter
    T->>A: Is scheduled UDP routing configured?
    A->>U: Query configured routing mode
    U-->>A: Scheduled
    A-->>T: Yes
    T->>T: Reject before socket or session setup
```

Select the protocol suite from the checkout root and run each applicable build mode. The primary fixture uses the `BundleProtocolResearch Ppp Queueing` feature closure. Add `BundleTcpcl` for the TCPCL fixture and legacy TCPCL control. Use the actual matching INET library and feature exclusions. The expected-error expansion is 27 successful and 16 diagnostic cases in the primary fixture, and two diagnostic cases in the mixed fixture.

```sh
opp_run_protocol_tests --load ./inet.opp -p inet --no-build -m "$mode" \
    -w '^tests/protocol/dtn$' -f '(^|/)BundleScheduledRouting\.test$'
opp_run_protocol_tests --load ./inet.opp -p inet --no-build -m "$mode" \
    -w '^tests/protocol/dtn$' -f '(^|/)Bundle(ScheduledTcpConflict|TcpPreviousNode)\.test$'
```

The original debug and release builds completed the first 23 positive routing cases, rejected
the 16 invalid configurations and rejected both TCPCL initialization
orders with the required diagnosis. In the full enabled build these cases used
the checkout's NED exclusion list and simulator seed set zero. This also
exercised the extra registered ingress peer without a plan edge. The legacy
debug run passed the contacts, blind replication, credit, format, delivery
report, Hop Count, static deletion, residence and TCPCL Previous Node controls.

These scenarios cover the simulator's configured singleton IPv4/UDP profile and local retention semantics. They leave full SABR route reservation, convergence-layer-confirmed forwarding, and interoperable BPv7 extension handling outside the claim.
