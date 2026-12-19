# Live DBR with modeled estimate error and fix outages

[AdaptiveLiveDbr.test](AdaptiveLiveDbr.test) checks the *Ranging and routing*
part of the [Smart Ocean Observatory plan](../../../plan/pending/maritime-observatory.md#scope-and-checks).
The depth-based routing (DBR) relay can hold observations while waiting for
a usable depth estimate, or fix. Once the relay schedules a transmission,
it keeps the fix used for that decision. A new fix can help a waiting
observation, but cannot extend the lifetime of an earlier decision.

## Why a fresh observation was lost

Scenario 22 gives the relay one pending slot. Its estimated error starts at
zero and grows by 1 m per second after each fix. A fix remains usable up to
and including 1 m of error. At 1 s the first fix is 999 ms old, so sequence
7 gets the slot. By 1.1 s the same fix is 1.099 s old. Waiting until the
scheduled transmission at 1.8 s to check the error left that slot occupied
when sequence 8 needed it.

```mermaid
sequenceDiagram
    participant P as Depth producer
    participant S as Origin 42
    participant R as Relay 43
    participant D as Sink 44
    P->>R: 0.001 s · 90 m fix
    S->>R: 1.000 s · sequence 7 arrives
    Note over R: Reserve the slot until 1.800 s
    P->>R: 1.100 s · 60 m fix
    Note over R: Discard 7 and free the slot
    S->>R: 1.100 s · sequence 8 arrives
    R->>D: 1.700 s · forward 8 with the 60 m fix
    Note over D: 1.770 s · receive 8
```

The producer runs before UDP reception at the same tick.
`UnderwaterForwarder::expire()` now checks the error of each pending
record's own fix before a refresh, a new admission or a transmission.
This also lets a repeated copy enter the waiting queue after the original
decision becomes invalid. With both options disabled, a missing fix still
counts as `estimateUnavailable` before the relay checks its forwarding history.

## What the simulations check

The [wire probe](DbrLiveTestSupport.h) sends a UDP broadcast advertising
120 m depth at 930 ms. The record reaches the relay at 1 s. The probe checks
the identity, timestamp, payload, depth and remaining hop budget. It also
checks the exact relay submission and radio departure times and requires
one unique sink receipt 70 ms later. A discard must produce no corresponding
departure or receipt. The pending table and the optional waiting queue each
have one slot.

| Scenario | Stimulus and expected result |
|---|---|
| 16 | Two copies of 7 arrive without a fix. Count one duplicate. A 90 m fix at 1.2 s releases one copy, which leaves at 2 s. |
| 17 | With a zero error limit and positive growth, the 1.2 s fix is usable only at delivery. Discard the pending decision before transmission. |
| 18 | Sequence 8 arrives while 7 fills the waiting queue. Count one `noFixFull` and forward only 7 at 2 s. |
| 19 | The record created at 0.5 s reaches its one-second age limit while waiting. Count one expiry. |
| 20–21 | Stop or crash the relay at 1.05 s. Count one discarded record. Restart at 1.2 s and supply a fix at 1.5 s. The queue stays empty. |
| 22 | Discard 7 when refreshing the fix. Sequence 8 takes the freed slot and leaves at 1.7 s. The `pendingFull` count stays zero. |
| 23–24 | At 1.8 s the fix is exactly one second old or one nanosecond older. Only the first case forwards 7. |
| 25 | Disable both options. Repeat 7 after its original departure and fix expiry. Count one unavailable estimate and zero duplicates. |
| 26 | Repeat 7 at 1.1 s after its first fix exceeds the error limit. Discard the original decision, hold the new copy and forward it at 2 s after the 1.2 s fix. |

## Results and reproduction

Before the correction, the release build produced zero relay departures
in scenarios 22 and 26. Scenario 25 counted one duplicate and zero unavailable
estimates. After the correction, all 11 scenarios passed in both release
and debug. The existing [live depth tests](live-dbr-depth.md) also passed
in both modes, including the expected configuration error.

The checks used isolated `opp_test` builds, seed set 0, a 3.1 s simulation
limit and nanosecond resolution. To repeat the two fixtures from a built
checkout, set `mode` to `release` or `debug` and run the protocol test driver.

```sh
export OMNETPP_NED_PACKAGE_EXCLUSIONS="$(paste -sd ';' .nedexclusions)"
opp_run_protocol_tests --load ./inet.opp -p inet --no-build -m "$mode" \
    -w '^tests/protocol/underwaterrouting$' \
    -f '(^|/)(LiveDbrDepth|AdaptiveLiveDbr)\.test$'
```

The error growth and limits are synthetic sensitivity settings. These tests
do not establish field accuracy or cover position-based VBF and HH-VBF.
