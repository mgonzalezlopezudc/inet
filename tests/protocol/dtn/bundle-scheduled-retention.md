# Scheduled forwarding retention and expiry

> **Kind:** procedure · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [BPv7 standards ledger](../../../doc/project/evidence/protocol/bpv7/standards.md), [implementation plan D4](../../../plan/pending/maritime-next-five.md#d3-commit-series)

[BundleScheduledRetention.test](BundleScheduledRetention.test) extends the production setup described in [scheduled forwarding](bundle-scheduled-routing.md). The scheduled forwarding policy from D3 is also the test-only change's parent. The existing parent fixture covers on-time forwarding, capacity and lifecycle boundaries. D4 adds a timed witness for disagreement between predicted and actual arrivals, and independent witnesses for expiry reports.

The topology uses A, B and D with identical BP and link parameters except for A→B propagation in run 0. The forecast has zero one-way delay in that run. The actual A→B link has 4.499248 s propagation plus 752 µs serialization. B arrives too late for its planned [3,4) contact. B's recomputation sees a return to A at 5 s, then a later A→D contact. A's retained identity suppresses the returned copy and A makes no second submission. At 12.001 s both retained records expire.

```mermaid
sequenceDiagram
    participant A as A / origin
    participant B as B / relay
    participant D as D / destination
    A->>B: Submit at 0 s, forecast arrival at D at 4 s
    Note over B: Ingress at 4.5 s misses B to D contact
    B->>A: Submit at 5 s, arrival at 5.001752 s
    A->>A: Suppress existing identity
    Note over D: Zero delivery
```

| Run | Stimulus | Required observation |
|---|---|---|
| 0 | Force A→B propagation to miss the usable B→D contact. | A and B make one handoff each. A counts one duplicate, and A and B each expire one retained record. D receives nothing. |
| 1 | Stop A's CLA at 0.1 s. Admit an ADU at 0.2 s, then start the CLA at 5 s. | A submits directly to D at 6 s. D receives and delivers once at 6.001752 s. |
| 2 | Inject a remote subject at B with report-to A and deletion status requested. Configure no timely outbound route for the subject and no return for a report. | B generates a single expiry report and retains it until expiry. A receives no report. |
| 3 | Add the B→A [13,15) contact at 752 bit/s. | B hands off the independently encoded 66-byte report at 13 s. The 101-byte PPP frame arrives at 13.001808 s. A receives one reason-1 indication identifying B as reporter and the original A identity as subject. |
| 4 | Disable B's deletion reports with the same remotely originated subject. | B expires the subject. Neither CLA submits a report and A receives no indication. |

The report is about a bundle admitted at B and absent from A's store. For that setup the fixture injects the subject using A's registered tuple at the CLA callback rather than originating the subject from A's producer. The returned report uses the full UDP and PPP path. The probe reads the passive disposition gate at A, with no registration on the administrative endpoint. The hold through 73 s covers the expiry of a report originated at DTN time 13001 ms with a 60000 ms lifetime and verifies no report loop.

Lifetime expiry and deletion reporting follow the existing BPA processing. An IPN source node ID is valid as the report subject. [RFC 9171 §§5.5 and 6.1.1](https://www.rfc-editor.org/rfc/rfc9171.html#section-6.1.1), [verified status-report erratum](https://www.rfc-editor.org/errata/eid8525).

```mermaid
sequenceDiagram
    participant A as A / passive disposition sink
    participant B as B / retained subject
    B->>B: Subject expires at 12.001 s
    B->>B: Generate reason-1 status report
    alt Return contact configured
        B->>A: Send 66-byte report at 13 s
        A->>A: Validate and indicate one report at 13.001808 s
    else No return
        B->>B: Retain report through its expiry
    end
```

Run the five deterministic scenarios in each matching mode with `BundleProtocolResearch Ppp Queueing` enabled and TCPCL disabled.

```sh
opp_run_protocol_tests --load ./inet.opp -p inet --no-build -m "$mode" \
    -w '^tests/protocol/dtn$' -f '(^|/)BundleScheduledRetention\.test$'
```

All five cases passed in debug and release with the checkout's enabled features and NED
exclusion list. The observed expiry and duplicate counts, the report bytes
and timestamps, and the absence of an additional handoff matched the fixture.

This evidence is limited to continuous local retention, the static plan and configured clock model, and the given link conditions. It makes no claim of global loop freedom or delivery under downstream loss.
