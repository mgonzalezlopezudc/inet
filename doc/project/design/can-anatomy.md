# What the INET CAN model is made of

> **Kind:** design · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [node-anatomy.md](node-anatomy.md), [protocol-anatomy.md](protocol-anatomy.md), [packet-anatomy.md](packet-anatomy.md)

This document maps the parts of the INET Controller Area Network (CAN) model, the responsibility of each part, and how those parts communicate at run time, during initialization, and during node lifecycle operations. It covers Classical CAN (CBFF and CEFF), CAN FD (FBFF and FEFF), and CAN XL per ISO 11898-1:2024 as implemented in the repository. It is a developer reference to the codebase rather than a user tutorial.

The scope covers four subtrees: `src/inet/node/can/`, `src/inet/applications/canapp/`, `src/inet/linklayer/can/`, and `src/inet/physicallayer/wired/can/`. `CanNode` also exposes an optional `isotp` protocol-layer slot backed by `src/inet/transportlayer/isotp/` and `src/inet/transportlayer/contract/isotp/`; this document describes the CAN side of that boundary and does not inventory ISO-TP internals.

**Path conventions.** `node/` means `src/inet/node/can/`. `app/` means `src/inet/applications/canapp/`. `common/` means `src/inet/linklayer/can/common/`. `contract/` means `src/inet/linklayer/can/contract/`. `mac/` means `src/inet/linklayer/can/mac/`. `phy/` means `src/inet/physicallayer/wired/can/`. A *module* is a NED module with a C++ class. An *object* or *helper* is a plain C++ class owned by a module or registered with an INET registry. Interface names start with `I`.

## 1. The node, interface, and bus at a glance

A CAN network connects one or more `CanNode` compound modules (`node/CanNode.ned`) to a shared `CanBus` module (`phy/CanBus.ned`) through bidirectional `cang` and `phys` gates. Rather than simulating individual bit-level voltage transitions across a wired-AND cable, INET models the shared bus as a central event-driven `CanBus` module that resolves priority arbitration, ACK aggregation, and error/overload superposition at frame-event granularity while preserving exact ISO 11898-1:2024 bit-level arbitration order and stuffed frame durations.

Each `CanNode` holds an `InterfaceTable`, optional `PcapRecorder` instances, generic `IApp` slots defaulting to `CanApp`, two `MessageDispatcher` modules (`at` and `li`), an optional `isotp` layer between them, and one or more `CanInterface` compound modules (`src/inet/linklayer/can/CanInterface.ned`). Inside `CanInterface`, optional traffic conditioners surround a priority `PacketQueue`, `CanMac`, and `CanPhy`.

```mermaid
flowchart TD
    subgraph Node["CanNode (extends NodeBase)"]
        IFT["interfaceTable: InterfaceTable"]
        PCAP["pcapRecorder[]: PcapRecorder (optional)"]
        APP["app[]: IApp (default CanApp)"]
        AT["at: MessageDispatcher"]
        ISOTP["isotp: IProtocolLayer (optional)"]
        LI["li: MessageDispatcher"]

        subgraph NIC["can[i]: CanInterface (extends NetworkInterface)"]
            ETC["egressTC: ITrafficConditioner (optional)"]
            ITC["ingressTC: ITrafficConditioner (optional)"]
            Q["queue: IPacketQueue (CanIdPacketComparator)"]
            MAC["mac: CanMac (owns CanAcceptanceFilter)"]
            PHY["phy: CanPhy"]
        end

        APP <-->|"Packet + CanReq/CanInd or IsoTpReq/IsoTpInd"| AT
        AT <-->|"if !exists(isotp)"| LI
        AT <-->|"if exists(isotp)"| ISOTP
        ISOTP <-->|"Packet + CanReq/CanInd"| LI
        LI -->|"upperLayerIn"| ETC
        ETC --> Q
        LI -->|"if !exists(egressTC)"| Q
        Q -->|"pull (IActivePacketSink)"| MAC
        MAC -->|"upperLayerOut"| ITC
        ITC --> LI
        MAC -->|"if !exists(ingressTC)"| LI
        MAC <-->|"CanSignal (bids, frames, errors, withdraw/rejoin)"| PHY
    end

    BUS["CanBus (shared medium, port[])"]
    OTHER["Other CanNode instances"]

    PHY <-->|"phys <-> cang[i] <-> port[k] (CanSignal)"| BUS
    BUS <-->|"port[j] (CanSignal)"| OTHER
    MAC -.->|"packetSentToLower / packetReceivedFromLower"| PCAP
```

### 1.1 `CanNode` submodules

| Slot | Default type | Replaceable | Responsibility |
| --- | --- | --- | --- |
| `interfaceTable` | `InterfaceTable` | no | Holds the node's `NetworkInterface` entries so apps and dispatchers resolve `can0`, `can1`, and so on by name or ID. |
| `pcapRecorder[]` | `PcapRecorder` | no (count `numPcapRecorders`, defaults to `1` when `recordPcap` is true) | Subscribes to `packetSentToLower` and `packetReceivedFromLower` on `can[*]` and writes LINKTYPE_CAN_SOCKETCAN (DLT 227) captures via `CanSocketCanPcapRecorderHelper`. |
| `app[]` | `CanApp` | yes (`like IApp`) | Generates periodic or burst CAN traffic, replies to matching RTR frames when enabled, or targets ISO-TP. |
| `at` | `MessageDispatcher` | no | Dispatches packets between applications and `isotp` (or directly to `li` when `isotp` is omitted) by `DispatchProtocolReq` and protocol registrations. |
| `isotp` | omitted (`""`) | yes (`like IProtocolLayer`) | Optional ISO 15765-2 transport layer inserted between `at` and `li` when its `typename` is non-empty. |
| `li` | `MessageDispatcher` | no | Dispatches link-layer packets between `at`/`isotp` and the `can[]` interfaces by `DispatchProtocolReq` and `InterfaceReq`. |
| `can[]` | `CanInterface` | yes (`like ICanInterface`) | Network interface instances, sized to `sizeof(cang)` (defaults to `numCanInterfaces = 1`). |

### 1.2 `CanInterface` submodules

| Slot | Default type | Replaceable | Responsibility |
| --- | --- | --- | --- |
| `egressTC` | omitted (`""`) | yes (`like ITrafficConditioner`) | Optional egress conditioning ahead of `queue`. |
| `ingressTC` | omitted (`""`) | yes (`like ITrafficConditioner`) | Optional ingress conditioning after `mac`. |
| `queue` | `PacketQueue` | yes (`like IPacketQueue`) | Buffers outbound packets in strict on-wire CAN arbitration priority order using `inet::can::CanIdPacketComparator` (`packetCapacity = 1000`). |
| `mac` | `CanMac` | yes (`like ICanMac`) | Encapsulates/decapsulates `CanFrameHeader`, drives CSMA/CR arbitration bidding and retries, applies `CanAcceptanceFilter`, and runs ISO 11898-1:2024 Clause 8.1.4 error confinement. |
| `phy` | `CanPhy` | yes (`like ICanPhy`) | Stamps nominal/FD/XL bitrates and frame/IFS durations onto `CanSignal` messages, handles optional TX/RX fault and overload schedules, and bridges `mac` to `CanBus`. |

Parameter fan-out keeps interface configuration aligned without repeating settings in every submodule: `CanNode` sets `*.interfaceTableModule = default(absPath(".interfaceTable"))` and configures `pcapRecorder[*]` for protocol `"can"` and helper `"inet::can::CanSocketCanPcapRecorderHelper"`. `CanInterface` fans out `*.interfaceTableModule` and propagates its `bitrate` parameter (default `500kbps`) to both `mac.bitrate` and `phy.nominalBitrate`.

