# CAN gateway example

This example sends eight-byte Classical CAN frames with identifier 0x100 to a
gateway. The gateway writes the unchanged payload to channel A, slot 3 of a
FlexRay cluster, and sends it in an Ethernet frame with experimental EtherType
0x88B5. The Ethernet receiver binds a socket to that payload protocol.

See [Configurable routing and processing](routing.md) to select destinations
by CAN identifier, use a second FlexRay channel, or measure how queue capacity
and service time affect delivery.
The [cycle sensitivity check](cycles.md) compares startup and slot timing
for 2.5, 5 and 10 ms FlexRay schedules.

```mermaid
flowchart LR
    source["CAN source<br/>ID 0x100 every 10 ms"] -->|8 bytes| bus[CAN bus]
    bus --> gateway{"Gateway<br/>filter and outage"}
    gateway -->|reject| drop[Discard]
    gateway -->|write| buffer["FlexRay buffer<br/>channel A, slot 3"]
    buffer -->|5 ms cycle| peers[Two FlexRay peers]
    gateway -->|encapsulate| queue["Ethernet queue<br/>optional time-aware gate"]
    queue -->|100 Mbit/s| sink["Ethernet receiver<br/>verify eight data bytes"]
```

The default route accepts traffic after its FlexRay host has issued RUN. It rejects
other identifiers, frame formats, RTR frames and payload sizes. The FlexRay
controller keeps only the latest value in each transmit buffer. Multiple writes before
the slot can replace one another. Ethernet receives a separate packet for each
accepted CAN frame. Static FlexRay frames pad the payload to the configured
slot length, which is 16 bytes in this example.

`gatewayForwarded` counts completed input frames sent to the two outputs. The receiver
checks delivery. `gatewayRejected` counts packets rejected by the profile, and
`gatewayIngressDelay` records source-to-gateway delay when the payload retains
a creation timestamp. Controller and Ethernet socket signals can be used to
observe their respective paths.

Enable `AutomotiveGateway` and, for the shaped case, `Ieee8021q`.
After building the debug INET library and setting up the OMNeT++ environment,
run the two baseline checks from this directory.

```sh
../../../bin/inet --debug -u Cmdenv -f omnetpp.ini -c General -r 0
python3 check_results.py
../../../bin/inet --debug -u Cmdenv -f omnetpp.ini -c Outage -r 0
python3 check_results.py Outage
```

The receiver checks all eight gateway bytes in the Ethernet payload. Ethernet II
pads this short frame to 46 payload bytes. The outage configuration drops
arrivals in the half-open interval [75 ms, 105 ms), and the checks expect three
drops and seven verified Ethernet payloads. Both configurations also check
peer slot observations and ingress timing. The FlexRay peer checks do not compare
payload bytes. The outage drops new updates at the gateway input. Both buses
and their controllers remain operational.

`GatewayScenario` is a compound module suitable for inclusion in another network.
Its source is `source.app[0]`, and its gateway host is `gateway.host`. The
cluster configuration uses a path relative to the scenario's children.

## Time-aware Ethernet egress

Enable the `Ieee8021q` build feature for the optional `TimeAware` configuration.
It replaces the gateway's Ethernet queue with an `Ieee8021qTimeAwareShaper`
using one traffic class. The gate closes for the first 500 µs of each
millisecond and opens for the second half. The schedule uses simulation time.

```sh
../../../bin/inet --debug -u Cmdenv -f omnetpp.ini -c TimeAware -r 0
python3 check_results.py TimeAware
```

In debug run 0, seed 0, the first CAN frame was released at 50 ms. It reached
the gateway at 50.218 ms in both configurations. The open link delivered it
at 50.22476 ms in `General`. The time-aware gate opened at 50.5 ms, and the
receiver observed the frame at 50.50676 ms. The same 282 µs queueing delay
occurred for all ten frames because the CAN period is an integer multiple of
the gate cycle. The check compares both queue residence time and socket
delivery time. This example isolates scheduled transmission with a single
sender. It does not evaluate competing classes or clock synchronization.

![Measured Ethernet latency and gateway recovery](timing.png)

In panel A the narrow orange segment includes 5.76 µs of transmission time
and 1 µs of propagation. Panel B shows the outage in shading. The shifted
source schedule puts a frame exactly on each outage boundary. After the first
admission at 105 ms, peer 0 observes slot 3 every 5 ms, including cycles with
no new CAN input. Each tick is a slot observation, so it cannot identify
which payload was received. To regenerate the figure after running all
three configurations, run `python3 plot_timing.py` with Matplotlib installed.
