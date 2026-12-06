# Traffic tick synchronization

A scripted SUMO session supplies one observation every 100 ms to the
production `SumoScenarioManager`. A probe reads the manager's committed
snapshot in ordinary OMNeT++ events. This isolates event ordering and snapshot
validation from the behavior of a live SUMO backend.
[SumoSynchronization.test](SumoSynchronization.test)

## Normal run

The 100 ms snapshot is empty. The car departs and first appears at 200 ms,
then arrives at 300 ms. The probe at 199 ms still sees the 100 ms snapshot.
The manager's traffic event runs before the probe at 200 ms, so both the
200 ms and 201 ms probes see the newly departed car.

```mermaid
sequenceDiagram
    participant M as Scenario manager
    participant P as Snapshot probe
    M->>M: 100 ms — publish empty snapshot
    P->>M: 199 ms — read the 100 ms snapshot
    M->>M: 200 ms — publish car and departure
    P->>M: 200 and 201 ms — read the 200 ms snapshot
    M->>M: 300 ms — publish arrival and empty vehicle set
    P->>M: 300 ms — read the arrival
    M->>M: 400 ms — commit the tick at the run limit
```

At finish, the snapshot time must equal the 400 ms limit and its vehicle,
departure, and arrival lists must all be empty.

## Rejected runs

| Stimulus | Expected last committed snapshot |
| --- | --- |
| Nonzero start time, zero step length, or a step length that cannot be represented | Initial empty snapshot at time zero. |
| At 200 ms, report the wrong time, a teleport, a sample with a NaN coordinate, or a backend exception | Empty snapshot from 100 ms. |
| At 300 ms, remove the car without reporting its arrival | Snapshot from 200 ms with the car still present. |

Each error case checks its diagnostic and verifies that the session closes.
[Run commands](README.md#running-the-checks)
