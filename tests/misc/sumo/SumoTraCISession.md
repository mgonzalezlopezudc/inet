# TraCI session lifecycle

The test opens the basic two-car fixture in a real headless SUMO child through
`SumoTraCISession`. Each successful opening reports time zero and a 100 ms
step. One advance must return two vehicles at 100 ms, with `lead` at
`(20, 10, 0)` m and `follow` traveling at 2 m/s.
[SumoTraCISession.test](SumoTraCISession.test) · [SUMO fixture](../../../showcases/mobility/sumo/basic/cars.sumocfg)

## What each case checks

| Stimulus | Expected observation |
| --- | --- |
| Open, advance, and close twice in one process | Both openings start fresh. The child has been reaped after each close. While a session is open, a second TraCI session is rejected. |
| Supply a nonexistent executable | Opening fails with a launch diagnostic. |
| Supply a missing configuration | The child exits before opening its listener. The adapter reports that failure and clears its child handle. |
| Request a port held by another loopback listener | Opening fails to reserve the port. A probe client can still connect to the existing listener, and the connection has no pending data. |
| Terminate the owned child after the first step | The next advance fails, clears the child handle, and reaps the child. The same adapter can then open, step, and close a fresh session. |
| Set `lead`'s route to the nonexistent edge `missing` | The command reports the bad edge and the child is reaped. The same adapter can open and step the two-car fixture again. |
| Request phase 99 in the signalized crossing fixture | The command reports the invalid phase index and the child is reaped. |

```mermaid
sequenceDiagram
    participant T as Test
    participant A as TraCI adapter
    participant S as SUMO child
    T->>A: Open and advance
    A->>S: Launch, connect, and step
    S-->>A: First traffic sample
    T->>S: Terminate child and wait for exit
    T->>A: Advance again
    A->>A: Clear and reap child
    A-->>T: Report failure
    T->>A: Reopen and verify a fresh first step
```

The recovery case observes a terminated child on the next step. The occupied
port case holds the listener before opening the adapter.
[Run commands](README.md#running-the-checks)

The occupied-port setup and the probe of the original listener execute in both build modes. An unexpected error message, missing child process or failed wait fails the test even when debug assertions are disabled.
