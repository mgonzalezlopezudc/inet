# INET CAN model architecture

> **Kind:** design · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [can-anatomy.md](can-anatomy.md), [architecture.md](../rule/architecture.md)

This document defines the kinds of CAN state, their ownership and lifetime, component boundaries, derived state rules, and communication contracts across the INET CAN stack (`CanNode`, `CanApp`, `CanInterface`, `CanMac`, `CanPhy`, and `CanBus`). It explains why the model is divided this way and what invariants every change must preserve; see [can-anatomy.md](can-anatomy.md) for the module inventory, signal tables, and message flows.

## 1. State has four meanings

| Kind | Meaning | Owner and writer | Readers |
| --- | --- | --- | --- |
| **Catalog** | Immutable ISO 11898-1:2024 format rules, DLC-to-length tables, MSB-first arbitration bit layouts, CRC polynomials, stuffing rules, plus Linux SocketCAN wire constants | `CanBitTiming` and `can::protocol` have no runtime writer. Static definitions establish the rules once. | `CanApp`, `CanIdPacketComparator`, `CanMac`, `CanPhy`, `CanBus`, `CanFrameHeaderSerializer` |
| **Configuration** | Static node, controller, transceiver, and bus parameters: bitrates, `stuffingMode`, `acceptanceFilter` rules, `oneShotMode`, `arbitrationWindow`, and fault/overload schedules | NED parameters parsed at initialization by `CanInterface`, `CanMac`, `CanAcceptanceFilter`, `CanPhy`, and `CanBus` | The owning component; `CanPhy` copies bitrates and `hasRxFaultSchedule` onto `CanSignal` messages for `CanBus` |
| **Control** | Decisions governing admission, priority ordering, arbitration bidding, retry vs one-shot drop, bus-off withdrawal/rejoin, and fault/overload injection | `PacketQueue` + `CanIdPacketComparator` for egress priority; `CanMac` for TX bidding, retry, acceptance, and error confinement actions; `CanPhy` for timing/fault stamping and overload bursts | Downstream peers acting on packets, pull callbacks, or `CanSignal` commands |
| **Status** | Runtime operational and medium state: `MacTxState`, `busBusy`, `tec`, `rec`, `errorState`, `inSuspendTransmission`, `localRxErrorReported`, `BusPhase`, `portActive`, `pendingBids`, `activeWinnerPorts`, `erroredRxPorts`, and `consecutiveOverloadCount` | `CanMac` for controller TX and error confinement status; `CanBus` for shared medium phase and port participation; `CanPhy` for TX/RX fault-schedule counters | Owning component's transition logic; observers via declared signals |

```mermaid
flowchart LR
    CAT["Catalog (immutable): CanBitTiming, can::protocol"]
    CFG["Configuration (init-time): bitrates, stuffingMode, acceptanceFilter, schedules"]
    CTL["Control (decisions): CanIdPacketComparator, CanMac TX/retry, CanPhy fault/overload"]
    STA["Status (runtime): MacTxState, TEC/REC/errorState, BusPhase, portActive"]

    CAT -->|"read-only rules"| CTL
    CAT -->|"read-only timing & priority"| STA
    CFG -->|"binds policy & rates"| CTL
    CFG -->|"initializes ports & timers"| STA
    STA -->|"constrains admission & ESI"| CTL
    CTL -->|"drives transitions"| STA
```

Classification follows role rather than message representation. For example, consider a CAN FD transmission with Bit Rate Switch (`BRS = 1`) carrying 24 bytes of payload: the **Catalog** (`CanBitTiming`) supplies the ISO 11898-1:2024 FD DLC mapping (`24 B` → `DLC = 12`), CRC-21 polynomial, and stuffing rules; **Configuration** (`CanPhy`) fixes `nominalBitrate = 500 kbps`, `fdDataBitrate = 2 Mbps`, and `stuffingMode = "exact"`; **Control** (`CanApp` via `CanReq`, `CanMac` via `tryStartArbitration`, and `CanPhy` via duration stamping) decides to transmit and bid on the bus; and **Status** tracks `CanMac::txState = TRANSMITTING`, `CanMac::errorState`, and `CanBus::phase = DATA`. At the receiver, `CanInd` reports observed reception status (`acked = true`, `rxBitrate = 2 Mbps`) back up to the application without exposing `CanPhy` or `CanBus` internals.

