# FlexRay model architecture

> **Kind:** design · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [FlexRay interface decision](decisions.md#d-flexray-ports), [architecture rules](../rule/architecture.md), [FlexRay anatomy](flexray-anatomy.md)

A controller owns one local communication cycle, even when its ECU uses both channels. In a dual-channel ECU, the PHYs report wire activity independently. The controller advances dynamic slots separately on A and B and uses eligible sync frames from both channels to correct its local schedule. [FlexRay interface decision](decisions.md#d-flexray-ports) · [Controller state](../../../src/inet/linklayer/flexray/FlexRayController.h)

## Who owns the state?

| State | Owner and lifetime |
| --- | --- |
| Cycle geometry and transmit assignments | `FlexRayClusterConfiguration` parses and validates the XML during local initialization. Controllers read the cycle and their own node's settings at link-layer startup. The configuration is read-only during operation. [Cluster configuration](../../../src/inet/linklayer/flexray/FlexRayClusterConfiguration.cc) |
| Host payloads and in-progress slots | The controller owns the configured buffers, their validity and versions, and the frame selected for each channel's open slot. A write updates a buffer. Slot assembly captures its current value. [Controller data path](../../../src/inet/linklayer/flexray/FlexRayController.cc) |
| Controller state and cycle timing | The controller owns wakeup, startup, normal operation, and halt state, together with the local cycle epoch, count, and corrections. It uses one cycle-boundary timer and one dynamic timer per channel. `FlexRayClockCorrection` is a helper owned by the controller, with measurements scoped to an even/odd cycle pair. [Controller state](../../../src/inet/linklayer/flexray/FlexRayController.h) · [Clock measurement helper](../../../src/inet/linklayer/flexray/FlexRayClockCorrection.cc) |
| Oscillator time and wire activity | Each ECU's clock supplies local time to the controller and its PHYs. Each PHY owns its actual driver state, current transmission, remote-wakeup detection and in-flight receptions. A junction or active star owns its forwarding state and the mapping from ingress to outgoing transmission identities. [PHY](../../../src/inet/physicallayer/wired/flexray/FlexRayPhy.cc) · [Active star](../../../src/inet/physicallayer/wired/flexray/FlexRayActiveStar.cc) · [Passive junction](../../../src/inet/physicallayer/wired/common/WireJunction.cc) |
| Application stream state | The demo application owns release timers, stream identities and each receiver's latest accepted sequence. The controller still owns the transmit buffer versions and selects a snapshot at slot assembly. [Application](../../../src/inet/applications/flexray/FlexRayDemoApp.cc) · [Controller](../../../src/inet/linklayer/flexray/FlexRayController.cc) |
| Scripted connectivity and corruption | A star owns its branch enablement and rejects changes while forwarding is in progress. A fault link owns its enablement and the next armed corruption. The link still forwards shortening updates for already-admitted transmissions. [Star](../../../src/inet/physicallayer/wired/flexray/FlexRayActiveStar.cc) · [Fault link](../../../src/inet/physicallayer/wired/flexray/FlexRayFaultLink.cc) |

### Controller and PHY classes

Filled diamonds show state owned by a component. Solid arrows show references, and dashed lines show connections that carry messages through NED gates. The controller has two `Slot` records indexed by channel, even in a single-channel ECU. A slot can reference the `TransmitBuffer` it selected when it assembled the frame. The PHY and the active star use the same wakeup detector class. The PHY owns one detector, and a star configured to start asleep allocates one per branch. [Controller class](../../../src/inet/linklayer/flexray/FlexRayController.h) · [PHY class](../../../src/inet/physicallayer/wired/flexray/FlexRayPhy.h) · [Active-star class](../../../src/inet/physicallayer/wired/flexray/FlexRayActiveStar.h) · [Active-star initialization](../../../src/inet/physicallayer/wired/flexray/FlexRayActiveStar.cc)

```mermaid
classDiagram
    direction TB
    class FlexRayController
    class FlexRayPhy
    class FlexRayClusterConfiguration
    class FlexRayClockCorrection
    class IClock {
        <<interface>>
    }
    class Slot {
        version
        frameSent
    }
    class TransmitBuffer {
        payload
        version
        valid
    }
    IClock <-- FlexRayController : schedules boundaries
    IClock <-- FlexRayPhy : times bits
    FlexRayClusterConfiguration <-- FlexRayController : reads schedule
    FlexRayController *-- FlexRayClockCorrection : correction
    FlexRayController *-- "2" Slot : slots
    FlexRayController *-- "0..*" TransmitBuffer : buffers
    Slot --> "0..1" TransmitBuffer : selected
    FlexRayController .. FlexRayPhy : commands and events
    FlexRayPhy .. FlexRayActiveStar : star wiring
    FlexRayPhy .. WireJunction : passive bus wiring
    FlexRayPhy *-- FlexRayWakeupDetector : channel detector
    FlexRayActiveStar *-- "0..*" FlexRayWakeupDetector : branch detectors
```

The shared configuration checks for conflicts before any ECU runs. It allows one transmit assignment per channel, slot, and eligible cycle. A startup/sync key slot has one owner cluster-wide, with an assignment in every cycle on each of that owner's attached channels. Each controller also checks that its configured channels match its PHY ports. Runtime slot decisions come from each controller's timers and PHY observations. [Schedule validation](../../../src/inet/linklayer/flexray/FlexRayClusterConfiguration.cc) · [Controller startup checks](../../../src/inet/linklayer/flexray/FlexRayController.cc)

The controller cancels its schedule, startup, and wakeup timers on stop or crash, discards pending payloads and open slots, and returns to `CONFIG`. Each PHY shortens an in-progress transmission and clears its reception and timer state. Startup restores the configured driver state and the host drives a new `RUN` sequence. [Controller lifecycle](../../../src/inet/linklayer/flexray/FlexRayController.cc) · [PHY lifecycle](../../../src/inet/physicallayer/wired/flexray/FlexRayPhy.cc) · [Lifecycle fixture](../../../tests/protocol/flexray/FlexRayTtdLifecycle.test)

## What crosses each boundary?

| Boundary | Contract |
| --- | --- |
| Host ↔ controller | The dispatcher routes the FlexRay service. Packet tags `FlexRayReq` and `FlexRayInd` identify buffer writes and received data. Tagged messages carry `FlexRayCommandReq` and `FlexRayStatusInd` for controller commands and wakeup status. [Data tags](../../../src/inet/linklayer/flexray/FlexRayReq.msg) · [Command and status tags](../../../src/inet/linklayer/flexray/FlexRayCommandReq.msg) |
| Controller ↔ PHY | `FlexRayPhyCommand` carries a frame or directs an operation such as driving low, enabling the driver, or aborting. `FlexRayPhyEvent` reports observations such as activity, a receive timestamp, a decoded frame, idle, or transmit progress. The gate index identifies the channel. [PHY command and event types](../../../src/inet/physicallayer/wired/flexray/FlexRayWireSignal.h) |
| PHY ↔ medium ↔ PHY | `FlexRayWireSignal` carries encoded bits or a driven-low interval. Each link has its own transmission identity. Media components propagate encoded activity and map shortening updates to the affected outgoing transmissions. A PHY turns the received signal into observations for its controller. [Wire signal](../../../src/inet/physicallayer/wired/flexray/FlexRayWireSignal.h) · [Active star](../../../src/inet/physicallayer/wired/flexray/FlexRayActiveStar.cc) · [Passive junction](../../../src/inet/physicallayer/wired/common/WireJunction.cc) |

**Example. Replacing a single-shot payload after assembly.** The static single-shot fixture writes `01 02` for slot 2 before the slot opens at 45 µs. A second write at 47 µs replaces the buffer with `03 04`. The action point at 49 µs still sends `01 02`, because the frame uses the slot-start snapshot. At slot end, the controller clears a single-shot buffer only if the PHY reported `FRAME_SENT` and the buffer still has the version used to assemble that frame. The replacement therefore survives into cycle 1. Once sent, it is cleared and cycle 2 carries a static null frame. [Single-shot fixture](../../../tests/protocol/flexray/FlexRayStaticSingleShot.test) · [Buffer commit](../../../src/inet/linklayer/flexray/FlexRayController.cc)

The dynamic scheduler uses reported channel activity to decide when the next slot starts. The transmit path checks the local minislot against the latest permitted transmit index and the space reserved for the dynamic idle phase. If the frame's dynamic trailing sequence (DTS) would start past the cutoff, the controller aborts the transmission at the cutoff. The PHY sends a shortening update. A single-shot payload stays pending if the cutoff comes before the PHY's frame-sent milestone at the start of the frame end sequence (FES). Wire and PHY observations at a boundary are processed before the controller's boundary timer, so a frame that finishes decoding exactly at a slot boundary can still be accepted. [Dynamic scheduler](../../../src/inet/linklayer/flexray/FlexRayControllerDynamic.cc) · [PHY transmit timing](../../../src/inet/physicallayer/wired/flexray/FlexRayPhy.cc) · [Model timing conventions](../evidence/model/flexray/notes.md)

## How an ECU starts its schedule

Wakeup prepares drivers, and startup establishes a usable cycle schedule. On a sleeping receiver, the PHY reports a recognized pattern as remote wakeup for that channel. The controller forwards the indication when a host is connected. The host can then issue `ENABLE_DRIVER`. The initiating controller listens first. It can finish wakeup on recognized traffic, or send a wakeup pattern on the selected channel when the listen conditions permit it. The controller returns to `READY` with the wakeup result. The demo host coordinates wakeup and then issues `RUN`. [Wakeup controller](../../../src/inet/linklayer/flexray/FlexRayControllerWakeup.cc) · [Demo host](../../../src/inet/applications/flexray/FlexRayDemoApp.cc)

An ECU can integrate and exchange frames on one enabled channel while its other driver sleeps. Assembly skips the sleeping channel and preserves its pending payloads. An enabled driver can transmit from its buffers when the next eligible slots open. A coldstarter with an expired noise timer needs an idle attached channel before beginning an attempt. [Frame assembly](../../../src/inet/linklayer/flexray/FlexRayController.cc) · [Startup timer](../../../src/inet/linklayer/flexray/FlexRayControllerStartup.cc)

The diagram follows successful startup paths after `RUN`. An eligible coldstarter may still integrate from startup traffic it hears while listening.

```mermaid
flowchart TD
    Ready["READY with an enabled driver"] -->|"Host sends RUN"| Listen["Listen for startup activity"]
    Listen -->|"Permitted coldstarter and listen conditions met"| Lead["Send CAS and start a local cycle"]
    Lead --> Key["Transmit startup and sync frames in the key slot"]
    Listen -->|"Receive a candidate startup frame"| Pair["Use an even/odd startup frame pair to initialize the local schedule"]
    Pair --> Follow["Check consistency and join according to node role"]
    Key -->|"Peer startup traffic confirms timing"| Active["NORMAL_ACTIVE"]
    Follow -->|"Required startup identities and timing agree"| Active
```

Distributed time-triggered synchronization (TT-D) starts from wire observations. A permitted coldstarter can send a collision avoidance symbol (CAS) on its awake, idle channels and begin a local schedule with startup/sync frames in its key slot. An integrating controller uses a matching even/odd startup frame pair on one channel to initialize its cycle timing. It may form a provisional timing grid from the receive reference before the second frame is fully decoded, and proceeds to consistency checks after the second frame is validated. Those checks count distinct startup frame IDs. Two copies of the same key-slot frame on A and B contribute one identity. If startup aborts, the controller discards the provisional schedule and returns to listening. [Startup controller](../../../src/inet/linklayer/flexray/FlexRayControllerStartup.cc) · [Startup fixtures](../../../tests/protocol/flexray/ttd-startup.md)

## How a running ECU keeps time

The model has two timing scales. The constant-drift oscillator supplies nominal 25 ns microticks. The PHY uses four microticks per bit for the nominal 10 Mbit/s line rate. The controller builds its nominal 1 µs macroticks from that same local clock. Rate and offset correction change where the controller places its MAC boundaries in oscillator time. The PHY continues to derive bit duration from the oscillator. [Clock and controller setup](../../../src/inet/linklayer/flexray/FlexRayController.cc) · [PHY timing](../../../src/inet/physicallayer/wired/flexray/FlexRayPhy.cc) · [Model timing](../evidence/model/flexray/notes.md)

```mermaid
flowchart TD
    PHY["PHY timestamps the receive reference in local clock time"]
    Slot["Controller checks the frame and selects eligible sync samples"]
    Deviation["Compare measured and expected timing, accounting for delays"]
    Corrections["At network idle start, compute offset and, in odd cycles, rate"]
    Offset["Apply offset over the correction interval at the end of the odd cycle"]
    Rate["Apply the new rate from the next even cycle"]
    PHY --> Slot --> Deviation --> Corrections
    Corrections --> Offset
    Corrections --> Rate
```

At the end of a static slot the controller can use a valid sync frame's receive reference as a timing sample. It compares that reference with its expected action point and subtracts decoding and channel-delay compensation. The offset calculation uses samples from the current cycle and takes the smaller deviation if both channels supply the same sync ID. Rate correction compares even and odd samples for the same ID on the same channel, averaging the two differences when both pairs exist. An out-of-bounds correction can change the controller state at cycle end. Missing terms are counted across consecutive cycle pairs. Depending on the error and the configured policy, the controller can enter `NORMAL_PASSIVE`, where it still receives, or `HALT`. [Synchronization path](../../../src/inet/linklayer/flexray/FlexRayControllerSync.cc) · [Correction arithmetic](../../../src/inet/linklayer/flexray/FlexRayClockCorrection.cc)

**Example. Delivery and clock correction have separate checks.** In the cross-channel content-error fixture, A carries a valid non-null sync frame and B carries an otherwise valid frame with the wrong cycle count in the same slot. The receiver delivers the payload from A. It excludes A's timing sample because B reported a content error for the slot. The next cycle repeats the A frame with B silent, and that A frame contributes a timing sample. [Cross-channel content-error fixture](../../../tests/protocol/flexray/FlexRaySyncCrossChannelContentError.test)

In normal passive state, the controller keeps measuring incoming synchronization frames. Its configured recovery threshold requires consecutive valid correction pairs and enough remote startup identities observed on the same channel in both cycles. A missing term or an out-of-bounds correction resets recovery progress. [Passive recovery fixture](../../../tests/protocol/flexray/normal-passive-recovery.md) · [Synchronization state transitions](../../../src/inet/linklayer/flexray/FlexRayControllerSync.cc)

## Where to observe the behavior

`cycleStarted` and `controllerState` report the controller's cycle and operating state. `dynamicSlotA` and `dynamicSlotB` report its channel-local slot IDs. `frameTransmissionStarted` is emitted at the transmitting PHY, while `receivedOnA` and `receivedOnB` are emitted by the demo host on delivery. For a timing comparison across ECUs, use the same cycle count and identify the observation point before comparing timestamps. [Controller signals](../../../src/inet/linklayer/flexray/FlexRayController.ned) · [PHY signals](../../../src/inet/physicallayer/wired/flexray/FlexRayPhy.ned) · [Example measurements](../evidence/model/flexray/results.md)

The verified profile covers nominal 10 Mbit/s digital activity and propagation, distributed TT-D timing, and passive buses or an active star per channel. Its fixtures observe controller state, wire events and host delivery. Electrical waveforms, transceiver pins and cascaded stars are outside this model profile. [Standards profile](../evidence/protocol/flexray/standards.md) · [Release verification](../evidence/protocol/flexray/verification.md)

The optional recorder subscribes to synchronous `FlexRayApplicationEvent` and `FlexRayBufferEvent` payloads and to wire-reception signals. It writes release, acceptance, buffer-version and wire-interval records for offline analysis. The event objects remain owned by their emitters for the duration of signal delivery. [Application event](../../../src/inet/applications/flexray/FlexRayApplicationEvent.h) · [Buffer event](../../../src/inet/linklayer/flexray/FlexRayBufferEvent.h) · [Recorder](../../../src/inet/applications/flexray/measurement/FlexRayEventRecorder.cc)