## 2. The means of communication

The CAN model uses seven communication mechanisms. Unlike the IEEE 802.11 model, CAN has no shared MIB module and no callback interfaces between MAC submodules; layer boundaries rely on packets with tags, the queueing pull contract, and `CanSignal` messages.

| Means | In the code | Used for |
| --- | --- | --- |
| **Packet on a gate** | `send(packet, ...)` with tags (`CanReq`, `CanInd`, `DispatchProtocolReq`, `InterfaceReq`, `InterfaceInd`, `PacketProtocolTag`) ([D-TAGS](decisions.md#d-tags)) | `CanApp` ↔ `at` ↔ (`isotp`) ↔ `li` ↔ `CanInterface` (`egressTC`/`queue`/`mac`/`ingressTC`) |
| **Queueing pull contract** | `CanMac` implements `IActivePacketSink`; `PacketQueue` notifies `handleCanPullPacketChanged` and `CanMac` pulls with `txQueue->pullPacket(...)` ([D-QUEUEING](decisions.md#d-queueing)) | `queue` → `CanMac` |
| **`CanSignal` packet on a gate** | `CanSignal` (`phy/CanSignal.msg`) carrying `CanSignalType`, timing fields, fault flags, and optionally an encapsulated `Packet` | `CanMac` ↔ `CanPhy` ↔ `CanBus` |
| **Direct typed call** | `IInterfaceTable::findInterfaceByName`, `CanBitTiming::*` static helpers, `CanAcceptanceFilter::accepts` ([D-DIRECT](decisions.md#d-direct)) | Interface lookup in `CanApp`, timing/CRC/priority calculations in `CanApp`/`CanIdPacketComparator`/`CanMac`/`CanPhy`/`CanBus`, filtering in `CanMac` |
| **Protocol registration** | `registerProtocol` (`CanApp`) and `registerService` (`CanMac`) via `IProtocolRegistrationListener` | Wiring `at` and `li` `MessageDispatcher` tables without hardcoded gate indices |
| **Signal** | `emit` on `@signal` declarations ([D-OBSERVE](decisions.md#d-observe)) | Statistics collection (`canArbitrationLost`, `canErrorStateChanged`, `canTecChanged`, `canRecChanged`, packet counts) and `PcapRecorder` capture (`packetSentToLower`, `packetReceivedFromLower`) |
| **Self-message timer** | `scheduleAt` / `scheduleAfter` on module-owned `cMessage` / `ClockEvent` instances | `CanApp::sendTimer` and RTR reply timers, `CanMac::suspendTimer` and `rxDrainTimer`, `CanPhy::overloadBurstTimer`, and `CanBus`'s seven phase/recovery timers (`arbTimer`, `ackSlotTimer`, `frameEndTimer`, `errorAbortTimer`, `errorEndTimer`, `ifsTimer`, `idleRecessiveTimer`) plus cancellable `arbLostTimers` |

## 3. The parts and their responsibilities

The class diagram below shows the primary C++ module and helper classes, their INET base classes and interfaces, ownership, and key collaborations.

```mermaid
classDiagram
    class ApplicationBase
    class MacProtocolBase
    class SimpleModule
    class IMacProtocol {
        <<interface>>
    }
    class IActivePacketSink {
        <<interface>>
        +getProvider(gate) IPassivePacketSource
        +handleCanPullPacketChanged(gate)
    }
    class IPassivePacketSource {
        <<interface>>
        +canPullSomePacket(gate) bool
        +pullPacket(gate) Packet
    }

    class CanApp {
        -CanFrameFormat frameFormat
        -uint32_t canId
        -bool rtr
        -bool autoReplyRtr
        -bool useIsoTp
        -cMessage* sendTimer
        +handleMessageWhenUp(msg)
        #sendCanFrame(overrideRtr, rtrVal)
    }

    class CanMac {
        -MacTxState txState
        -bool busBusy
        -int tec
        -int rec
        -CanErrorState errorState
        -bool oneShotMode
        -cMessage* suspendTimer
        -int busOffRecessiveSeqCount
        -cMessage* rxDrainTimer
        #tryStartArbitration()
        #encapsulate(packet)
        #handleReceivedFrame(frame, rxBitrate)
        #updateErrorState()
    }

    class CanAcceptanceFilter {
        -vector~Rule~ rules
        +parseRules(spec)
        +accepts(header) bool
    }

    class CanPhy {
        -bps nominalBitrate
        -bps fdDataBitrate
        -bps xlDataBitrate
        -CanStuffingMode stuffingMode
        -double frameErrorRate
        -cMessage* overloadBurstTimer
        #handleMessage(msg)
        #shouldInjectError() bool
    }

    class CanBus {
        -BusPhase phase
        -simtime_t arbitrationWindow
        -bps nominalBitrate
        -vector~bool~ portActive
        -map~int, CanSignal~ pendingBids
        -CanSignal *activeFrame
        #resolveArbitration()
        #finishDataFrame()
        #startErrorOrOverload(...)
    }

    class CanBitTiming {
        <<utility>>
        +dlcToLength(format, dlc) uint16_t
        +lengthToDlc(format, len) uint16_t
        +compareArbitrationPriority(a, b) int
        +buildFrameBitstream(header, payload, stuffing) CanFrameBitstream
        +computeFrameDuration(...) CanFrameDuration
    }

    ApplicationBase <|-- CanApp
    MacProtocolBase <|-- CanMac
    IMacProtocol <|.. CanMac
    IActivePacketSink <|.. CanMac
    SimpleModule <|-- CanPhy
    SimpleModule <|-- CanBus

    CanMac *-- CanAcceptanceFilter : owns
    CanMac --> IPassivePacketSource : pulls from txQueue
    CanApp ..> CanBitTiming : uses
    CanMac ..> CanBitTiming : uses
    CanPhy ..> CanBitTiming : uses
    CanBus ..> CanBitTiming : uses
```

### 3.1 Node and application

| Part | Files | Responsibility |
| --- | --- | --- |
| `CanNode` | `node/CanNode.ned` | Compound ECU node extending `NodeBase`. Composes `InterfaceTable`, optional `PcapRecorder`, `app[]`, `at`, optional `isotp`, `li`, and `can[]`. |
| `CanApp` | `app/CanApp.{ned,h,cc}` | Extends `ApplicationBase`. Periodically emits CAN packets (`sendTimer`, `startTime`, `stopTime`, `sendInterval`, `sendCount`) tagged with `CanReq` (or `IsoTpReq` when `useIsoTp` is true), counts received packets, and optionally answers received Remote frames (`autoReplyRtr`) matching its `canId` with a Data frame (`rtr = false`). |

### 3.2 Common protocol artifacts

| Part | Files | Responsibility |
| --- | --- | --- |
| `can::protocol` | `common/CanProtocol.{h,cc}` | Self-registers `const Protocol protocol("can", "CAN", Protocol::LinkLayer)` in `inet::Protocol` without editing core `Protocol.h`. |
| `CanFrameHeader` | `common/CanFrameHeader.msg` | `FieldsChunk` (`8 B` for Classical CAN and CAN FD, `12 B` for CAN XL) storing `CanFrameFormat`, `canId`, flags (`rtr`, `ide`, `fdf`, `brs`, `esi`, `err`, `xlf`, `sec`, `rrs`), CAN XL fields (`sdt`, `vcid`, `af`), `dlc`, `payloadLength`, `headerCrc`, and `crc`. Also defines `CanFrameFormat` and `CanErrorState`. |
| `CanTag` | `common/CanTag.msg` | Defines `CanErrorType`, `CanTag`, `CanReq` (upper → MAC), `CanInd` (MAC → upper, adding `acked` and `rxBitrate`), and `CanErrorInd` (declared for controller/bus error reporting). |
| `CanBitTiming` | `common/CanBitTiming.{h,cc}` | Stateless helper class implementing ISO 11898-1:2024 DLC↔length mapping, MSB-first arbitration bit sequences and priority comparison (`CanArbitrationKey`), dynamic and fixed bit stuffing, CRC-15 / CRC-17 / CRC-21 / PCRC-13 / FCRC-32, full on-wire bitstream construction (`CanFrameBitstream`), bit-offset timing, and analytical or exact frame duration computation (`CanFrameDuration`, `CanStuffingMode`). |
| `CanIdPacketComparator` | `common/CanIdPacketComparator.{h,cc}` | Registers `compareCanPackets` with `Register_Packet_Comparator_Function`. Extracts `CanArbitrationKey` from `CanReq` (or an already-encapsulated `CanFrameHeader`) and delegates to `CanBitTiming::compareArbitrationPriority` so `PacketQueue` dequeues the highest-priority frame first. |
| `CanFrameHeaderSerializer` | `common/CanFrameHeaderSerializer.{h,cc}` | Registers with `ChunkSerializerRegistry`. Serializes and deserializes `CanFrameHeader` to/from SocketCAN DLT 227 wire format (`8 B` CC/FD header or `12 B` CAN XL header, including `len8_dlc` for Classical CAN). |
| `CanProtocolDissector` | `common/CanProtocolDissector.{h,cc}` | Registers for `&can::protocol`. Pops `CanFrameHeader`, visits it, and hands remaining payload bytes to `&Protocol::unknown`. |
| `CanProtocolPrinter` | `common/CanProtocolPrinter.{h,cc}` | Registers for `&can::protocol`. Formats frame variant, hex ID, payload length, and active flags (`RTR`, `BRS`, `ESI`, `vcid`, `sdt`) for packet logs and Qtenv. |
| `CanSocketCanPcapRecorderHelper` | `common/CanSocketCanPcapRecorderHelper.{h,cc}` | Registers with `Register_Class` for `PcapRecorder`. Maps `can::protocol` to `LINKTYPE_CAN_SOCKETCAN` and converts frames by padding Classical CAN records to `16 B` (`struct can_frame`), CAN FD records to `72 B` (`struct canfd_frame`), and leaving CAN XL records at `12 + payloadLength` bytes. |

The class diagram below shows the packet header, metadata tags, physical-layer signal, and INET packet-tooling classes registered for `can::protocol`.

```mermaid
classDiagram
    class FieldsChunk
    class TagBase
    class cPacket
    class FieldsChunkSerializer
    class ProtocolDissector
    class ProtocolPrinter
    class PcapRecorderIHelper {
        <<interface>>
    }

    class CanFrameHeader {
        +CanFrameFormat frameFormat
        +uint32_t canId
        +bool rtr
        +bool ide
        +bool fdf
        +bool brs
        +bool esi
        +bool xlf
        +uint8_t sdt
        +uint8_t vcid
        +uint32_t af
        +uint16_t dlc
        +uint16_t payloadLength
    }

    class CanTag {
        +CanFrameFormat frameFormat
        +uint32_t canId
        +bool rtr
        +bool brs
        +bool esi
        +uint8_t sdt
        +uint8_t vcid
        +uint32_t af
        +uint16_t dlc
    }

    class CanReq
    class CanInd {
        +bool acked
        +bps rxBitrate
    }
    class CanErrorInd {
        +CanErrorType errorType
        +CanErrorState errorState
        +int tec
        +int rec
    }

    class CanSignal {
        +CanSignalType signalType
        +CanFrameFormat frameFormat
        +uint32_t canId
        +bps nominalBitrate
        +bps fdDataBitrate
        +bps xlDataBitrate
        +simtime_t frameDuration
        +simtime_t ifsDuration
        +bool activeErrorFlag
        +bool bitErrorInjected
        +CanErrorType errorType
    }

    class CanFrameHeaderSerializer {
        #serializeFields(stream, chunk)
        #deserializeFields(stream, typeInfo)
    }
    class CanProtocolDissector {
        +dissect(packet, protocol, callback)
    }
    class CanProtocolPrinter {
        +print(chunk, protocol, options, context)
    }
    class CanSocketCanPcapRecorderHelper {
        +protocolToLinkType(protocol) PcapLinkType
        +tryConvertToLinkType(...) Packet
    }

    FieldsChunk <|-- CanFrameHeader
    TagBase <|-- CanTag
    CanTag <|-- CanReq
    CanTag <|-- CanInd
    TagBase <|-- CanErrorInd
    cPacket <|-- CanSignal

    FieldsChunkSerializer <|-- CanFrameHeaderSerializer
    ProtocolDissector <|-- CanProtocolDissector
    ProtocolPrinter <|-- CanProtocolPrinter
    PcapRecorderIHelper <|.. CanSocketCanPcapRecorderHelper

    CanFrameHeaderSerializer ..> CanFrameHeader : serializes
    CanProtocolDissector ..> CanFrameHeader : dissects
    CanProtocolPrinter ..> CanFrameHeader : formats
    CanSocketCanPcapRecorderHelper ..> CanFrameHeader : pads for SocketCAN
```

**How arbitration priority works across formats.** `CanBitTiming::compareArbitrationPriority` does not compare integer `canId` values directly; instead, it builds each frame's MSB-first on-wire arbitration bit sequence (`0` = dominant wins over `1` = recessive) per ISO 11898-1:2024 Clauses 6.6.17.4 and 6.6.17.5. For example, when four frames share the same 11-bit base ID prefix `0x100`, their on-wire priority order is:

1. **CBFF Data (`0x100`, `RTR=0`)**: `[0x100] 0 (RTR) 0 (IDE) 0 (r0)` — wins over all three below.
2. **FBFF (`0x100`)**: `[0x100] 0 (RRS) 0 (IDE) 1 (FDF) 0 (res)` — loses to CBFF Data at the `r0`/`FDF` bit, but beats CAN XL at `res`/`XLF`.
3. **CAN XL (`0x100`)**: `[0x100] 0 (RRS) 0 (IDE) 1 (FDF) 1 (XLF)` — beats CBFF Remote and Extended frames because `RRS=0` beats `RTR=1` and `SRR=1`.
4. **CBFF Remote (`0x100`, `RTR=1`)**: `[0x100] 1 (RTR) 0 (IDE) 0 (r0)` — beats an Extended frame with base bits `0x100` (such as CEFF `0x04000001`, whose upper 11 bits are `0x100`) at the `IDE` bit (`0` vs `1`).

Both `CanIdPacketComparator` (inside `PacketQueue`) and `CanBus::resolveArbitration` (on the shared medium) call this exact function, so local queue dequeue order always matches on-wire bus priority.

### 3.3 Interface and MAC

| Part | Files | Responsibility |
| --- | --- | --- |
| `CanInterface` | `src/inet/linklayer/can/CanInterface.ned`, `contract/ICanInterface.ned` | Compound `NetworkInterface` wiring optional `egressTC`/`ingressTC`, `queue`, `mac`, and `phy`. |
| `CanAcceptanceFilter` | `mac/CanAcceptanceFilter.{h,cc}` | Plain C++ object owned by `CanMac`. Parses comma/semicolon-separated `id/mask` or CAN XL `id/mask@vcid/vcidMask:af/afMask` rules and evaluates SocketCAN mask matching `(rxId & mask) == (id & mask)`. An empty rule list accepts every frame (promiscuous). |
| `CanMac` | `mac/CanMac.{ned,h,cc}`, `contract/ICanMac.ned` | Extends `MacProtocolBase`, implements `IMacProtocol` and `IActivePacketSink`. Pulls (or peeks under `reselectOnRetry`) frames from `txQueue`, encapsulates `CanReq` into `CanFrameHeader`, coordinates arbitration bidding and retransmission (unless `oneShotMode` is true), preserves requested `ESI` while synchronizing CAN FD `ESI` with `errorState` on retries, supports `controllerCapability` (`canClassic`, `canFdTolerant`, `canFd`, `canXl`), `listenOnlyMode`, internal/external `loopbackMode`, bounded RX FIFO (`rxBufferCapacity`), acceptance filtering, TEC/REC error confinement (`CAN_ERROR_ACTIVE`, `CAN_ERROR_PASSIVE`, `CAN_BUS_OFF`), 8-bit Suspend Transmission (`suspendTimer` starting at `CAN_SIG_BUS_IDLE` after IFS), and bus-driven 128 × 11-recessive-bit Bus-Off recovery (`CAN_SIG_RECESSIVE_SEQ`). |

**Acceptance filter examples.** `CanMac.acceptanceFilter` accepts a list of rules where a frame passes if *any* rule matches. For example, `"0x200/0x7F0, 0x305"` accepts Classical or FD frames with IDs `0x200` through `0x20F` as well as exact ID `0x305` (an omitted mask defaults to `0x1FFFFFFF`). For CAN XL frames, `"0x100/0x7FF@0x02/0xFF:0x12340000/0xFFFF0000"` requires Priority ID `0x100`, `vcid == 0x02`, and upper 16 bits of the 32-bit Acceptance Field equal to `0x1234`.

`CanMac` tracks two coupled state machines: the transmit state (`MacTxState`) and the ISO 11898-1:2024 Clause 8.1.4 error confinement state (`CanErrorState`).

```mermaid
stateDiagram-v2
    state "CanMac TX State (MacTxState)" as TxSM {
        [*] --> IDLE
        IDLE --> BIDDING: tryStartArbitration() pulls frame & sends ARB_BID
        BIDDING --> TRANSMITTING: CAN_SIG_ARB_WON
        BIDDING --> WAITING_BUS_IDLE: CAN_SIG_ARB_LOST or error (!oneShotMode)
        BIDDING --> IDLE: CAN_SIG_ARB_LOST or error (oneShotMode) or BUS_OFF
        TRANSMITTING --> IDLE: CAN_SIG_TX_ACKED or BUS_OFF
        TRANSMITTING --> WAITING_BUS_IDLE: CAN_SIG_ACK_ERROR or ERROR_FRAME (!oneShotMode)
        TRANSMITTING --> IDLE: CAN_SIG_ACK_ERROR or ERROR_FRAME (oneShotMode)
        WAITING_BUS_IDLE --> IDLE: CAN_SIG_BUS_IDLE (then tryStartArbitration)
    }

    state "CanMac Error Confinement (CanErrorState)" as ErrSM {
        [*] --> CAN_ERROR_ACTIVE
        CAN_ERROR_ACTIVE --> CAN_ERROR_PASSIVE: TEC >= 128 or REC >= 128
        CAN_ERROR_PASSIVE --> CAN_ERROR_ACTIVE: TEC < 128 and REC < 128
        CAN_ERROR_PASSIVE --> CAN_BUS_OFF: TEC > 255 (send WITHDRAW, arm 128x11 bit timer)
        CAN_BUS_OFF --> CAN_ERROR_ACTIVE: 128 x 11 recessive bits via CAN_SIG_RECESSIVE_SEQ (TEC=0, REC=0)
    }
```

### 3.4 Physical layer and shared bus

| Part | Files | Responsibility |
| --- | --- | --- |
| `CanSignal` | `phy/CanSignal.msg` | OMNeT++ `packet` carrying `CanSignalType`, arbitration metadata, nominal/FD/XL bitrates, computed `frameDuration` and `ifsDuration`, error/fault metadata, and optionally an encapsulated `Packet`. |
| `CanPhy` | `phy/CanPhy.{ned,h,cc}`, `phy/ICanPhy.ned` | Extends `SimpleModule`. Owns `nominalBitrate`, `fdDataBitrate`, `xlDataBitrate`, `stuffingMode`, `sampleAlignedBrs`, fault injection (`frameErrorRate`, `faultModel` = `none`/`ber`/`burst`, `injectedErrorType`, `faultScope` = `bus`/`local`), deterministic 1-based TX/RX fault schedules (`errorFrameSchedule`, `rxErrorFrameSchedule`), `overloadFrameSchedule` / `overloadBurstCount`, and opt-in bit-timing parameters (`enableBitTimingCheck`, `timeQuanta`, `propSeg`, `phaseSeg1`, `phaseSeg2`, `sjw`, `oscillatorTolerance`). On egress `CAN_SIG_ARB_BID`, computes `frameDuration` and `ifsDuration` via `CanBitTiming::computeFrameDuration` and evaluates TX faults. On ingress `CAN_SIG_FRAME_START`, emits `CAN_SIG_RX_ERROR_IND` to `CanMac` on `rxErrorFrameSchedule` or local BER/burst faults. On ingress `CAN_SIG_DATA_FRAME`, optionally triggers `CAN_SIG_OVERLOAD_FRAME` bursts toward `CanBus` spaced by 14 nominal bit times. |
| `CanBus` | `phy/CanBus.{ned,h,cc}`, `phy/ICanBus.ned` | Extends `SimpleModule`. Event-driven shared wired CAN bus (`port[]`) without per-bit events. Collects simultaneous `CAN_SIG_ARB_BID` messages during `arbitrationWindow`, resolves CSMA/CR priority with `CanBitTiming::compareArbitrationPriority`, detects post-arbitration bitstream mismatches among tied co-winners using `CanBitTiming::buildFrameBitstream` and `computeBitOffsetTime`, enforces `controllerCapability` / Protocol Exception and opt-in propagation-delay / bit-timing checks, aggregates wired-AND ACKs at the ACK slot across eligible receivers (`countEligibleAckReceivers`), handles deterministic active/passive error and overload flag superposition (up to 12 dominant bits + 8 delimiter bits), enforces the 2-consecutive-overload limit, drives 11-recessive-bit notifications (`CAN_SIG_RECESSIVE_SEQ`) for Bus-Off ports, and broadcasts `CAN_SIG_BUS_IDLE` after the 3-bit Intermission (IFS). |

**Bit-stuffing modes and dual-bitrate timing in `CanPhy`.** Because CAN inserts a complement stuff bit after 5 consecutive identical bits, a frame's exact wire duration depends on its payload bytes. `CanPhy.stuffingMode` selects how `CanBitTiming::computeFrameDuration` accounts for dynamic stuff bits: `"exact"` (default) builds the full on-wire bitstream including CRC and counts every dynamic and fixed stuff bit; `"average"` estimates dynamic stuff bits as `round(rawLen / 20)`; `"worst-case"` uses the analytical upper bound `floor((rawLen - 1) / 4)`; and `"none"` omits dynamic stuff bits (fixed stuff bits in CAN FD CRC and CAN XL data phases are still included).

| Format | Arbitration & trailer bitrate | Data-phase bitrate | Stuffing in data phase | Example payload & wire timing (`500 kbps` / `2 Mbps` / `10 Mbps`, `none` dynamic stuffing) |
| --- | --- | --- | --- | --- |
| **Classical CAN (`CBFF`/`CEFF`)** | `nominalBitrate` | `nominalBitrate` (no switch) | Dynamic (5-bit rule) | 8 B CBFF: `47 + 64 = 111` nominal bits = `222 us` |
| **CAN FD (`FBFF`/`FEFF`, `BRS=1`)** | `nominalBitrate` | `fdDataBitrate` | Dynamic in ESI..Data; fixed (every 4 bits) in StuffCount+CRC | 64 B FBFF: `30` nominal bits (`60 us`) + `549` data bits (`274.5 us`) = `334.5 us` |
| **CAN XL (`XL`)** | `nominalBitrate` | `xlDataBitrate` | Fixed only (every 10 bits) | 128 B XL: `32` nominal bits (`64 us`) + `1255` data bits (`125.5 us`) = `189.5 us` |

```mermaid
stateDiagram-v2
    [*] --> IDLE
    IDLE --> ARBITRATION: first CAN_SIG_ARB_BID (arm arbTimer = arbitrationWindow)
    ARBITRATION --> IDLE: arbTimer with no remaining bids
    ARBITRATION --> DATA: resolveArbitration() picks winner(s)
    ARBITRATION --> ERROR_OVERLOAD: external CAN_SIG_ERROR_FRAME
    DATA --> IFS: frameEndTimer with active peers > 0 (deliver DATA_FRAME, TX_ACKED)
    DATA --> ERROR_OVERLOAD: frameEndTimer with 0 peers (ACK_ERROR)
    DATA --> ERROR_OVERLOAD: errorAbortTimer (tied mismatch or injected TX bit error)
    DATA --> ERROR_OVERLOAD: active CAN_SIG_ERROR_FRAME from receiver
    DATA --> IDLE: last active winner sends CAN_SIG_WITHDRAW (broadcast BUS_IDLE)
    ERROR_OVERLOAD --> IFS: errorEndTimer (14..20 nominal bits)
    IFS --> ERROR_OVERLOAD: CAN_SIG_OVERLOAD_FRAME (count < 2) or CAN_SIG_ERROR_FRAME
    IFS --> IDLE: ifsTimer (3 nominal bits, broadcast BUS_IDLE)
```

## 4. Communication paths

### 4.1 Upper layer, dispatchers, queue, and MAC

The diagram below traces how a packet's chunks and metadata tags transform as it travels from a sending `CanApp`, across `CanBus`, and up into a receiving `CanApp`.

```mermaid
flowchart LR
    A["CanApp (TX): BytesChunk + CanReq + DispatchProtocolReq + InterfaceReq"]
    Q["PacketQueue: ordered by CanIdPacketComparator (reads CanReq)"]
    M1["CanMac (TX): removes CanReq, prepends CanFrameHeader, sets PacketProtocolTag"]
    P1["CanPhy (TX): wraps Packet in CanSignal (ARB_BID + duration + IFS)"]
    B["CanBus: resolves arbitration, delivers DATA_FRAME to peers"]
    M2["CanMac (RX): filters, pops CanFrameHeader, adds CanInd + InterfaceInd"]
    A2["CanApp (RX): reads BytesChunk + CanInd"]

    A --> Q --> M1 --> P1 --> B --> M2 --> A2
```

**Egress.** `CanApp` constructs a `Packet` with a `BytesChunk` payload (omitted for RTR frames or zero length) tagged with `CreationTimeTag`. In direct CAN mode it attaches `CanReq`, `DispatchProtocolReq(&can::protocol)`, and `InterfaceReq(interfaceId)` and sends on `socketOut` to `at`, which forwards to `li` and into `can[i].upperLayerIn`. When `useIsoTp` is true, `CanApp` instead attaches `IsoTpReq` and `DispatchProtocolReq(&isotp::protocol)`, so `at` routes the packet to `isotp`, which segments it into CAN frames tagged with `CanReq` and sends them down through `li` to `can[i]`.

Inside `CanInterface`, the packet traverses optional `egressTC` and enters `queue` (`PacketQueue`). `PacketQueue` orders stored packets via `CanIdPacketComparator`, which reads `CanReq` (or `CanFrameHeader` if already encapsulated) and compares on-wire arbitration priority. When `queue` becomes non-empty, it calls `CanMac::handleCanPullPacketChanged`. If `CanMac` is `OPERATING`, not `busBusy`, not `CAN_BUS_OFF`, not `inSuspendTransmission`, and neither `BIDDING` nor `TRANSMITTING`, `tryStartArbitration` pulls the highest-priority packet from `txQueue`, calls `encapsulate` (which strips `CanReq`, validates payload length and the ISO 11898-1:2024 rule forbidding RTR on CAN FD/XL, prepends `CanFrameHeader`, and sets `PacketProtocolTag(&can::protocol)`), and sends a `CAN_SIG_ARB_BID` carrying a duplicate of `currentTxFrame` to `CanPhy`. If a packet is pushed directly into `CanMac::upperLayerIn` without a queue, `handleUpperPacket` accepts it into `currentTxFrame` when idle or drops it with `QUEUE_OVERFLOW` when busy.

**Ingress.** When `CanBus` delivers `CAN_SIG_DATA_FRAME` through `CanPhy` to `CanMac`, `CanMac` records `onRxSuccess`, emits `packetReceivedFromLower`, and tests `CanAcceptanceFilter::accepts` against the `CanFrameHeader`. Rejected frames are deleted. Accepted frames have `CanFrameHeader` popped, receive `CanInd` (including `acked = true` and `rxBitrate` chosen from nominal, FD data, or XL data bitrate), `PacketProtocolTag(&can::protocol)`, `DispatchProtocolReq(&can::protocol)`, and `InterfaceInd(interfaceId)`, and leave via `sendUp` through optional `ingressTC` to `li`. `li` dispatches by `can::protocol` to `isotp` (when present and registered) or through `at` to every `CanApp` that called `registerProtocol(can::protocol, ...)`.

### 4.2 MAC, PHY, and Bus

All traffic between `CanMac`, `CanPhy`, and `CanBus` travels as `CanSignal` messages. The table lists every `CanSignalType` that has active runtime producers and consumers.

| Signal type | Direction | Payload / key fields | Effect |
| --- | --- | --- | --- |
| `CAN_SIG_PORT_CONFIG` | `CanPhy` → `CanBus` | `nominalBitrate`, `hasRxFaultSchedule` | Opts a bus port into receiving `CAN_SIG_FRAME_START` notifications when `rxErrorFrameSchedule` is non-empty. |
| `CAN_SIG_ARB_BID` | `CanMac` → `CanPhy` → `CanBus` | Encapsulated `Packet`, `frameFormat`, `canId`, `rtr`; `CanPhy` adds bitrates, `frameDuration`, `ifsDuration`, `bitErrorInjected` | Enters arbitration on `CanBus`; rejected immediately with `CAN_SIG_ARB_LOST` if bus is busy. |
| `CAN_SIG_ARB_WON` | `CanBus` → `CanPhy` → `CanMac` | `nominalBitrate` | Moves `CanMac` to `TRANSMITTING`, sets `busBusy = true`, and emits `packetSentToLower`. |
| `CAN_SIG_ARB_LOST` | `CanBus` → `CanPhy` → `CanMac` | `nominalBitrate` | Sets `busBusy = true`, emits `canArbitrationLost`; drops `currentTxFrame` in `oneShotMode` or transitions to `WAITING_BUS_IDLE` to retry after IFS. |
| `CAN_SIG_FRAME_START` | `CanBus` → `CanPhy` | `frameFormat`, `canId`, `nominalBitrate` | Sent only to ports with `portHasRxFaultSchedule`; `CanPhy` increments `rxStartCount` and may send `CAN_SIG_RX_ERROR_IND` to `CanMac`. |
| `CAN_SIG_RX_ERROR_IND` | `CanPhy` → `CanMac` | `errorType` (`CAN_ERR_BIT`) | `CanMac` runs `onRxError()`, sets `localRxErrorReported`, and transmits `CAN_SIG_ERROR_FRAME` with `activeErrorFlag = (errorState == CAN_ERROR_ACTIVE)`. |
| `CAN_SIG_DATA_FRAME` | `CanBus` → `CanPhy` → `CanMac` | Encapsulated `Packet` and bitrates | Delivered to all error-free active receiver ports; `CanPhy` may also trigger an Overload burst on `CanBus`. |
| `CAN_SIG_TX_ACKED` | `CanBus` → `CanPhy` → `CanMac` | `nominalBitrate` | Deletes `currentTxFrame`, sets `IDLE`, runs `onTxSuccess()` (and arms 8-bit `suspendTimer` if Error Passive). |
| `CAN_SIG_ACK_ERROR` | `CanBus` → `CanPhy` → `CanMac` | `nominalBitrate` | Sent at the ACK slot (7 nominal bit times before EOF) when `countEligibleAckReceivers() == 0`; `CanMac` runs `onTxError(true, CAN_ERR_ACK, false)` (subject to ISO 11898-1:2024 Clause 8.1.4.2 c), Exception 1 when Error Passive). |
| `CAN_SIG_ERROR_FRAME` | `CanMac` ↔ `CanPhy` ↔ `CanBus` | `errorType`, `activeErrorFlag`, `isErrorDetector` | Aborts ongoing frame on `CanBus` (unless passive flag from a receiver, which only suppresses that port's delivery); superposes active flags up to 12 dominant bits; triggers `onTxError(false)` on transmitters and `onRxError()` on non-detector receivers. |
| `CAN_SIG_OVERLOAD_FRAME` | `CanPhy` → `CanBus` → `CanPhy` → `CanMac` | `activeErrorFlag`, `nominalBitrate` | Accepted by `CanBus` during `IFS` (up to 2 consecutive) or superposed during an overload flag; sets `busBusy = true` in `CanMac` without altering TEC/REC. |
| `CAN_SIG_BUS_IDLE` | `CanBus` → `CanPhy` → `CanMac` | `nominalBitrate` | Broadcast at end of IFS (or when last active winner withdraws); clears `busBusy` and triggers `tryStartArbitration()`. |
| `CAN_SIG_WITHDRAW` | `CanMac` → `CanPhy` → `CanBus` | — | Marks `portActive[i] = false` on `CanBus`, removes any pending bid, and aborts `DATA` if the last active winner withdrew. Sent on `CAN_BUS_OFF`, stop, or crash. |
| `CAN_SIG_REJOIN` | `CanMac` → `CanPhy` → `CanBus` | — | Marks `portActive[i] = true` on `CanBus` and arms `idleRecessiveTimer` if a Bus-Off port is present. Sent on operational start (`handleStartOperation`). |

### 4.3 Protocol registration, PCAP capture, and signals

`CanProtocol.cc` self-registers `inet::can::protocol` at static initialization. At `INITSTAGE_LINK_LAYER`, `CanMac` calls `registerService(can::protocol, gate(upperLayerInGateId), gate(upperLayerOutGateId))` so `li` knows which interface serves `can::protocol`. At `INITSTAGE_APPLICATION_LAYER`, each `CanApp` with `receiveEnabled` calls `registerProtocol` for either `isotp::protocol` or `can::protocol` on `socketOut`/`socketIn`.

Every OMNeT++ `simsignal_t` declared in the CAN modules is strictly observational—no CAN module subscribes to another CAN module's signals to drive control flow. `CanNode`'s optional `PcapRecorder` subscribes to `packetSentToLower` and `packetReceivedFromLower` emitted by `CanMac` (while `CanFrameHeader` is still at the front of the packet) and converts records via `CanSocketCanPcapRecorderHelper`. Because `packetReceivedFromLower` is emitted before `CanAcceptanceFilter`, a PCAP trace captures every valid frame received from the bus even if the local filter drops it. All other signals (`packetSent`, `packetReceived`, `packetSentToUpper`, `packetDropped`, `canArbitrationLost`, `canErrorStateChanged`, `canTecChanged`, `canRecChanged`) feed `@statistic` declarations only.

## 5. Services offered and used

| Part | Offers | Uses |
| --- | --- | --- |
| `CanNode` | `INetworkNode` (via `NodeBase`) | `IApp`, `IProtocolLayer` (optional `isotp`), `ICanInterface`, `IInterfaceTable`, `PcapRecorder` |
| `CanApp` | `IApp` (NED), `ILifecycle` (via `ApplicationBase`) | `IInterfaceTable`, `IProtocolRegistrationListener`, `CanBitTiming`, `CanReq`/`CanInd`, `IsoTpReq` |
| `CanInterface` | `ICanInterface` / `INetworkInterface` (NED) | `IInterfaceTable`, `ITrafficConditioner` (optional), `IPacketQueue`, `ICanMac`, `ICanPhy` |
| `CanMac` | `ICanMac` (NED), `IMacProtocol`, `IActivePacketSink`, `ILifecycle` (via `MacProtocolBase`) | `IPassivePacketSource` (`txQueue`), `IProtocolRegistrationListener`, `NetworkInterface`, `CanBitTiming`, `CanAcceptanceFilter`, `CanSignal` |
| `CanPhy` | `ICanPhy` (NED) | `CanBitTiming`, `CanSignal` |
| `CanBus` | `ICanBus` (NED) | `CanBitTiming`, `CanSignal` |
| `CanIdPacketComparator` | Registered packet comparator function | `CanBitTiming`, `CanReq`, `CanFrameHeader` |
| `CanFrameHeaderSerializer` | Registered `FieldsChunkSerializer` for `CanFrameHeader` | `CanBitTiming`, `CanFrameHeader` |
| `CanProtocolDissector` / `CanProtocolPrinter` | Registered dissector / printer for `can::protocol` | `CanFrameHeader`, `can::protocol` |
| `CanSocketCanPcapRecorderHelper` | `PcapRecorder::IHelper` | `CanFrameHeader`, `can::protocol` |

## 6. Initialization

The stages that matter for CAN are `INITSTAGE_LOCAL` (0), `INITSTAGE_NETWORK_INTERFACE_CONFIGURATION`, `INITSTAGE_LINK_LAYER`, `INITSTAGE_APPLICATION_LAYER`, and `INITSTAGE_LAST`. Modules that do not override `numInitStages()` (`CanPhy`, `CanBus`) run at stage 0 only.

| Stage | What happens in the CAN model |
| --- | --- |
| `LOCAL` | **`CanNode` / `InterfaceTable` / `NetworkInterface`:** creates gates and interface table references. **`CanApp`:** parses all NED parameters (`frameFormat`, `canId`, `rtr`, `brs`, `vcid`, `sdt`, `af`, `payloadLength`, `fillByte`, timing, `useIsoTp`, `interfaceName`) and allocates `sendTimer`. **`CanMac`:** reads `bitrate`, `oneShotMode`, parses `acceptanceFilter`, resolves `txQueue` from `upperLayerIn`, and allocates `suspendTimer` and `busOffRecoveryTimer`. **`CanPhy`:** reads bitrates, `stuffingMode`, `bitErrorRate`, `overloadBurstCount`, parses fault/overload schedules, allocates `overloadBurstTimer`, and if `rxErrorFrameSchedule` is non-empty sends `CAN_SIG_PORT_CONFIG` to `CanBus`. **`CanBus`:** reads `arbitrationWindow` and `nominalBitrate`, sizes `portActive` (all `true`) and `portHasRxFaultSchedule` (all `false`), and allocates its five phase timers. |
| `NETWORK_INTERFACE_CONFIGURATION` | **`CanInterface` (`NetworkInterface`):** registers itself in `InterfaceTable`. **`CanMac` (`MacProtocolBase`):** calls `configureNetworkInterface()`, setting `datarate = bitrate`, `mtu = 2048`, `broadcast = true`, `multicast = true`, `pointToPoint = false`. |
| `LINK_LAYER` | **`CanMac`:** calls `registerService(can::protocol, upperLayerIn, upperLayerOut)`; `OperationalMixin` sets initial operational state (`isInitializeStage`) and invokes `handleStartOperation(nullptr)` when the node is `UP`, sending `CAN_SIG_REJOIN` and calling `tryStartArbitration()`. |
| `APPLICATION_LAYER` | **`CanApp`:** resolves `interfaceId` by `interfaceName` from `IInterfaceTable`, registers `isotp::protocol` or `can::protocol` if `receiveEnabled`, and `OperationalMixin` invokes `handleStartOperation(nullptr)` to schedule `sendTimer` when `sendCount != 0`. |
| `LAST` | **`NetworkInterface`:** completes final interface initialization. |

Two ordering properties matter. First, `CanPhy` sends `CAN_SIG_PORT_CONFIG` at `INITSTAGE_LOCAL`, which is queued in the OMNeT++ FES and processed by `CanBus::handleMessage` at `t = 0` after `CanBus::initialize()` has already sized `portHasRxFaultSchedule`. Second, `CanMac::registerService` runs at `INITSTAGE_LINK_LAYER` before `CanApp` resolves `interfaceId` and starts sending at `INITSTAGE_APPLICATION_LAYER`.

## 7. Lifecycle operations

`LifecycleController` drives `ModuleStartOperation`, `ModuleStopOperation`, and `ModuleCrashOperation` across `ILifecycle` modules.

| Part | Stage | Start | Stop | Crash |
| --- | --- | --- | --- | --- |
| `CanInterface` (`NetworkInterface`) | `LINK_LAYER` | sets state `UP`, carrier on | sets state `DOWN`, carrier off | same as stop |
| `CanMac` | `LINK_LAYER` | resets `busBusy = false`, `txState = IDLE`, `inSuspendTransmission = false`; sends `CAN_SIG_REJOIN` if `errorState != CAN_BUS_OFF`; calls `tryStartArbitration()` | cancels `suspendTimer` and `busOffRecoveryTimer`, clears `inSuspendTransmission`, sends `CAN_SIG_WITHDRAW`, deletes `currentTxFrame`, resets `txState = IDLE` and `busBusy = false` | same as stop |
| `CanApp` | `APPLICATION_LAYER` | schedules `sendTimer` at `max(simTime(), startTime)` if `sendCount != 0` and within `stopTime` | cancels `sendTimer` | cancels `sendTimer` |
| `CanPhy` | — | none (no `ILifecycle`) | none | none |
| `CanBus` | — | none (no `ILifecycle`); reacts to `CAN_SIG_REJOIN` by setting `portActive[i] = true` | none; reacts to `CAN_SIG_WITHDRAW` by setting `portActive[i] = false`, deleting pending bid, and aborting `DATA` if last winner withdrew | same as stop |
| `PacketQueue` | — | none | retains queued packets unless externally cleared | retains queued packets |
| `PcapRecorder` | — | none | none | none |

## 8. Core flows

### 8.1 Contended CSMA/CR arbitration and delivery

Suppose Node A wants to send a Classical Base frame with ID `0x100` at the same instant Node B bids with ID `0x200` on a `500 kbps` bus. Both `CAN_SIG_ARB_BID` messages arrive within `arbitrationWindow`. When `arbTimer` fires, `CanBus::resolveArbitration` compares their arbitration bit sequences MSB-first (`0x100` wins over `0x200`). Node B immediately receives `CAN_SIG_ARB_LOST` and enters `WAITING_BUS_IDLE` (keeping its frame in `currentTxFrame`). Node A receives `CAN_SIG_ARB_WON` and occupies the bus for `frameDuration - ifsDuration - arbitrationWindow`. At `frameEndTimer`, `CanBus` delivers `CAN_SIG_DATA_FRAME` to Node B and `CAN_SIG_TX_ACKED` to Node A, waits 3 nominal bit times (`6 us`) for IFS, and broadcasts `CAN_SIG_BUS_IDLE`, prompting Node B to automatically re-bid ID `0x200`.

```mermaid
sequenceDiagram
    participant AppA as CanApp (Node A, ID 0x100)
    participant MacA as CanMac (Node A)
    participant PhyA as CanPhy (Node A)
    participant Bus as CanBus
    participant PhyB as CanPhy (Node B)
    participant MacB as CanMac (Node B, ID 0x200)

    AppA->>MacA: Packet + CanReq(0x100) via queue
    MacA->>PhyA: CAN_SIG_ARB_BID (encapsulated frame)
    PhyA->>Bus: CAN_SIG_ARB_BID (+ duration, IFS)
    Note over Bus: Phase: IDLE -> ARBITRATION (arm arbTimer)
    MacB->>PhyB: CAN_SIG_ARB_BID (ID 0x200)
    PhyB->>Bus: CAN_SIG_ARB_BID (+ duration, IFS)
    Note over Bus: arbTimer fires -> resolveArbitration() (0x100 < 0x200)
    Bus->>PhyB: CAN_SIG_ARB_LOST
    PhyB->>MacB: CAN_SIG_ARB_LOST (state -> WAITING_BUS_IDLE)
    Bus->>PhyA: CAN_SIG_ARB_WON
    PhyA->>MacA: CAN_SIG_ARB_WON (state -> TRANSMITTING, emit packetSentToLower)
    Note over Bus: Phase: DATA (wait frameDuration - ifsDuration - arbitrationWindow)
    Bus->>PhyB: CAN_SIG_DATA_FRAME (delivered to active peers)
    PhyB->>MacB: CAN_SIG_DATA_FRAME (onRxSuccess, filter, sendUp with CanInd)
    Bus->>PhyA: CAN_SIG_TX_ACKED
    PhyA->>MacA: CAN_SIG_TX_ACKED (delete currentTxFrame, onTxSuccess)
    Note over Bus: Phase: IFS (3 nominal bit times)
    Bus->>PhyA: CAN_SIG_BUS_IDLE
    Bus->>PhyB: CAN_SIG_BUS_IDLE
    PhyB->>MacB: CAN_SIG_BUS_IDLE -> tryStartArbitration() retries ID 0x200
```

If two co-winners have identical arbitration keys (same format, ID, and RTR), `CanBus` builds both full stuffed bitstreams via `CanBitTiming::buildFrameBitstream`. If their bitstreams are identical, both succeed as co-winners; if they differ at bit index `diffIdx`, `CanBus` schedules `errorAbortTimer` at the exact bit offset of `diffIdx` (minus `arbitrationWindow`) and flags the recessive-sending co-winners as error detectors.

### 8.2 Error detection, error confinement, and Bus-Off recovery

Consider two contrasting error confinement scenarios on a `500 kbps` bus:

- **Active receiver fault leading to Bus-Off.** A receiver configured with `rxErrorFrameSchedule` receives `CAN_SIG_FRAME_START`, reports `CAN_SIG_RX_ERROR_IND` to its `CanMac`, increments `REC` by 1, and transmits an Active Error Flag (`activeErrorFlag = true`). `CanBus` aborts `DATA` into `ERROR_OVERLOAD` (6 dominant bits + 8 recessive delimiter bits = 14 nominal bit times; a second active flag during the dominant phase extends the dominant portion up to 12 bits, for 20 bits total). The transmitter increments `TEC` by 8 on each aborted attempt (`TEC = 8, 16, ...`). At `TEC = 128`, it enters `CAN_ERROR_PASSIVE` (and thereafter waits an 8-bit `suspendTimer` starting at `CAN_SIG_BUS_IDLE` after every successful transmission). Once `TEC > 255` (at `TEC = 264`), it enters `CAN_BUS_OFF`, notifies `CanBus` via `CAN_SIG_PORT_CONFIG`, drops `currentTxFrame`, and counts 128 occurrences of 11 consecutive recessive bits delivered by `CanBus` via `CAN_SIG_RECESSIVE_SEQ`. When the count reaches 128, `CanMac` resets `TEC = 0`, `REC = 0`, and `errorState = CAN_ERROR_ACTIVE`, sends `CAN_SIG_PORT_CONFIG`, and resumes bidding.
- **Lone transmitter ACK error (ISO 11898-1:2024 Clause 8.1.4.2 c), Exception 1).** If a node transmits when no eligible ACK receiver is on the bus (`countEligibleAckReceivers() == 0`), `CanBus` sends `CAN_SIG_ACK_ERROR` at the ACK slot. Each attempt adds 8 to `TEC` until `TEC = 128`, where the node enters `CAN_ERROR_PASSIVE`. Thereafter `CanMac::onTxError(true, CAN_ERR_ACK, false)` skips incrementing `TEC`, so a lone node remains `CAN_ERROR_PASSIVE` rather than going `CAN_BUS_OFF`.

```mermaid
sequenceDiagram
    participant MacTx as CanMac (Transmitter)
    participant PhyTx as CanPhy (Transmitter)
    participant Bus as CanBus
    participant PhyRx as CanPhy (Receiver w/ rxErrorFrameSchedule)
    participant MacRx as CanMac (Receiver)

    Note over Bus: resolveArbitration() enters DATA
    Bus->>PhyRx: CAN_SIG_FRAME_START
    PhyRx->>MacRx: CAN_SIG_RX_ERROR_IND (CAN_ERR_BIT)
    Note over MacRx: onRxError() (REC += 1), localRxErrorReported = true
    MacRx->>PhyRx: CAN_SIG_ERROR_FRAME (activeErrorFlag = true)
    PhyRx->>Bus: CAN_SIG_ERROR_FRAME
    Note over Bus: Abort DATA -> ERROR_OVERLOAD (6 dom + 8 del bits)
    Bus->>PhyTx: CAN_SIG_ERROR_FRAME (isErrorDetector = false)
    Bus->>PhyRx: CAN_SIG_ERROR_FRAME (isErrorDetector = true)
    PhyTx->>MacTx: CAN_SIG_ERROR_FRAME -> onTxError(false) (TEC += 8)
    PhyRx->>MacRx: CAN_SIG_ERROR_FRAME (clears localRxErrorReported, no double REC)
    alt TEC > 255 (CAN_BUS_OFF)
        MacTx->>PhyTx: CAN_SIG_PORT_CONFIG (errorState = CAN_BUS_OFF)
        PhyTx->>Bus: CAN_SIG_PORT_CONFIG (portErrorState[tx] = CAN_BUS_OFF)
        Note over MacTx: Drop currentTxFrame, count 128 x 11 recessive bits
        Bus->>PhyTx: CAN_SIG_RECESSIVE_SEQ (x128)
        PhyTx->>MacTx: CAN_SIG_RECESSIVE_SEQ -> TEC=0, REC=0, ERROR_ACTIVE
        MacTx->>PhyTx: CAN_SIG_PORT_CONFIG (errorState = CAN_ERROR_ACTIVE)
        PhyTx->>Bus: CAN_SIG_PORT_CONFIG
    end
```

When a receiver is already in `CAN_ERROR_PASSIVE`, its `CAN_SIG_ERROR_FRAME` carries `activeErrorFlag = false`. `CanBus` does not abort the ongoing `DATA` phase for a receiver's passive error flag; it adds the port to `erroredRxPorts` so only that receiver misses the frame while other active peers still receive and acknowledge it.

### 8.3 Remote frame auto-reply and optional ISO-TP path

When `CanApp` has `receiveEnabled = true` (the default) and `autoReplyRtr = true`, receiving a packet whose `CanInd` tag has `rtr == true` and `canId == this->canId` causes `CanApp::handleMessageWhenUp` to immediately invoke `sendCanFrame(true, false)` and transmit a matching Data frame with `rtr = false`. When `CanNode.isotp.typename` is configured (for example `"IsoTp"`) and `CanApp.useIsoTp` is true, `CanApp` registers and dispatches on `isotp::protocol` instead of `can::protocol`, while `CanMac` and `CanInterface` remain unchanged.

## 9. Points to check

The current implementation carries the following bounded limitations:

1. **Unused `CanErrorInd` tag.** `CanTag.msg` defines `CanErrorInd`, but `CanMac` currently exposes controller error state and counters through `canErrorStateChanged`, `canTecChanged`, and `canRecChanged` signals rather than attaching `CanErrorInd` to packets.
2. **No `ILifecycle` on `CanPhy` or `CanBus`.** Both extend `SimpleModule` directly. Bus withdrawal/rejoin is driven by `CanMac`, so `CanPhy::overloadBurstTimer` is not cancelled if a node stops or crashes mid-burst.
3. **CAN XL CRC initialization.** `CanBitTiming::computePcrc13` and `CanBitTiming::computeFcrc32` use zero seeds. ISO 11898-1:2024 Clause 6.6.4.4 specifies a single set bit at the least significant position for both.
4. **Busy-bus bids increment `canArbitrationLost`.** When a `CAN_SIG_ARB_BID` arrives at `CanBus` during `DATA`, `ERROR_OVERLOAD`, or `IFS`, `CanBus` replies with `CAN_SIG_ARB_LOST`, which causes `CanMac` to emit `canArbitrationLost` (and drop the frame in `oneShotMode`).
5. **Unpopulated `CanFrameHeader` CRC fields.** `CanFrameHeader` declares `headerCrc` and `crc`, and `CanBitTiming::buildFrameBitstream` computes CRCs when building bitstreams, but `CanMac::encapsulate` leaves both fields at `0` on packets (SocketCAN DLT 227 does not carry CRC fields on the wire).
