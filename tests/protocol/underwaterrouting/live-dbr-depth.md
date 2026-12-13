# Live DBR depth input

> **Kind:** report · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [DBR replay fixture](dbr-estimate-replay.md) and [implementation plan](../../../plan/pending/maritime-next-five.md#r2-commit-series)

[LiveDbrDepth.test](LiveDbrDepth.test) drives the production typed input from a
same-node scripted module. The IP data path is the existing private DBR record
on UDP broadcast over acoustic interfaces. Origin 42 sends one-hop records,
relay 43 decides whether to hold and forward, and sink 44 receives. The wire
probe checks the full origin ID, sequence, creation timestamp, payload, depth
and remaining budget. It checks the relay submission and physical departure
independently, and requires one corresponding unique sink receipt 70 ms later.
The experimental wire contract is described in the [DBR model tests](dbr.md).

Before R3d the relay obtains a configured depth or consumes an offline replay
trace. Typed updates and their availability after a restart require live mode.
Each admission pins the depth and its exclusive expiry until the record
completes or is canceled. A live relay with no estimate refuses a new record,
including when the configured static depth would otherwise forward it.

An offer at 930 ms reaches relay 43 at 1 s. With advertised depth 120 m and
pinned depth 90 m, the 30 m progress gives an 800 ms hold. With a 60 m estimate,
the same advertised depth gives a 600 ms hold. The scalar checks identify
refusals and canceled records even when the expected wire set is empty.

```mermaid
sequenceDiagram
    participant P as Scripted producer
    participant S as Origin 42
    participant R as Relay 43
    participant D as Sink 44
    P->>R: Set 90 m at 1 ms
    S->>R: Sequence 7 reaches relay at 1 s
    P->>R: Replace with 60 m at 1.1 s
    S->>R: Sequence 8 reaches relay at 1.1 s
    R->>D: Submit sequence 8 at 1.7 s with 60 m
    R->>D: Submit sequence 7 at 1.8 s with pinned 90 m
```

| Runs | Stimulus and check |
|---|---|
| 0 | Sequence 7 keeps 90 m while sequence 8 admits with 60 m. Sink receives 8 before 7. |
| 1 | A duplicate of 7 advertises 150 m and has a larger budget. The relay advances 7 to 1.7 s using the pinned 90 m and forwards the original budget reduced to zero. |
| 2–4 | Old estimate expires at 1.8 s minus one tick, exactly 1.8 s, or one tick later. The replacement is active throughout. Only the third run permits 7 to depart. |
| 5–6 | A withdrawal and replacement at 1.5 s cancel 7, while a valid replacement on its own preserves 7. In both runs 8 uses the replacement. |
| 7–8 | At 1.8 s the replacement event runs at priority −1 or +2 and the new UDP ingress runs at priority zero. Sequence 7 is canceled in both orders. Sequence 8 admits only when the replacement has committed first. |
| 9–10 | Stop or crash the relay at 1.05 s with 7 pending. A call at 1.1 s occurs while down. After restart at 1.2 s, 8 finds the relay empty. An update at 1.5 s allows 9 to use the 60 m depth. |
| 11–14 | Reject the unbound same-node producer, calls in static and replay modes, and live configuration with a populated replay trace. |
| 15 | Repeat an identical depth update, then attempt an update whose expiry equals now. Sequence 7 still leaves at the original 1.8 s tick with 90 m. |

Use the `UnderwaterForwarding Ethernet PhysicalLayerWiredCommon` profile and
matching NED exclusions. Run from the checkout root with `mode` set to
`debug` or `release`.

```sh
export OMNETPP_NED_PACKAGE_EXCLUSIONS="$(paste -sd ';' .nedexclusions)"
opp_run_protocol_tests --load ./inet.opp -p inet --no-build -m "$mode" \
    -w '^tests/protocol/underwaterrouting$' \
    -f '(^|/)(LiveDbrDepth|Dbr|DbrAdmission|DbrEstimateReplay|Flooding|Vbf|HhVbf)\.test$'
```

The fixture uses seed set zero and nanosecond ticks. The debug and release
runs with OMNeT++ 6.5.0 completed all 15 positive simulations and produced
the expected incompatible trace initialization error. Underwater routing
conditions and depth values are synthetic.
