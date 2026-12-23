# FlexRay TT-D startup

C6 starts a cluster from host commands and wire exchanges. The parent required the test fixture to supply a common epoch. The leader sends a collision avoidance symbol and starts its key-slot frames. A receiver derives its own schedule from the first eligible even/odd startup pair on one channel and checks consistency before sending or delivering ordinary traffic. [PS10 §§7.2.4 and 8.4.2](../../../../inet-standards/flexray-protocol-3.0.1.pdf#page=179)

```mermaid
sequenceDiagram
    participant L as Leading coldstarter
    participant F as Following coldstarter
    participant I as Integrating ECU
    L->>F: Send CAS and a startup frame in cycle 0
    L->>I: Send the same startup identity
    L->>F: Send the corresponding odd frame
    L->>I: Send the corresponding odd frame
    Note over F,I: Confirm local grids and check cycles 2 and 3
    F->>L: Join with key-slot frames in cycles 4 and 5
    Note over L: Enter normal active in cycle 6
    Note over F: Enter normal active in cycle 7
    Note over I: Enter normal active in cycle 8 after two distinct-ID pairs
```

In the simultaneous fixture, both ECUs send CAS before the other symbol arrives. The slot 2 ECU receives the slot 1 header while still resolving collisions and aborts its attempt. It misses the initial even-frame reference. The leader enters COLDSTART_GAP for cycle 5, resumes startup frames in cycle 6 without a new CAS, receives the follower's first key-slot frame in cycle 10 and becomes active before the follower.

| Fixture | Observation |
| --- | --- |
| [Staggered coldstart](FlexRayTtdColdstart.test) | Two coldstart nodes and an ordinary integrator reach normal operation with independent oscillators. The integrator receives an ordinary payload in cycle 8. |
| [Simultaneous attempts](FlexRayTtdSimultaneousColdstart.test) | The follower aborts before its first startup frame. The leader's gap and retry precede the follower's join in cycle 10. |
| [Exhausted attempts](FlexRayTtdColdstartInsufficientPeers.test) | One CAS and ten startup frames span two attempts and a gap. The leader ends in integration listen. After a later wakeup, leading coldstart requires a fresh host command. |
| [Header and CAS abort](FlexRayTtdColdstartAbort.test) | A header with a valid CRC aborts a leading attempt before reaching the truncated payload's end. A valid CAS aborts the next attempt. |
| [Provisional channel](FlexRayTtdStartupChannelSelection.test) | The earlier B prefix selects the grid. A valid A copy cannot rescue it when B truncates before the header. A later complete B copy confirms integration. |
| [Late integration](FlexRayTtdLateIntegration.test) | A/B copies yield one identity. An otherwise valid second identity 282 microticks late misses the 281-microtick startup qualification window. Two subsequent qualifying double cycles establish operation. |
| [Lifecycle](FlexRayTtdLifecycle.test) | The integrator discards a start and shortening while down. Its host configures it on restart and waits for a new startup exchange before receiving payload. |
| [Partially awake ECU](FlexRayTtdPartialWakeup.test) | The third ECU enables A, joins the running cluster and receives slot 3 on A in cycle 8. Its B driver stays silent through a static and dynamic opportunity. After the host enables B, both pending single-shot payloads arrive on B in cycle 9. The original controller attempted the static transmission with B asleep. |
| [Busy single-channel ECUs](FlexRayTtdColdstartBusyChannel.test) | An A-only and a B-only controller start listening at 3 µs. A 500 µs pulse on A and a 600 µs pulse on B pass the 203 µs noise deadline. Each ECU sends CAS when its own bus becomes idle, at 511.35 µs and 611.35 µs respectively. The original A-only controller left listen while its bus was still busy. [PS10 Figure 7-15](../../../../inet-standards/flexray-protocol-3.0.1.pdf#page=185) |
| [Idle B with busy A](FlexRayTtdColdstartOneIdleChannel.test) | A dual-channel controller observes a long pulse on A and an idle B. Both the original and revised controllers send CAS on B at the 203 µs noise deadline. |
| [Peer CAS at the noise deadline](FlexRayTtdColdstartCasAtIdle.test) | A valid CAS begins at 201 µs, while the coldstarter is listening, and spans its 203 µs noise deadline. The original ECU sent its own CAS and aborted at 206.325 µs. Decoding the peer CAS at the end of its low phase restarts the noise timer before idle recognition. The ECU sends CAS at 306.325 µs after a fresh quiet interval. [PS10 Figure 3-13](../../../../inet-standards/flexray-protocol-3.0.1.pdf#page=84) |

The debug protocol suite used seed 0 and `-w '^tests/protocol/flexray$' -f 'FlexRayTtd.*\.test$'`.

## Listen time controls

Tests ending in `LongListen` use a 5 ms cycle with 200000 microticks of 25 ns. Assuming a 300 ppm design maximum, [PS10 Constraint 29](../../../../inet-standards/flexray-protocol-3.0.1.pdf#page=307) gives a rate limit of `ceil(200000 × 2 × 0.0003 × 1.0003) = 121` microticks. [Constraint 37](../../../../inet-standards/flexray-protocol-3.0.1.pdf#page=314) then requires exactly `2 × (200000 + 121) = 400242` microticks, or 10.00605 ms. The design maximum is an assumption. The test sets the rate limit and listen timeout directly.

The shorter fixtures exercise state transitions on accelerated timers. Both busy-channel fixtures isolate the two channels with separate single-channel leaders. This synthetic arrangement cannot establish dual-channel cluster startup conformance. The late-integration boundary fixtures exercise reception on A and B separately.

### Noise control at the listen deadline

[The short pulse](FlexRayTtdColdstartNoiseAtIdleLongListen.test) lasts 1 µs and spans the noise deadline. Idle confirmation releases the expired timer at 20.015225 ms. [The corresponding valid CAS](FlexRayTtdColdstartCasAtIdleLongListen.test) restarts the timer. Both cases reject an earlier CAS. The long-listen integration check also examines the receiver's startup headers before and after the second sender joins.