## 2. Each component owns its state; boundaries are explicit messages and contracts

Unlike protocol stacks that coordinate submodules through a shared MIB, the CAN model has no shared mutable state object across layers. Every component owns its internal state and interacts with neighbours strictly through narrow contracts ([AR-COM-DIRECT](../rule/architecture.md#ar-com-direct), [AR-PKT-TAGS](../rule/architecture.md#ar-pkt-tags)).

```mermaid
flowchart TD
    subgraph Upper["Upper Plane (Packet + Tags)"]
        APP["CanApp / IsoTp"]
        DISP["MessageDispatchers (at, li)"]
    end

    subgraph Link["Link Plane (Queueing Contract + Controller State)"]
        Q["PacketQueue (egress only; ordered by CanIdPacketComparator)"]
        MAC["CanMac (owns MacTxState, TEC/REC/errorState, CanAcceptanceFilter, currentTxFrame)"]
    end

    subgraph Phys["Physical Plane (Event-Driven Wired Medium)"]
        PHY["CanPhy (owns bitrates, stuffingMode, fault/overload schedules)"]
        BUS["CanBus (owns BusPhase, portActive, pendingBids, activeFrame)"]
    end

    APP <-->|"Packet + CanReq / CanInd + DispatchProtocolReq"| DISP
    DISP -->|"egress: Packet + CanReq + InterfaceReq"| Q
    Q -->|"IActivePacketSink / IPassivePacketSource pull"| MAC
    MAC -->|"ingress: Packet + CanInd + InterfaceInd"| DISP
    MAC <-->|"CanSignal (ARB_BID, ARB_WON/LOST, DATA_FRAME, TX_ACKED, errors, WITHDRAW/REJOIN)"| PHY
    PHY <-->|"CanSignal (timing-stamped bids, frames, PORT_CONFIG, overload)"| BUS
```

Ownership breaks cleanly along four boundaries:

```mermaid
classDiagram
    class CanBitTiming {
        <<Catalog>>
        +compareArbitrationPriority(a, b) int
        +buildFrameBitstream(header, payload, stuffing) CanFrameBitstream
        +computeFrameDuration(...) CanFrameDuration
    }

    class CanReq {
        <<ControlTag>>
        +CanFrameFormat frameFormat
        +uint32_t canId
        +bool rtr
        +bool brs
        +bool esi
    }

    class CanInd {
        <<StatusTag>>
        +CanFrameFormat frameFormat
        +uint32_t canId
        +bool acked
        +bps rxBitrate
    }

    class CanFrameHeader {
        <<WireChunk>>
        +CanFrameFormat frameFormat
        +uint32_t canId
        +uint16_t dlc
        +uint16_t payloadLength
        +bool brs
        +bool esi
    }

    class CanAcceptanceFilter {
        <<Configuration>>
        -vector~Rule~ rules
        +accepts(header) bool
    }

    class CanMac {
        <<Controller>>
        -MacTxState txState
        -bool busBusy
        -int tec
        -int rec
        -CanErrorState errorState
        #encapsulate(packet)
        #tryStartArbitration()
        #updateErrorState()
    }

    class CanPhy {
        <<Transceiver>>
        -bps nominalBitrate
        -bps fdDataBitrate
        -bps xlDataBitrate
        -CanStuffingMode stuffingMode
        -double frameErrorRate
    }

    class CanBus {
        <<Medium>>
        -BusPhase phase
        -vector~bool~ portActive
        -map~int, CanSignal~ pendingBids
        -CanSignal *activeFrame
        #resolveArbitration()
        #finishDataFrame()
    }

    class CanSignal {
        <<Signal>>
        +CanSignalType signalType
        +simtime_t frameDuration
        +simtime_t ifsDuration
        +bool activeErrorFlag
        +bool bitErrorInjected
    }

    CanMac *-- CanAcceptanceFilter
    CanMac ..> CanReq : consumes on egress
    CanMac ..> CanFrameHeader : encapsulates / decapsulates
    CanMac ..> CanInd : produces on ingress
    CanMac ..> CanSignal : exchanges with CanPhy
    CanPhy ..> CanSignal : stamps timing & faults
    CanBus ..> CanSignal : resolves & broadcasts
    CanMac ..> CanBitTiming : validates & maps DLC
    CanPhy ..> CanBitTiming : computes duration
    CanBus ..> CanBitTiming : arbitrates & detects collisions
```

- **Protocol attachment without core edits.** `can::protocol` self-registers in `inet::Protocol`, `CanFrameHeaderSerializer` registers in `ChunkSerializerRegistry`, `CanProtocolDissector` and `CanProtocolPrinter` register in their respective registries, `CanIdPacketComparator` registers in the packet comparator registry, and `CanSocketCanPcapRecorderHelper` registers as a `PcapRecorder` helper. Core `common/` code requires no CAN-specific switch or header ([AR-EXT-NOCORE](../rule/architecture.md#ar-ext-nocore)).
- **Queueing vs MAC control.** `CanInterface` separates egress buffering and priority ordering (`PacketQueue` + `CanIdPacketComparator`) from channel access and error confinement (`CanMac`). `CanMac` pulls at most one active `currentTxFrame` through `IActivePacketSink`, and ingress packets bypass `PacketQueue` directly from `CanMac` to `upperLayerOut` (through optional `ingressTC`). Because of this split, a user can plug in an `egressTC` shaper or a custom `IPacketQueue` without modifying `CanMac`.
- **MAC vs PHY timing and fault injection.** `CanMac` owns protocol framing, acceptance filtering, retry/one-shot policy, and ISO 11898-1:2024 Clause 8.1.4 error confinement. `CanPhy` owns transceiver bitrates, bit-stuffing duration mode, and deterministic/random fault and overload schedules. `CanMac` never computes stuffed frame durations or inspects fault schedules; `CanPhy` stamps `frameDuration`, `ifsDuration`, and `bitErrorInjected` onto `CAN_SIG_ARB_BID` as the bid crosses the transceiver.
- **Event-driven medium abstraction in `CanBus`.** `CanBus` models the shared wired-AND medium at frame-event granularity rather than scheduling one simulation event per bit. It owns `BusPhase`, port participation (`portActive`), arbitration resolution across `arbitrationWindow`, post-arbitration collision detection among tied co-winners, wired-AND ACK aggregation across active peers, and deterministic active error/overload flag superposition.

## 3. Every state contract includes readiness and lifetime

Catalog definitions in `CanBitTiming` and `can::protocol` are stateless and immutable; they are ready before initialization and survive all lifecycle transitions.

Module readiness follows INET's multi-stage initialization order ([AR-LIFE-STAGES](../rule/architecture.md#ar-life-stages)) so each layer's dependencies are ready before first use without depending on sibling traversal order:

```mermaid
sequenceDiagram
    participant Bus as CanBus
    participant Phy as CanPhy
    participant Iface as CanInterface
    participant Mac as CanMac
    participant App as CanApp

    Note over Bus,App: Stage 0: INITSTAGE_LOCAL
    Bus->>Bus: parse params, size portActive/portHasRxFaultSchedule, alloc timers
    Phy->>Phy: parse bitrates, stuffingMode, fault/overload schedules
    opt rxErrorFrameSchedule non-empty
        Phy-->>Bus: CAN_SIG_PORT_CONFIG (queued in FES for t=0)
    end
    Mac->>Mac: parse params, acceptanceFilter, resolve txQueue, alloc timers
    App->>App: parse params, alloc sendTimer

    Note over Iface,Mac: INITSTAGE_NETWORK_INTERFACE_CONFIGURATION
    Iface->>Iface: register NetworkInterface in InterfaceTable
    Mac->>Iface: configureNetworkInterface() (datarate, mtu=2048, broadcast)

    Note over Mac,Bus: INITSTAGE_LINK_LAYER
    Mac->>Mac: registerService(can::protocol)
    Mac->>Phy: handleStartOperation -> CAN_SIG_REJOIN
    Phy-->>Bus: CAN_SIG_REJOIN (queued in FES for t=0)

    Note over App: INITSTAGE_APPLICATION_LAYER
    App->>App: resolve interfaceId, registerProtocol(can/isotp), arm sendTimer
```

Operational lifetime is owned by `CanApp` (`ClockUserModuleMixin<ApplicationBase>`) and `CanMac` (`MacProtocolBase`), both implementing `ILifecycle` ([AR-LIFE-OPERATIONS](../rule/architecture.md#ar-life-operations)). `CanPhy` and `CanBus` do not implement `ILifecycle`; instead, `CanMac` translates operational stop/crash into `CAN_SIG_WITHDRAW`, translates operational start into `CAN_SIG_REJOIN` + `CAN_SIG_PORT_CONFIG`, and reports `CAN_BUS_OFF` / `CAN_ERROR_ACTIVE` transitions via `CAN_SIG_PORT_CONFIG`.

For example, if `LifecycleController` crashes Node B while Node A is transmitting on a two-node bus, Node B's `CanMac::handleCrashOperation` immediately sends `CAN_SIG_WITHDRAW`. `CanBus` sets `portActive[B] = false` so Node B no longer counts as an eligible ACK peer; at the ACK slot, `countEligibleAckReceivers()` returns `0`, and Node A receives `CAN_SIG_ACK_ERROR`. If Node A itself had been the sole transmitter and crashed mid-frame, `CanBus` cancels `ackSlotTimer`/`frameEndTimer`/`errorAbortTimer` and pending `arbLostTimers`, deletes `activeFrame`, returns to `IDLE`, broadcasts `CAN_SIG_BUS_IDLE` to remaining nodes, and re-arms `idleRecessiveTimer` if any Bus-Off port is active.

Transient frame and timer lifetimes remain local to their owners: `CanMac` owns `currentTxFrame`, `rxBuffer`, `suspendTimer`, and `rxDrainTimer`; `CanPhy` owns `overloadBurstTimer`; `CanBus` owns `activeFrame`, `pendingBids`, `arbLostTimers`, and its seven phase/recovery timers (`arbTimer`, `ackSlotTimer`, `frameEndTimer`, `errorAbortTimer`, `errorEndTimer`, `ifsTimer`, `idleRecessiveTimer`). Destructors cancel and delete every owned timer and buffered frame.

## 4. Derived state follows its inputs

Every derived value in the CAN model is computed deterministically from its authoritative inputs and has no independent writable authority:

| Derived value | Authoritative inputs | Derivation point | Lifetime |
| --- | --- | --- | --- |
| **Queue priority order** | `CanReq` (or `CanFrameHeader`) on queued packets | `CanIdPacketComparator` → `CanBitTiming::compareArbitrationPriority` | Evaluated on queue insertion and comparison |
| **Frame duration and IFS** | `CanFrameHeader`, payload bytes, `nominalBitrate`, `fdDataBitrate`, `xlDataBitrate`, `stuffingMode` | `CanPhy` → `CanBitTiming::computeFrameDuration` on each `CAN_SIG_ARB_BID` | Carried on that `CanSignal` for one arbitration/transmission attempt |
| **Tied-winner collision offset** | Encapsulated `CanFrameHeader` + payload of tied co-winners and their data-phase bitrates | `CanBus::resolveArbitration` → `CanBitTiming::buildFrameBitstream` and `computeBitOffsetTime` | Used only to arm `errorAbortTimer` for that tied round |
| **CAN FD `ESI` header flag** | `CanReq::getEsi()` (`currentTxRequestedEsi`) and `CanMac::errorState == CAN_ERROR_PASSIVE` | `CanMac::encapsulate` and `CanMac::tryStartArbitration` | Re-synchronized on every retransmission bid while preserving explicit `CanReq::esi` |
| **`CanMac::errorState`** | `CanMac::tec` and `CanMac::rec` (`tec > 255` → `CAN_BUS_OFF`; `tec >= 128 \|\| rec >= 128` → `CAN_ERROR_PASSIVE`; else `CAN_ERROR_ACTIVE`) | `CanMac::updateErrorState` after every TEC/REC update (and reset to `CAN_ERROR_ACTIVE` with `tec = rec = 0` after 128 × 11 recessive bits via `CAN_SIG_RECESSIVE_SEQ`) | Valid until next counter update or Bus-Off recovery |
| **SocketCAN PCAP record bytes** | `CanFrameHeader` + payload bytes | `CanFrameHeaderSerializer` and `CanSocketCanPcapRecorderHelper::tryConvertToLinkType` (`16 B` CC, `72 B` FD, `12 + L B` XL) | Transient converted `Packet` for one PCAP write |

Re-deriving state on transition prevents stale wire metadata. For example, suppose Node A encapsulates a CAN FD frame while `CAN_ERROR_ACTIVE`, so `CanFrameHeader.esi` is initially `false`. After repeated transmission errors push `TEC` to `128`, Node A transitions to `CAN_ERROR_PASSIVE`. Before sending the next `CAN_SIG_ARB_BID` for that same `currentTxFrame`, `CanMac::tryStartArbitration` re-evaluates `currentTxRequestedEsi || (errorState == CAN_ERROR_PASSIVE)` and updates `CanFrameHeader.esi` to `true`, preserving any explicit `CanReq::esi` while ensuring peers observe the controller's current error state on the wire.

## 5. Signals announce completed facts to independent listeners

The CAN model strictly separates protocol control messages from OMNeT++ `simsignal_t` notifications ([AR-COM-NOTIFY](../rule/architecture.md#ar-com-notify), [D-OBSERVE](decisions.md#d-observe)). Every `CanSignal` packet crossing `mac ↔ phy ↔ bus` is an explicit protocol message on wired gates. No CAN module depends on an observer for arbitration, timing or error confinement.

After a successful transmission or internal loopback, the MAC publishes the completed packet’s tree ID. ISO-TP listens at the containing node and matches only its pending frame. It can then start a peer timeout or measure separation from completion of a Consecutive Frame. The MAC requires no reply and does not depend on listener order. A grant received before local confirmation leaves the original transmission deadline intact.

```mermaid
flowchart LR
    subgraph ControlPlane["Protocol Message Plane (wired gates)"]
        M1["CanApp / IsoTp"] <-->|"Packet + CanReq/CanInd"| M2["CanMac"]
        M2 <-->|"CanSignal"| M3["CanPhy"]
        M3 <-->|"CanSignal"| M4["CanBus"]
    end

    subgraph ObserverPlane["Observer Signal Plane (simsignal_t, zero behavioral feedback)"]
        STAT["OMNeT++ @statistic recorders"]
        PCAP["PcapRecorder + CanSocketCanPcapRecorderHelper"]
    end

    M2 -.->|"canTransmissionConfirmed (ISO-TP only)"| M1
    M1 -.->|"packetSent, packetReceived"| STAT
    M2 -.->|"canArbitrationLost, canErrorStateChanged, canTecChanged, canRecChanged, packetDropped, packetSentToUpper"| STAT
    M2 -.->|"packetSentToLower, packetReceivedFromLower"| PCAP
    M2 -.->|"packetSentToLower, packetReceivedFromLower"| STAT
    M4 -.->|"packetReceived"| STAT
```

| Signal | Publisher | Emission condition | Consumers |
| --- | --- | --- | --- |
| `packetSent`, `packetReceived` | `CanApp` | Application sends or receives a packet | `@statistic` |
| `canTransmissionConfirmed` | `CanMac` | Successful transmission or internal loopback | `IsoTp` |
| `packetSentToLower` | `CanMac` | `CAN_SIG_ARB_WON` confirms transmission start while `CanFrameHeader` is still attached | `@statistic`, `PcapRecorder` |
| `packetReceivedFromLower` | `CanMac` | `CAN_SIG_DATA_FRAME` arrives, before `CanAcceptanceFilter` and decapsulation | `@statistic`, `PcapRecorder` |
| `packetSentToUpper` | `CanMac` (via `LayeredProtocolBase::sendUp`) | Accepted frame is decapsulated and sent up | `@statistic` |
| `packetDropped` | `CanMac` | Direct upper-packet overflow, `oneShotMode` drop on arbitration loss or error, or `CAN_BUS_OFF` drop | `@statistic` |
| `canArbitrationLost` | `CanMac` | `CAN_SIG_ARB_LOST` arrives | `@statistic` |
| `canTecChanged`, `canRecChanged` | `CanMac` | `tec` or `rec` changes value, or resets on Bus-Off recovery | `@statistic` |
| `canErrorStateChanged` | `CanMac` | `errorState` transitions in `updateErrorState()` or recovers from `CAN_BUS_OFF` | `@statistic` |
| `packetReceived` | `CanBus` | `finishDataFrame()` completes the data phase (including unacknowledged frames that result in an ACK error) | `@statistic` |

The PCAP tap points illustrate this contract: `CanMac` emits `packetSentToLower` only on `CAN_SIG_ARB_WON` (not on a lost `CAN_SIG_ARB_BID`) and emits `packetReceivedFromLower` before `CanAcceptanceFilter` runs. As a result, a `PcapRecorder` attached to `CanNode` records every valid frame that actually appeared on the bus—matching a real CAN bus analyzer—while adding or removing `PcapRecorder` has zero effect on arbitration, timing, or error confinement. Each publisher updates its own state before emitting a signal so listeners always observe a committed state.
