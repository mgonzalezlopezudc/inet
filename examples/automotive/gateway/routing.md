# Configurable CAN gateway

The gateway can send each eight-byte Classical CAN update to FlexRay,
Ethernet, or both. Its optional processing queue lets a study distinguish
delay inside the gateway from waiting for a FlexRay slot or an Ethernet gate.
The [baseline example](README.md) still uses one route and zero service time.

## Step 1. Select the destination by CAN ID

Assign `*.gateway.host.routes` with `xmldoc("routes.xml")` or use the inline
`xml(...)` form in [routing.ini](routing.ini). This example routes
0x100 only to FlexRay and 0x101 only to Ethernet.

```xml
<routes>
    <route canId="0x100" slot="3" channels="A"/>
    <route canId="0x101" ethernet="true"/>
</routes>
```

```mermaid
flowchart LR
    can["CAN input"] --> outage{"Input outage?"}
    outage -->|Yes| lost["Outage drop"]
    outage -->|No| match{"Valid frame, route<br/>and ready outputs?"}
    match -->|No| reject["Profile rejection"]
    match -->|Yes| space{"Room in FIFO?"}
    space -->|No| full["Overflow drop"]
    space -->|Yes| cpu["Serial service<br/>0 s by default"]
    cpu -->|Slot configured| fr["Write latest value<br/>for each selected channel"]
    cpu -->|Ethernet enabled| eth["Send one Ethernet frame<br/>EtherType 0x88B5"]
```

**Figure 1.** Each incoming frame follows one admission path. A single
completion can write both outputs. A FIFO processes frames in arrival order.

* An empty `<routes/>` retains the single `canId` to `gatewaySlot` mapping
  on channel A and Ethernet. A nonempty table replaces that mapping.
* Use decimal or hexadecimal base CAN identifiers from 0 through 2047.
  Remote requests, extended frames, unmapped identifiers and lengths other
  than eight bytes are rejected. Routes with a FlexRay destination require
  the host to have issued RUN. Ethernet-only traffic can start earlier.
* Adding `ethernet="true"` to a route with a slot sends one copy to
  Ethernet as well. A slot defaults to channel A. Use `channels="B"` or
  `channels="AB"` only on a cluster wired and scheduled for those channels.
  The gateway needs a transmit buffer per selected slot and channel, with
  cycle repetition 1 and offset 0. Static slots must fit at least four
  16-bit words. Dynamic buffers must be exactly four words.
* Duplicate identifiers, routes without destinations, nonexistent buffers
  and two routes writing the same slot on the same channel fail at startup.
  The controller retains the latest write to a buffer until the slot begins.
  Two updates to the same route can therefore produce just one new value on
  the FlexRay bus.

## Step 2. Bound the processing queue

The `GatewayQueue` configuration chooses a 3 ms service time and a capacity of
two frames to force a deterministic overflow. These are experimental settings.
Capacity counts the frame in service and all waiting frames. The default
`capacity = -1` is unlimited. At `processingTime = 0s` the gateway forwards
synchronously. With positive service time, a completion frees a place before
an ordinary input event at the same instant.

```mermaid
sequenceDiagram
    participant CAN as CAN input
    participant FIFO as Gateway capacity 2
    participant OUT as Selected outputs
    CAN->>FIFO: 50.218 ms · start frame 1
    CAN->>FIFO: 51.218 ms · queue frame 2
    CAN-->>FIFO: 52.218 ms · drop frame 3, full
    FIFO->>OUT: 53.218 ms · finish frame 1
    CAN->>FIFO: 53.218 ms · queue frame 4
    FIFO->>OUT: 56.218 ms · finish frame 2
    FIFO->>OUT: 59.218 ms · finish frame 4
```

**Figure 2.** Measured times in `GatewayQueue`, run 0. Frame numbers denote
arrival order. All four payloads have identical data bytes. Frame 4 waits
3 ms for frame 2 and then needs 3 ms of service.

The checker repeats the three queue scenarios with a counter in the first
byte of each payload. The Ethernet monitor must see serials 0, 1 and 3 in
that order, or only 0 during the outage. The repeat uses average CAN bit
stuffing to hold serialization time constant. Exact stuffing can change
arrival order relative to service completion when the data bytes change.

An input outage drops new arrivals from `outageStart` inclusive to
`outageEnd` exclusive. Work admitted earlier still completes. A node stop
or crash cancels service and clears the queue. If an upstream ECU also models
processor execution, keep the gateway service time at zero unless the study
includes a separate processing stage.

## Step 3. Check what reached each output

After building INET with the `AutomotiveGateway` feature, activate the
OMNeT++ and INET environments and run these commands from this directory.
The first preserves results for inspection. The second runs the checks
in a temporary directory.

```sh
inet --debug -u Cmdenv -f routing.ini -c Routes -r 0
python3 check_routing.py --debug
```

The following results came from debug run 0 with seed 0 and an 80 ms limit.

| Configuration | Forwarded | Rejected | Overflow | Outage | Verified Ethernet payloads | Gateway residence times |
|---|---:|---:|---:|---:|---:|---|
| Routes | 4 | 2 | 0 | 0 | 2 | 0 ms each |
| GatewayQueue | 3 | 0 | 1 | 0 | 3 | 3, 5, 6 ms |
| GatewayQueueOutage | 1 | 0 | 0 | 3 | 1 | 3 ms |
| GatewayChannelB | 3 | 0 | 1 | 0 | 3 | 3, 5, 6 ms |

In `Routes` the Ethernet receiver observed `0001020304050607` at 2.24076 ms,
before FlexRay RUN at 12 ms, then `0102030405060708` at 52.24076 ms. The two
0x100 updates selected only slot 3. An unmapped 0x102 frame and a six-byte
0x100 frame were rejected. In `GatewayQueueOutage` the first update completed
at 53.218 ms inside the 51–54 ms outage. `GatewayChannelB` repeats the queue
case on the [two-channel cluster](dual.xml). Both peers observed
slot 3 on B alone. In a separate run with `channels="AB"`, both peers observed
slot 3 on both channels and the monitor still received just three Ethernet frames.

The checker compares gateway counts, residence times, routing decisions,
Ethernet bytes and slot 3 observations at both FlexRay peers. A slot
observation alone cannot establish payload identity. The checker also
requires specific diagnostics for six invalid configurations. The original
`General`, `Outage` and `TimeAware` runs passed [their timing and reception
checks](check_results.py) with the default mapping.

Use `gatewayIngressDelay` for the time from the payload creation tag to
admission, and `gatewayResidenceTime` for queueing plus service. Each
`gatewayForwarded` event counts one completed input, regardless of how many
outputs it selected. Separate `gatewayRejected`, `gatewayOverflowDropped`
and `gatewayOutageDropped` counts identify why an input failed.

For changing command data, `*.receiver.sink.expectedByte = -1` disables the
constant-byte comparison. The receiver still verifies the 46-byte Ethernet
payload and the 38 zero padding bytes. At log level `info` the gateway and
receiver report the eight useful bytes as hexadecimal and the first byte as
`serial`. This field identifies an update only when the source encodes a
sequence number in byte zero.
