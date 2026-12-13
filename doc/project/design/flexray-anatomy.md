# FlexRay anatomy

> **Kind:** design · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [FlexRay interface decision](decisions.md#d-flexray-ports), [FlexRay standards profile](../evidence/protocol/flexray/standards.md)

An INET FlexRay cluster is a group of electronic control units (ECUs) that use the same configured schedule. Each ECU runs the schedule on its own oscillator and learns the timing of the other ECUs from received frames. The host writes data into a transmit buffer. The controller selects that buffer when its slot comes up and sends the frame on the assigned channel. A dual-channel ECU has one controller and separate physical paths for A and B. [FlexRay node](../../../src/inet/node/flexray/FlexRayNode.ned) · [FlexRay interface decision](decisions.md#d-flexray-ports)

## From an ECU to the cluster

This example shows `node[0]` in the mixed topology. The other ECUs attach to the same passive bus on A and the same active star on B. The dashed lines show local clock dependencies and the controller's configuration lookup. The solid lines carry messages or wire activity.

```mermaid
flowchart LR
    Config["Shared cluster configuration"]
    subgraph ECU["FlexRayNode"]
        Host["Host application"] <--> Dispatcher["MessageDispatcher"]
        Clock["Local oscillator-based clock"]
        subgraph NIC["FlexRayInterface"]
            Controller["FlexRayController"]
            Controller <--> PhyA["phyA"]
            Controller <--> PhyB["phyB"]
        end
        Dispatcher <--> Controller
        Clock -.-> Controller
        Clock -.-> PhyA
        Clock -.-> PhyB
    end
    Controller -.-> Config
    PhyA <-->|"Channel A"| Bus["Passive bus with WireJunction taps"]
    PhyB <-->|"Channel B"| Star["FlexRayActiveStar"]
```

| Part | What it does |
| --- | --- |
| `FlexRayClusterConfiguration` | Loads and validates the XML schedule. Stores the cycle geometry and each node's channel, timing, and transmit assignments. Its getters supply configuration to the controllers. [Configuration module](../../../src/inet/linklayer/flexray/FlexRayClusterConfiguration.cc) |
| `FlexRayNode` | Composes a local clock, an optional FlexRay host, an interface table, a message dispatcher, and the FlexRay interface. [Node wiring](../../../src/inet/node/flexray/FlexRayNode.ned) |
| `FlexRayInterface` | Connects the host side to one controller and instantiates a `FlexRayPhy` for each enabled wire port. Channel A uses controller gate index `0` and B uses `1`. [Interface wiring](../../../src/inet/linklayer/flexray/FlexRayInterface.ned) |
| `FlexRayController` | Owns the host buffers and the local cycle. Assembles frames, handles slot timing and validation, and implements wakeup, startup, and clock synchronization. [Controller state](../../../src/inet/linklayer/flexray/FlexRayController.h) |
| `FlexRayPhy` and `FlexRayWire` | The PHY encodes frames, drives symbols, and recognizes activity and decoded frames on one channel. It supplies the transmission duration. The wire channel supplies propagation delay. [PHY](../../../src/inet/physicallayer/wired/flexray/FlexRayPhy.cc) · [Wire](../../../src/inet/physicallayer/wired/flexray/FlexRayWire.ned) |
| `WireJunction` or `FlexRayActiveStar` | Passive taps propagate activity along a bus. An active star selects ingress activity and forwards it to the other enabled branches after a delay. A sleeping star can recognize wakeup on an enabled branch and start forwarding after its reaction time. Both topologies carry transmission-shortening updates. [Passive junction](../../../src/inet/physicallayer/wired/common/WireJunction.cc) · [Active star](../../../src/inet/physicallayer/wired/flexray/FlexRayActiveStar.cc) |
| `FlexRayDemoApp` | Generates configured periodic and sporadic streams. Identified payloads let a receiver consolidate redundant copies and accept the latest sequence for a stream. [Demo application](../../../src/inet/applications/flexray/FlexRayDemoApp.cc) |
| `FlexRayFaultLink` | Inserts a scripted omission or encoded-bit error on a two-port link in a controlled experiment. [Fault link](../../../src/inet/physicallayer/wired/flexray/FlexRayFaultLink.cc) |
| `FlexRayEventRecorder` | Subscribes to application, controller-buffer and wire observations and writes TSV traces with a JSON manifest for offline analysis. [Event recorder](../../../src/inet/applications/flexray/measurement/FlexRayEventRecorder.ned) |

## One communication cycle

An **action point** is a scheduled instant inside a static slot or dynamic minislot at which a transmission can start. A **macrotick** is the unit of the controller's communication schedule. The sequence below shows the example cluster's nominal 5 ms cycle. Each controller maps the same configured macroticks to its own oscillator time. [Model timing](../evidence/model/flexray/notes.md) · [FlexRay examples](../../../examples/flexray/README.md)

```mermaid
flowchart LR
    Static["Static segment<br/>85 slots × 35 µs"]
    Dynamic["Dynamic segment<br/>219 minislots × 9 µs"]
    Symbols["Symbol window<br/>40 µs"]
    Idle["Network idle time<br/>14 µs"]
    Static --> Dynamic --> Symbols --> Idle
    Idle --> Next["Next cycle"]
```

- **Static segment.** The controller advances through fixed-length slots at the same local boundaries on A and B. It assembles a frame at slot start and starts transmission at the action point. A scheduled static buffer with no valid payload produces a null frame, which can still carry sync and startup flags. [Static slot behavior](../../../tests/protocol/flexray/static-communication.md)
- **Dynamic segment.** The controller tracks a slot ID and a minislot position separately for each channel. On a quiet channel, an empty slot takes one minislot. Activity can occupy several minislots before the next slot ID starts. A pending dynamic payload can transmit when its slot arrives within the configured transmit limits. [Dynamic slot behavior](../../../tests/protocol/flexray/dynamic-communication.md)
- **Symbol window and network idle time.** The running model advances through the configured symbol window and uses the start of network idle time to calculate clock-correction terms. Wakeup and startup symbols follow their own procedures. [Cycle boundary handling](../../../src/inet/linklayer/flexray/FlexRayController.cc) · [Clock correction](../../../src/inet/linklayer/flexray/FlexRayControllerSync.cc)

### The same dynamic slot can start earlier on B

In the scheduling showcase, ECU 1 has a slot 87 buffer on each channel. When slot 86 is empty on both channels, the slot 87 copies start together. Filling ECU 0's slot 86 buffer on A makes that slot occupy several minislots, so in cycle 8 the A copy of slot 87 starts about 27 µs later and reaches ECU 2 about 27 µs later. The start and delivery times on B and the start of static slot 3 are identical across the two runs. [Scheduling showcase](../../../showcases/flexray/scheduling/doc/index.rst) · [Mixed XML schedule](../../../examples/flexray/mixed.xml)

## Follow a static payload

Suppose the host writes two bytes for its configured static slot 3 on A. The controller uses the slot ID, channel, cycle repetition, and cycle offset in `FlexRayReq` to select the buffer. At the slot boundary the controller snapshots the value and pads it to the configured static size, 16 bytes in the example cluster. The frame carries a five-byte `FlexRayHeader`, the payload, and a three-byte `FlexRayTrailer`. Assembly copies the configured header CRC and computes the frame CRC for the transmitting channel. The PHY turns the serialized bytes into an encoded transmission with framing sequences. The request tag remains host-side metadata. [Host tags](../../../src/inet/linklayer/flexray/FlexRayReq.msg) · [Frame chunks](../../../src/inet/linklayer/flexray/FlexRayHeader.msg) · [Frame assembly](../../../src/inet/linklayer/flexray/FlexRayController.cc) · [Frame codec](../../../src/inet/linklayer/flexray/FlexRayFrameSerializer.cc)

```mermaid
sequenceDiagram
    participant H as Sending host
    participant T as Sending controller
    participant P as Sending PHY A
    participant R as Receiving PHY A
    participant C as Receiving controller
    participant D as Receiving host
    H->>T: Payload with FlexRayReq for slot 3 on A
    Note over T: At slot start, assemble the frame
    T->>P: At the action point, send a frame command
    P->>R: Propagate encoded activity on channel A
    R->>C: Report the decoded frame
    Note over C: Check CRCs and the local slot and cycle
    C->>D: At slot end, deliver payload with FlexRayInd
```

The receive PHY checks coding and reconstructs packet bytes. The controller checks the CRCs and the frame's contents for its local slot and cycle. It delivers each accepted non-null frame at slot end in normal active or normal passive operation. `FlexRayInd` identifies the observed channel, slot, and cycle. Redundant copies may therefore produce two host indications, one for each channel. In the example above, the host receives the padded static payload. [Controller receive path](../../../src/inet/linklayer/flexray/FlexRayController.cc) · [Dual-channel fixture](../../../tests/protocol/flexray/FlexRayStaticDualChannel.test)

### Packet and wire classes

`Packet` serves three roles along this path. A host write carries `FlexRayReq`, the assembled frame contains `FlexRayHeader` and `FlexRayTrailer` chunks, and a delivered payload carries `FlexRayInd`. The diagram shows the possible contents across those different packet instances. The transmitting PHY wraps the assembled packet in `FlexRayWireSignal` and puts the encoded bits on that signal. A driven-low signal carries no frame packet. [Host tags](../../../src/inet/linklayer/flexray/FlexRayReq.msg) · [Frame chunks](../../../src/inet/linklayer/flexray/FlexRayHeader.msg) · [Wire signal](../../../src/inet/physicallayer/wired/flexray/FlexRayWireSignal.h) · [PHY](../../../src/inet/physicallayer/wired/flexray/FlexRayPhy.cc)

```mermaid
classDiagram
    direction LR
    class FlexRayWireSignal {
        bits
        encodingDuration
    }
    class FlexRayReq {
        slotId
        channel
        cycleRepetition
        cycleOffset
    }
    class FlexRayHeader {
        frameId
        cycleCount
        payloadWords
        headerCrc
    }
    class FlexRayTrailer {
        frameCrc
    }
    class FlexRayInd {
        slotId
        channel
        cycleCount
    }
    FlexRayWireSignal *-- "0..1" Packet : encapsulates
    Packet o-- "0..1" FlexRayReq : write tag
    Packet o-- "0..1" FlexRayHeader : header chunk
    Packet o-- "0..1" FlexRayTrailer : trailer chunk
    Packet o-- "0..1" FlexRayInd : delivery tag
```

The [model architecture](flexray-model-architecture.md) explains who owns the buffer snapshot, how a node starts its schedule, and how receive observations affect clock correction. The [release verification](../evidence/protocol/flexray/verification.md) links to the executed checks for the digital model. The [showcases](../../../showcases/flexray/index.rst) cover wakeup, startup, synchronization, scheduling, dependability and application workloads in complete clusters.
