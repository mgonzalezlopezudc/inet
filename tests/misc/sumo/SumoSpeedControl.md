# Speed requests across SUMO ticks

A test application calls `SumoMobility` directly for the predefined host
bound to `lead`. The real-backend cases load the basic two-car fixture, in
which `lead` normally travels at 15 m/s. The request asks for 14.7 m/s.
The test observes the speed in the snapshots at 200, 300, and 400 ms.
[SumoSpeedControl.test](SumoSpeedControl.test) · [SUMO fixture](../../../showcases/mobility/sumo/basic/cars.sumocfg)

## Live backend cases

The manager publishes each step before it submits requests from strictly
earlier simulation times. A request at exactly the tick time waits for the
following tick. Both TraCI and embedded SUMO must produce these samples.

| Request time | Command submitted after the snapshot at | Speed at 200 ms | Speed at 300 ms | Speed at 400 ms |
| --- | --- | --- | --- | --- |
| No request | — | 15 m/s | 15 m/s | 15 m/s |
| 135 ms | 200 ms | 15 m/s | 14.7 m/s | 14.7 m/s |
| 200 ms | 300 ms | 15 m/s | 15 m/s | 14.7 m/s |

```mermaid
sequenceDiagram
    participant A as Test application
    participant M as Scenario manager
    participant S as SUMO backend
    A->>M: 135 ms — request 14.7 m/s through mobility
    M->>S: 200 ms — advance traffic
    S-->>M: lead at 15 m/s
    M->>M: Publish the 200 ms snapshot
    M->>S: Submit the queued speed request
    M->>S: 300 ms — advance traffic
    S-->>M: lead at 14.7 m/s
```

The live test asserts snapshot speeds and checks the expected position before
the slowdown. The [hazard-warning showcase check](check-followup-showcases.md#hazard-warning)
also inspects the actual command's timing in the trace.

## Scripted session cases

- At 135 ms, queue a speed request followed by a release. The session must
  receive exactly those two commands, in that order, at 200 ms.
- If `lead` arrives at 200 ms, drop its pending request without calling the
  session's speed API.
- Reject a request before the vehicle has a live sample, and reject negative
  and NaN speed targets. The session receives no commands.

- Give two independent applications targets of 7 and 9 m/s alongside the
  original target of 14 m/s. Releasing the first restores 9 m/s. A change
  to 12 m/s takes effect when the other application releases. Duplicate
  requests and withdrawals generate no redundant command.

The suite enumerates seven scenarios for each backend setting. Three scenarios
use the selected live adapter. Four substitute a scripted session to record
the manager's calls. The release assertion checks that the manager passes a
release request to that session. [Run commands](README.md#running-the-checks)
