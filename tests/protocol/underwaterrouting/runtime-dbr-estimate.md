# Measured ranges feeding a live DBR relay

> **Kind:** report · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [live DBR depth fixture](live-dbr-depth.md) and [implementation plan](../../../plan/pending/maritime-next-five.md#r2-commit-series)

[RuntimeDbrEstimate.test](RuntimeDbrEstimate.test) composes the sequential
synthetic ranging endpoint, static position estimator and same-node live
depth adapter at relay 43. The ranging medium carries 272 ms request and reply
frames on dedicated radios. A separate acoustic medium carries the UDP
offers from origin 42 and any forwarded records to sink 44. The fixture
checks the notification emitter, increasing revision, committed geometry,
residual and exclusive expiry. Its wire probe checks the forwarding
submission, departure and receipt for every offered identity.

The offline [staggered replay control](dbr-estimate-replay.md) and the
[scripted live control](live-dbr-depth.md) establish the forwarding rules.
The integrated radio exchange supplies live estimates only after four usable
observations. The correct survey puts the relay at 90 m depth. The biased
survey adds 86 m to each surveyed anchor's vertical coordinate and leaves
the physical geometry and clocks fixed. The same ranges then give 4 m depth
with less than 2 µm residual. A 34 m advertised depth makes only the biased
survey eligible to forward.

```mermaid
sequenceDiagram
    participant R as Ranging endpoint
    participant E as Estimator and adapter
    participant B as Relay 43
    participant S as Sink 44
    R->>E: Four completed range replies by 2.561575900 s
    E->>B: Commit 4 m in biased survey
    Note over B: Sequence 10 arrives at 2.700 s, due at 3.500 s
    R->>E: First anchor times out at 3.271575900 s
    E->>B: Withdraw and cancel sequence 10
    R->>E: First anchor recovers at 5.743151800 s
    E->>B: Commit fresh estimate before sequence 9 arrives at 5.900 s
    B->>S: Sequence 9 departs at 6.700 s and arrives at 6.770 s
```

| Runs | Stimulus and check |
|---|---|
| 0–1 | Correct and biased surveys with the first anchor out from 1 to 4 s. Initial fix expires at 5.372000001 s unless withdrawn earlier. The second fix expires at 8.553575901 s. Offers 7 and 8 reach the relay while depth is unavailable. The outage cancels 10 in the biased run and only 9 reaches shore. |
| 2–3 | Stop the ranging producer or estimator at 3 s. No new offer is needed to cancel 10. |
| 4 | Stop the adapter at 3 s. It detaches and withdraws, so 10 is canceled and 8 finds no depth. |
| 5 | Run the linked range acquisition with zero estimator listeners. Query the fit at finish and verify the biased depth. The DBR relay uses static depth. |
| 6–8 | Feed the same final usable set from a bound test producer. At 1.5 s remove anchor a before adding e, add e before removing a, or change both in one group. Only the first order withdraws and permanently cancels 7. All three eventually forward 8 with the resulting fit. |
| 9 | Fit from observations timestamped 900 ms. Their exclusive expiry is exactly 1.8 s. The expiry cancels 7 even with no later offer. |
| 10 | The estimate frame differs from the forwarder's configured frame. Composition is rejected before the first exchange. |
| 11 | Restart the adapter at 3.1 s without an intervening estimator revision. It reads the still-valid fix and forwards 8 at 3.950 s. |
| 12 | Stop the forwarder at 3 s and restart it at 3.1 s. The stop discards 10. The next ingress at 3.150 s precedes any new estimate and is rejected. After another revision, 9 departs at 4.300 s. |
| 13 | Stop the adapter and estimator in that order at the same tick. The pending record is canceled exactly once and the subsequent ingress finds no depth. |
| 14 | Crash the adapter at 1.2 s, refresh the estimator at 1.5 s while the adapter is detached, and restart at 1.7 s. The initial hold is canceled and ingress during the interruption is rejected. Only record 9 departs, at 3.020 s with a 4 m depth, after the original fix's expiry at 2.900000001 s. The refreshed fix expires at 3.500000001 s and record 10 is rejected. |
| 15 | Use the same valid range fits with a water surface of −5 m, below the estimated −4 m position. The adapter rejects the negative depth and no record crosses the relay. |

Enable `RuntimeUnderwaterRanging AcousticThreshold Mobility Queueing Ethernet
PhysicalLayerWiredCommon` and use the matching library and NED exclusions.
Run from the checkout root with `mode` set to `debug` or `release`.

```sh
export OMNETPP_NED_PACKAGE_EXCLUSIONS="$(paste -sd ';' .nedexclusions)"
opp_run_protocol_tests --load ./inet.opp -p inet --no-build -m "$mode" \
    -w '^tests/protocol/underwaterrouting$' -f '(^|/)RuntimeDbrEstimate\.test$'
```

The fixture uses seed set zero and nanosecond ticks in both media. The
debug and release runs with OMNeT++ 6.5.0 completed all 13 positive
simulations and reported the expected mismatched-frame guard. The coordinate
shift is a controlled survey error in a synthetic static geometry.
