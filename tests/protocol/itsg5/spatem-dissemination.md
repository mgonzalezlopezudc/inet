# SPATEM dissemination

TS 103 301 V2.3.1 §5.4 gives the application control of SPATEM triggers. The model uses a single-hop BTP-B 2004 transport and publishes one packet per trigger with a 100 ms lifetime. The geometry revision identifies which MAPEM geometry supplies the lane-to-signal-group relationships.

```mermaid
sequenceDiagram
    participant A as Controller application
    participant S as SPATEM service
    participant R as Receiving station
    A->>S: Trigger at 00:59:59.900
    S->>R: Current phases, minEndTime mark 0 in the next hour
    A->>S: Trigger at 01:00:00.000
    S->>R: Changed phases, same geometry revision
    Note over S,R: The service has no repeat timer
```

`SpatemDissemination.test` checks independent wire bytes, the resolved end bound and all four receive enablement combinations with MAPEM. It also checks missing timing and truncated UPER. The parent has no route for BTP-B 2004. The fixture uses a scripted publication clock and a bounded direct-delivery profile.

The fixture also filters on `SpatemPacket.minEndTime[0]` when dissecting serialized BTP-B bytes and inspects the decoded movement at the receiving service. The index selects the movement in the same order as the `movements` field. The packet printer exposes the signal group, phase and timing mark. The DSRC TimeMark definition assigns `36000` to more than one hour and `36001` to unknown. The exact one-hour case checks the INET choice to use `36000`. Dissection marks a header-only BTP-B packet addressed to port 2004 as incorrect and preserves its bytes.
