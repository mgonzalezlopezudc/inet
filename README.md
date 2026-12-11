# INET Framework for OMNEST/OMNeT++ (with CAN / CAN FD / CAN XL & ISO-TP)

The [INET Framework](https://inet.omnetpp.org) is an open-source communication networks simulation package for [OMNEST/OMNeT++](https://omnetpp.org), providing wired and wireless protocol models, detailed physical layers, and application models.

> **Validation notice:** INET is continuously evolving; users are responsible for verifying that the models used in their simulations behave as expected and produce valid results.

### Getting Started

- **Install & build:** Follow [INSTALL.md](INSTALL.md). After adding or removing C++ source files under `src/inet`, regenerate makefiles with `make makefiles`. To use external network interfaces, enable the `Emulation` feature in the IDE or with `inet_featuretool`, then run `make makefiles`.
- **Learn by example:** Explore [examples/](examples/), [showcases/](showcases/), and [tutorials/](tutorials/) to compose networks in NED and configure parameters in `omnetpp.ini` without writing C++.
- **Release notes & credits:** See [WHATSNEW](WHATSNEW), [doc/whatsnew/](doc/whatsnew/), and [CREDITS.md](CREDITS.md).

---

# INET CAN Implementation Summary

*(Also available standalone in [doc/can-implementation-summary.md](doc/can-implementation-summary.md).)*

This section provides a human-readable overview of the **Controller Area Network (CAN)** and **ISO-TP (ISO 15765-2)** implementation in INET. It covers the layered architecture, class structure, runtime interactions, ready-to-run examples, and all seven quantitative showcases—complete with Qtenv topology captures and performance charts.

> **Standards coverage:** [ISO 11898-1:2024](https://www.iso.org/standard/86384.html) (**Classical CAN** `CBFF`/`CEFF`, **CAN FD** `FBFF`/`FEFF` with Bit Rate Switch `BRS` and Error State Indicator `ESI`, and **CAN XL** with up to 2048 B payloads, `VCID`, `SDT`, and `AF`), **ISO 15765-2:2024** (ISO-TP segmentation, reassembly, and Flow Control), and **SocketCAN PCAP** (`LINKTYPE_CAN_SOCKETCAN`, DLT 227).

## 1. At a Glance

INET models a shared CAN bus at **frame-event granularity** rather than scheduling a simulation event per bit. A central `CanBus` module arbitrates simultaneous bids using exact ISO 11898-1:2024 MSB-first bit priority, detects post-arbitration collisions among tied co-winners, aggregates wired-AND acknowledgements, and enforces error/overload superposition—while `CanPhy` computes exact dynamic and fixed bit-stuffed frame durations.

| Protocol Generation | Formats | Max Payload | Arbitration / Data Bitrate (Typical) | Data-Phase Stuffing | Key Features in INET |
| :--- | :--- | :---: | :---: | :--- | :--- |
| **Classical CAN** | `CBFF` (11-bit), `CEFF` (29-bit) | 8 B | 500 kbps / 500 kbps | Dynamic (5-bit rule) | CSMA/CR arbitration, Remote Frames (`RTR`), `oneShotMode`, error confinement |
| **CAN FD** | `FBFF` (11-bit), `FEFF` (29-bit) | 64 B | 500 kbps / 2 Mbps (`BRS=1`) | Dynamic (data) + Fixed (CRC) | Dual-rate `BRS`, automatic `ESI` reflection, CRC-17 / CRC-21 |
| **CAN XL** | `XL` (11-bit Priority ID) | 2048 B | 500 kbps / 10 Mbps | Fixed only (every 10 bits) | 8-bit `VCID`, 8-bit `SDT`, 32-bit `AF`, hardware virtual-channel filtering, zero payload-dependent timing jitter |
| **ISO-TP** | Over CC, FD, or XL | 65,535 B SDU | Inherits link layer | Inherits link layer | SF / FF / CF / FC (`CTS`, `WAIT`, `OVFLW`), `BS`, `STmin`, `N_Bs`/`N_Cr` timers, Normal & Extended addressing |

### Source Tree Map

| Subsystem | Location | Key Modules / Classes |
| :--- | :--- | :--- |
| **ECU Node** | `src/inet/node/can/` | `CanNode` |
| **Application** | `src/inet/applications/canapp/` | `CanApp` |
| **Transport (ISO-TP)** | `src/inet/transportlayer/isotp/` & `contract/isotp/` | `IsoTp`, `IsoTpHeader`, `IsoTpReq`/`IsoTpInd`, `IsoTpHeaderSerializer`, `IsoTpProtocolDissector` |
| **Link Layer & MAC** | `src/inet/linklayer/can/` | `CanInterface`, `CanMac`, `CanAcceptanceFilter`, `CanBitTiming`, `CanIdPacketComparator`, `CanLatestValueQueue`, `CanFrameHeader`, `CanReq`/`CanInd`, `CanSocketCanPcapRecorderHelper` |
| **Physical Layer & Bus** | `src/inet/physicallayer/wired/can/` | `CanPhy`, `CanBus`, `CanSignal` |
| **Examples & Showcases** | `examples/can/`, `showcases/can/` | `CanBusExample` (5 configs) and 7 showcases |
| **Verification Tests** | `tests/protocol/can/`, `tests/module/can_*.test` | ISO 11898-1:2024 protocol suites, lifecycle, and SocketCAN PCAP tests |

---

## 2. System Architecture

The CAN stack follows two strict INET design principles:

1. **No shared mutable MIB across layers.** Each component owns its state and communicates with neighbours exclusively through narrow contracts: INET `Packet` + metadata tags (`CanReq`/`CanInd`) above the MAC, the `IActivePacketSink` / `IPassivePacketSource` pull contract between `PacketQueue` and `CanMac`, and typed `CanSignal` messages across `CanMac ↔ CanPhy ↔ CanBus`.
2. **Zero-feedback observability.** All OMNeT++ `simsignal_t` notifications (`packetSentToLower`, `packetReceivedFromLower`, `canArbitrationLost`, `canTecChanged`, `canRecChanged`, `canErrorStateChanged`, etc.) are strictly observational. Attaching or removing statistics recorders or `PcapRecorder` never alters arbitration, timing, or error confinement.

### 2.1 Node, Interface, and Shared Bus Topology

```mermaid
flowchart TD
    subgraph Node["CanNode (extends NodeBase)"]
        IFT["interfaceTable: InterfaceTable"]
        PCAP["pcapRecorder[]: PcapRecorder (optional)"]
        APP["app[]: IApp (default CanApp)"]
        AT["at: MessageDispatcher"]
        ISOTP["isotp: IProtocolLayer (optional IsoTp)"]
        LI["li: MessageDispatcher"]

        subgraph NIC["can[i]: CanInterface (extends NetworkInterface)"]
            ETC["egressTC: ITrafficConditioner (optional)"]
            ITC["ingressTC: ITrafficConditioner (optional)"]
            Q["queue: IPacketQueue (CanIdPacketComparator / CanLatestValueQueue)"]
            MAC["mac: CanMac (owns CanAcceptanceFilter)"]
            PHY["phy: CanPhy"]
        end

        APP <-->|"Packet + CanReq/CanInd or IsoTpReq/IsoTpInd"| AT
        AT <-->|"direct CAN"| LI
        AT <-->|"if isotp configured"| ISOTP
        ISOTP <-->|"Packet + CanReq/CanInd"| LI
        LI -->|"upperLayerIn"| ETC
        ETC --> Q
        LI -->|"if no egressTC"| Q
        Q -->|"pull (IActivePacketSink)"| MAC
        MAC -->|"upperLayerOut"| ITC
        ITC --> LI
        MAC -->|"if no ingressTC"| LI
        MAC <-->|"CanSignal"| PHY
    end

    BUS["CanBus (shared wired-AND medium)"]
    PEERS["Other CanNode ECUs"]

    PHY <-->|"phys <-> cang[i] <-> port[k] (CanSignal)"| BUS
    BUS <-->|"port[j] (CanSignal)"| PEERS
    MAC -.->|"packetSentToLower / packetReceivedFromLower"| PCAP
```

### 2.2 State Ownership Boundaries

State across the stack falls into four clean categories:

| State Category | Purpose | Owner(s) |
| :--- | :--- | :--- |
| **Catalog (immutable)** | ISO 11898-1:2024 DLC tables, MSB-first arbitration bit layouts, CRC polynomials (`CRC-15`/`17`/`21`, `PCRC-13`, `FCRC-32`), stuffing rules, protocol IDs | `CanBitTiming`, `can::protocol`, `isotp::protocol` |
| **Configuration (init-time)** | Bitrates, `stuffingMode`, `acceptanceFilter`, `oneShotMode`, `controllerCapability`, `arbitrationWindow`, fault/overload schedules | `CanInterface`, `CanMac`, `CanAcceptanceFilter`, `CanPhy`, `CanBus`, `IsoTp` |
| **Control (decisions)** | Egress priority ordering, TX bidding & retry vs. one-shot drop, Bus-Off withdrawal/rejoin, fault/overload injection | `PacketQueue` + `CanIdPacketComparator`, `CanMac`, `CanPhy` |
| **Status (runtime)** | `MacTxState`, `busBusy`, `TEC`/`REC`/`errorState`, `inSuspendTransmission`, `BusPhase`, `portActive`, `pendingBids`, `activeFrame` | `CanMac`, `CanBus`, `CanPhy` |

### 2.3 Protocol Extension Without Core Edits

CAN integrates into INET purely through registry self-registration—requiring no CAN-specific branches in core `src/inet/common/`:

- `can::protocol` and `isotp::protocol` self-register in `inet::Protocol`.
- `CanIdPacketComparator` registers `compareCanPackets` so `PacketQueue` dequeues strictly in on-wire arbitration order.
- `CanFrameHeaderSerializer` registers in `ChunkSerializerRegistry` for SocketCAN DLT 227 wire framing.
- `CanProtocolDissector` and `CanProtocolPrinter` power packet inspection in Cmdenv logs and Qtenv.
- `CanSocketCanPcapRecorderHelper` converts captured frames into standard Linux SocketCAN PCAP records (`16 B` Classical CAN, `72 B` CAN FD, `12 + L B` CAN XL) readable directly by Wireshark and `tshark`.

---

## 3. Class Diagram & Protocol Artifacts

### 3.1 Active Modules and Helpers

```mermaid
classDiagram
    class ApplicationBase
    class MacProtocolBase
    class SimpleModule
    class PacketQueue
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
        -simtime_t deadline
        +handleMessageWhenUp(msg)
        #sendCanFrame(overrideRtr, rtrVal)
    }

    class IsoTp {
        -CanFrameFormat frameFormat
        -uint32_t txCanId
        -uint32_t rxCanId
        -int txDl
        -int blockSize
        -int stMin
        +handleMessage(msg)
    }

    class CanLatestValueQueue {
        +enqueuePacket(packet)
    }

    class CanMac {
        -MacTxState txState
        -bool busBusy
        -int tec
        -int rec
        -CanErrorState errorState
        -bool oneShotMode
        -int busOffRecessiveSeqCount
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
    SimpleModule <|-- IsoTp
    PacketQueue <|-- CanLatestValueQueue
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

### 3.2 Headers, Tags, Signals, and Packet Tooling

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

    class CanFrameHeaderSerializer
    class CanProtocolDissector
    class CanProtocolPrinter
    class CanSocketCanPcapRecorderHelper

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

### 3.3 Key Algorithmic Details

- **Cross-format MSB-first arbitration (`CanBitTiming::compareArbitrationPriority`)**: Both `CanIdPacketComparator` (in `PacketQueue`) and `CanBus::resolveArbitration` compare actual on-wire arbitration bit sequences (`0` = dominant wins over `1` = recessive) per ISO 11898-1:2024 Clauses 6.6.17.4 and 6.6.17.5. For frames sharing base ID `0x100`, wire priority is strictly:
  1. `CBFF` Data (`RTR=0, IDE=0, r0=0`)
  2. `FBFF` (`RRS=0, IDE=0, FDF=1, res=0`)
  3. `CAN XL` (`RRS=0, IDE=0, FDF=1, XLF=1`)
  4. `CBFF` Remote (`RTR=1, IDE=0, r0=0`)
  5. Extended frames (`IDE=1`) with base prefix `0x100`
- **Hardware acceptance filtering (`CanAcceptanceFilter`)**: Evaluates comma/semicolon-separated rules of the form `id/mask` (Classical/FD) or `id/mask@vcid/vcidMask:af/afMask` (CAN XL). A frame passes if *any* rule matches `(rx & mask) == (target & mask)`; an empty filter string is promiscuous.
- **Mailbox overwrite queueing (`CanLatestValueQueue`)**: Optional drop-in replacement for `PacketQueue` that overwrites any already-queued frame sharing the same arbitration key `(format, canId, rtr)` to model bounded hardware TX mailboxes.

---

## 4. Runtime Interactions & State Machines

### 4.1 Packet Transformation Pipeline

```mermaid
flowchart LR
    A["CanApp (TX): BytesChunk + CanReq + DispatchProtocolReq + InterfaceReq"]
    Q["PacketQueue: ordered by CanIdPacketComparator"]
    M1["CanMac (TX): strips CanReq, prepends CanFrameHeader, sets PacketProtocolTag"]
    P1["CanPhy (TX): wraps Packet in CanSignal (ARB_BID + frameDuration + IFS)"]
    B["CanBus: arbitrates, checks ACK, broadcasts DATA_FRAME"]
    M2["CanMac (RX): filters, pops CanFrameHeader, attaches CanInd + InterfaceInd"]
    A2["CanApp (RX): reads BytesChunk + CanInd"]

    A --> Q --> M1 --> P1 --> B --> M2 --> A2
```

### 4.2 Contended CSMA/CR Arbitration and Delivery

When Node A (`0x100`) and Node B (`0x200`) bid within `arbitrationWindow`, `CanBus` resolves priority deterministically without wasting bus time on collisions. Node B enters `WAITING_BUS_IDLE` and automatically retries once `CAN_SIG_BUS_IDLE` arrives after the 3-bit Intermission (IFS).

```mermaid
sequenceDiagram
    participant AppA as CanApp (Node A, 0x100)
    participant MacA as CanMac (Node A)
    participant PhyA as CanPhy (Node A)
    participant Bus as CanBus
    participant PhyB as CanPhy (Node B)
    participant MacB as CanMac (Node B, 0x200)

    AppA->>MacA: Packet + CanReq(0x100) via queue
    MacA->>PhyA: CAN_SIG_ARB_BID (encapsulated frame)
    PhyA->>Bus: CAN_SIG_ARB_BID (+ duration, IFS)
    Note over Bus: Phase: IDLE -> ARBITRATION (arm arbTimer)
    MacB->>PhyB: CAN_SIG_ARB_BID (0x200)
    PhyB->>Bus: CAN_SIG_ARB_BID (+ duration, IFS)
    Note over Bus: arbTimer fires -> resolveArbitration() (0x100 wins)
    Bus->>PhyB: CAN_SIG_ARB_LOST
    PhyB->>MacB: CAN_SIG_ARB_LOST (state -> WAITING_BUS_IDLE)
    Bus->>PhyA: CAN_SIG_ARB_WON
    PhyA->>MacA: CAN_SIG_ARB_WON (state -> TRANSMITTING, emit packetSentToLower)
    Note over Bus: Phase: DATA (frameDuration - ifsDuration - arbitrationWindow)
    Bus->>PhyB: CAN_SIG_DATA_FRAME (to active peers)
    PhyB->>MacB: CAN_SIG_DATA_FRAME (onRxSuccess, filter, sendUp + CanInd)
    Bus->>PhyA: CAN_SIG_TX_ACKED
    PhyA->>MacA: CAN_SIG_TX_ACKED (delete currentTxFrame, onTxSuccess)
    Note over Bus: Phase: IFS (3 nominal bit times)
    Bus->>PhyA: CAN_SIG_BUS_IDLE
    Bus->>PhyB: CAN_SIG_BUS_IDLE
    PhyB->>MacB: CAN_SIG_BUS_IDLE -> tryStartArbitration() retries 0x200
```

### 4.3 Error Detection, Confinement, and Bus-Off Recovery

Each transmit error increments `TEC` by `+8` (and receiver `REC` by `+1`). Reaching `TEC >= 128` transitions the controller to `CAN_ERROR_PASSIVE` (enabling the 8-bit Suspend Transmission timer and setting `ESI=1` on CAN FD frames). Exceeding `TEC > 255` isolates the node in `CAN_BUS_OFF` until `CanBus` delivers 128 occurrences of 11 consecutive recessive bits (`CAN_SIG_RECESSIVE_SEQ`).

```mermaid
sequenceDiagram
    participant MacTx as CanMac (Transmitter)
    participant PhyTx as CanPhy (Transmitter)
    participant Bus as CanBus
    participant PhyRx as CanPhy (Receiver w/ fault schedule)
    participant MacRx as CanMac (Receiver)

    Note over Bus: resolveArbitration() enters DATA
    Bus->>PhyRx: CAN_SIG_FRAME_START
    PhyRx->>MacRx: CAN_SIG_RX_ERROR_IND (CAN_ERR_BIT)
    Note over MacRx: onRxError() (REC += 1)
    MacRx->>PhyRx: CAN_SIG_ERROR_FRAME (activeErrorFlag = true)
    PhyRx->>Bus: CAN_SIG_ERROR_FRAME
    Note over Bus: Abort DATA -> ERROR_OVERLOAD (6 dom + 8 del bits)
    Bus->>PhyTx: CAN_SIG_ERROR_FRAME (isErrorDetector = false)
    Bus->>PhyRx: CAN_SIG_ERROR_FRAME (isErrorDetector = true)
    PhyTx->>MacTx: CAN_SIG_ERROR_FRAME -> onTxError() (TEC += 8)
    PhyRx->>MacRx: CAN_SIG_ERROR_FRAME (no double REC)
    alt TEC > 255 (CAN_BUS_OFF)
        MacTx->>PhyTx: CAN_SIG_PORT_CONFIG (CAN_BUS_OFF)
        PhyTx->>Bus: CAN_SIG_PORT_CONFIG (isolate port)
        Note over MacTx: Drop currentTxFrame, wait for 128 x 11 recessive bits
        Bus->>PhyTx: CAN_SIG_RECESSIVE_SEQ (x128)
        PhyTx->>MacTx: CAN_SIG_RECESSIVE_SEQ -> TEC=0, REC=0, ERROR_ACTIVE
        MacTx->>PhyTx: CAN_SIG_PORT_CONFIG (CAN_ERROR_ACTIVE)
        PhyTx->>Bus: CAN_SIG_PORT_CONFIG (rejoin bus)
    end
```

### 4.4 Controller and Bus State Machines

```mermaid
stateDiagram-v2
    state "CanMac TX State" as TxSM {
        [*] --> IDLE
        IDLE --> BIDDING: tryStartArbitration() sends ARB_BID
        BIDDING --> TRANSMITTING: ARB_WON
        BIDDING --> WAITING_BUS_IDLE: ARB_LOST or error (retry)
        BIDDING --> IDLE: ARB_LOST (oneShotMode) or BUS_OFF
        TRANSMITTING --> IDLE: TX_ACKED or BUS_OFF
        TRANSMITTING --> WAITING_BUS_IDLE: ACK_ERROR or ERROR_FRAME (retry)
        TRANSMITTING --> IDLE: ACK_ERROR or ERROR_FRAME (oneShotMode)
        WAITING_BUS_IDLE --> IDLE: BUS_IDLE (retry)
    }

    state "CanMac Error Confinement" as ErrSM {
        [*] --> CAN_ERROR_ACTIVE
        CAN_ERROR_ACTIVE --> CAN_ERROR_PASSIVE: TEC >= 128 or REC >= 128
        CAN_ERROR_PASSIVE --> CAN_ERROR_ACTIVE: TEC < 128 and REC < 128
        CAN_ERROR_PASSIVE --> CAN_BUS_OFF: TEC > 255 (withdraw from bus)
        CAN_BUS_OFF --> CAN_ERROR_ACTIVE: 128 x 11 recessive bits (TEC=0, REC=0)
    }

    state "CanBus Medium Phase" as BusSM {
        [*] --> BUS_IDLE
        BUS_IDLE --> ARBITRATION: first ARB_BID
        ARBITRATION --> DATA: winner selected
        ARBITRATION --> ERROR_OVERLOAD: external ERROR_FRAME
        DATA --> IFS: frameEndTimer (ACK peers > 0)
        DATA --> ERROR_OVERLOAD: ACK_ERROR / collision / active ERROR_FRAME
        ERROR_OVERLOAD --> IFS: errorEndTimer (14..20 bits)
        IFS --> ERROR_OVERLOAD: OVERLOAD_FRAME (count < 2)
        IFS --> BUS_IDLE: ifsTimer (3 bits, broadcast BUS_IDLE)
    }
```

### 4.5 Initialization and Lifecycle

- **Multi-stage initialization:** `CanBus`, `CanPhy`, `CanMac`, and `CanApp` parse parameters at `INITSTAGE_LOCAL`; `CanInterface` registers in `InterfaceTable` at `INITSTAGE_NETWORK_INTERFACE_CONFIGURATION`; `CanMac` registers `can::protocol` and joins the bus (`CAN_SIG_REJOIN`) at `INITSTAGE_LINK_LAYER`; `CanApp` resolves its interface and arms timers at `INITSTAGE_APPLICATION_LAYER`.
- **Node lifecycle (`ILifecycle`):** `CanApp` and `CanMac` respond to `LifecycleController` start/stop/crash operations. Stopping or crashing a node causes `CanMac` to emit `CAN_SIG_WITHDRAW` so `CanBus` immediately excludes that port from ACK aggregation and aborts an in-flight frame if the sole transmitter crashed.

---

## 5. Examples (`examples/can/`)

The starter example [CanBusExample.ned](examples/can/CanBusExample.ned) connects three automotive ECUs (`powertrainEcu`, `bodyEcu`, `diagEcu`) to a shared `CanBus` (`500 kbps` nominal, `2 Mbps` CAN FD, `10 Mbps` CAN XL):

```ned
network CanBusExample
{
    submodules:
        bus: CanBus { @display("p=350,240"); }
        powertrainEcu: CanNode { @display("p=150,100"); }
        bodyEcu: CanNode       { @display("p=350,100"); }
        diagEcu: CanNode       { @display("p=550,100"); }
    connections:
        powertrainEcu.cang[0] <--> bus.port++;
        bodyEcu.cang[0]       <--> bus.port++;
        diagEcu.cang[0]       <--> bus.port++;
}
```

Five configurations in [examples/can/omnetpp.ini](examples/can/omnetpp.ini) exercise every layer of the stack:

| Configuration | Protocol / Feature Demonstrated | Highlights |
| :--- | :--- | :--- |
| `ClassicalCanArbitration` | Classical CAN (`CBFF` + `CEFF`) CSMA/CR | Three ECUs (`0x100`, `0x200`, `0x10000001`) contend simultaneously every 10 ms on a 500 kbps bus |
| `CanFdMixedRate` | CAN FD + Bit Rate Switch (`FBFF`, `BRS=1`) | 64-byte payloads at 500 kbps arbitration / 2 Mbps data phase every 5 ms |
| `CanXlHighPayload` | CAN XL high-payload backbone | 2048-byte payloads at 500 kbps / 10 Mbps with `vcid=0x2A`, `sdt=0x03`, `af=0x11223344` |
| `ErrorConfinementAndBusOff` | Clause 8.1.4 fault confinement & recovery | 32 scheduled TX errors push `powertrainEcu` through Error Passive → Bus-Off → recovery while `bodyEcu` keeps communicating |
| `IsoTpDiagnostics` | ISO 15765-2 over CAN FD + SocketCAN PCAP | 512-byte diagnostic transfer (`0x7E0`/`0x7E8`, `BS=4`, `STmin=2 ms`) recorded by `bodyEcu` to `results/isotp_diag.pcap` |

Run any example configuration in Cmdenv or interactively in Qtenv:

```bash
cd examples/can
inet -u Cmdenv -c ClassicalCanArbitration
inet -u Qtenv  -c IsoTpDiagnostics
```

---

## 6. Showcases, Qtenv Captures & Performance Results

Seven dedicated showcases under [showcases/can/](showcases/can/index.rst) demonstrate and benchmark the implementation end-to-end.

### 6.1 Priority Arbitration & Frame Format Scaling (`showcases/can/arbitration`)

Five ECUs (`brakeEcu` `0x080`, `powertrainEcu` `0x100`, `bodyEcu` `0x200`, `telemetryEcu` `0x300`, and `monitorEcu`) share a 500 kbps nominal bus with exact ISO 11898-1:2024 bit stuffing.

![CanArbitrationShowcase Qtenv topology](showcases/can/arbitration/doc/media/topology.png)

*Qtenv capture of `CanArbitrationShowcase` showing four contending ECUs, the 120 Ω-terminated CAN bus, and the passive bus monitor.*

#### Contended CSMA/CR Arbitration (`PriorityArbitration`, 0.2 s run at 500 kbps)

| ECU | CAN ID | Period | Frames Sent | Arbitration Losses | Mean / Max Queueing Delay |
| :--- | :---: | :---: | :---: | :---: | :---: |
| `brakeEcu` | `0x080` | 2.0 ms | 100 | 0 | 0 µs / 0 µs |
| `powertrainEcu` | `0x100` | 2.0 ms | 100 | 100 | 226 µs / 226 µs |
| `bodyEcu` | `0x200` | 1.0 ms | 199 | 300 | 292 µs / 452 µs |
| `telemetryEcu` | `0x300` | 0.5 ms | 398 | 399 | 381 µs / 678 µs |

![Priority arbitration counts and queueing delays](showcases/can/arbitration/doc/media/arbitration_priority.png)

#### Payload Goodput Scaling Across CAN Generations

Keeping nominal arbitration fixed at 500 kbps while scaling payload size and data-phase bitrate delivers a **31.8×** goodput increase:

| Configuration | Format & Data Rate | Payload | Frames Received | Achieved Goodput | Speedup |
| :--- | :--- | :---: | :---: | :---: | :---: |
| `FormatClassical` | `CBFF` @ 500 kbps | 8 B | 796 | 256 kbps | 1.0× |
| `FormatCanFdNoBrs` | `FBFF` @ 500 kbps (`BRS=0`) | 64 B | 159 | 409 kbps | 1.6× |
| `FormatCanFdBrs` | `FBFF` @ 500k / 2 Mbps (`BRS=1`) | 64 B | 497 | 1.28 Mbps | 5.0× |
| `FormatCanXl` | `CAN XL` @ 500k / 10 Mbps | 2048 B | 99 | 8.15 Mbps | **31.8×** |

![Payload goodput scaling across Classical CAN, CAN FD, and CAN XL](showcases/can/arbitration/doc/media/format_throughput.png)

---

### 6.2 Error Confinement & Bus-Off Recovery (`showcases/can/errorconfinement`)

Three ECUs (`faultyEcu`, `healthyEcu`, and `observerEcu`) validate ISO 11898-1:2024 Clause 8.1.4 TEC/REC dynamics.

![CanErrorConfinementShowcase Qtenv topology](showcases/can/errorconfinement/doc/media/topology.png)

*Qtenv capture of `CanErrorConfinementShowcase` with the faulty transmitter (`0x100`), healthy peer (`0x200`/`0x222`), and REC observer.*

- **`BusOffIsolationAndRecovery`:** 32 injected TX errors drive `faultyEcu` through Error Passive (`TEC = 128`) into Bus-Off (`TEC > 255`). While isolated, `healthyEcu` continues delivering all 15 scheduled frames uninterrupted. After observing 128 × 11 recessive bits (**3.64 ms** under active peer traffic), `faultyEcu` resets `TEC = 0`, returns to Error Active, and resumes transmitting.
- **`ErrorPassiveRecovery`:** 16 injected TX errors push a CAN FD transmitter to `TEC = 128` (`ESI = 1`) while `observerEcu`'s `REC` reaches `16`. Subsequent error-free frames decrement both counters by `-1` per frame.

![TEC and REC evolution through Error Passive and Bus-Off recovery](showcases/can/errorconfinement/doc/media/tec_error_state.png)

---

### 6.3 Mixed-Workload Coexistence & Non-Preemptive Blocking (`showcases/can/coexistence`)

Because CAN frame transmission is **non-preemptive**, a high-priority safety loop (`ID 0x080`, 1 ms period) must wait for any lower-priority frame already on the wire to finish.

![CanCoexistenceShowcase Qtenv topology](showcases/can/coexistence/doc/media/topology.png)

*Qtenv capture of `CanCoexistenceShowcase` mixing a 1 ms safety ECU (`0x080`), ISO-TP diagnostic endpoints, a 2048 B CAN XL bulk sender, and a PCAP monitor.*

| Configuration | Background Workload | Mean Blocking on `0x080` | Max Blocking on `0x080` |
| :--- | :--- | :---: | :---: |
| `ControlAlone` | None (baseline) | 0 µs | 0 µs |
| `ControlWithIsoTpClassical` | 1024 B ISO-TP (`CBFF` 8 B @ 500 kbps) | 39 µs | 222 µs |
| `ControlWithIsoTpCanFd` | 1024 B ISO-TP (`FBFF` 64 B @ 2 Mbps) | 95 µs | 336 µs |
| `ControlWithCanXlBulk` | 2048 B CAN XL bulk (@ 10 Mbps) | 645 µs | **1783 µs** |

Mixing 2048-byte CAN XL bulk frames onto the same bus introduces up to **1.78 ms** of non-preemptive blocking—exceeding the 1 ms safety control period despite `0x080` having strictly higher arbitration priority.

![Non-preemptive blocking delay on 0x080 across background workloads](showcases/can/coexistence/doc/media/coexistence_blocking.png)

---

### 6.4 CAN XL Virtual Channels & Hardware Acceptance Filtering (`showcases/can/filtering`)

A central `gatewayEcu` transmits 190 frames (117,920 payload bytes) across three CAN XL virtual channels (`VCID 0x10`, `0x20`, `0x30`) and one legacy Classical CAN stream (`ID 0x110`). Each domain ECU configures `can[0].mac.acceptanceFilter` to discard unrelated traffic in the MAC before upper-layer dispatch.

![CanFilteringShowcase Qtenv topology](showcases/can/filtering/doc/media/topology.png)

*Qtenv capture of `CanFilteringShowcase` showing the central gateway and four domain ECUs with VCID/AF and legacy ID filters.*

| ECU | `acceptanceFilter` Rule | MAC RX | App RX | MAC Dropped | App Payload |
| :--- | :--- | :---: | :---: | :---: | :---: |
| `adasEcu` | `0x0/0x0@0x10/0xFF:0xA1000000/0xFF000000` | 190 | 50 | 140 (73.7%) | 25.0 KiB |
| `powertrainEcu` | `0x0/0x0@0x20/0xFF:0xB2000000/0xFF000000` | 190 | 40 | 150 (78.9%) | 10.0 KiB |
| `infotainmentEcu` | `0x0/0x0@0x30/0xFF:0xC3000000/0xFF000000` | 190 | 80 | 110 (57.9%) | 80.0 KiB |
| `legacyEcu` | `0x110/0x7FF` | 190 | 20 | 170 (**89.5%**) | **160 B** (99.86% cut) |

![Per-ECU frame isolation and payload reduction from hardware acceptance filtering](showcases/can/filtering/doc/media/filtering_isolation.png)

---

### 6.5 Bit-Stuffing Sensitivity & Worst-Case Timing (`showcases/can/bitstuffing`)

Sweeping `CanPhy.stuffingMode` (`none`, `exact` with `0xAA` vs. `0x00`, and `worst-case`) across all three protocol generations highlights why CAN XL replaces dynamic stuffing with fixed stuff bits in its data phase:

| Format | `none` | `exact` (`0xAA`) | `exact` (`0x00`) | `worst-case` |
| :--- | :---: | :---: | :---: | :---: |
| Classical CAN (8 B @ 500 kbps) | 216 µs | 220 µs (+1.9%) | 246 µs (+13.9%) | 264 µs (+22.2%) |
| CAN FD + BRS (64 B @ 500k / 2 Mbps) | 328 µs | 333 µs (+1.5%) | 383 µs (+16.8%) | 401 µs (+22.3%) |
| CAN XL (2048 B @ 500k / 10 Mbps) | 1873 µs | 1877 µs (+0.2%) | 1877 µs (+0.2%) | 1881 µs (+0.4%) |

CAN XL exhibits **0.0% payload-dependent timing variation** (`1877 µs` for both `0xAA` and `0x00`), whereas Classical CAN and CAN FD fluctuate by up to **+22.3%**.

![Bit-stuffing overhead and absolute wire durations across CAN generations](showcases/can/bitstuffing/doc/media/bitstuffing_overhead.png)

---

### 6.6 ISO-TP (ISO 15765-2) Diagnostics (`showcases/can/isotp`)

`diagTester` (`0x7E0`) transfers a 256-byte diagnostic SDU to `engineEcu` (`0x7E8`, `BS = 4`, `STmin = 2 ms`) while `busSniffer` writes standard SocketCAN DLT 227 PCAP traces.

![CanIsoTpShowcase Qtenv topology](showcases/can/isotp/doc/media/topology.png)

*Qtenv capture of `CanIsoTpShowcase` with OBD-II diagnostic tester, engine ECU, and SocketCAN PCAP sniffer.*

| Metric (256 B SDU, `BS = 4`, `STmin = 2 ms`) | Classical CAN (`txDl = 8 B`) | CAN FD + BRS (`txDl = 64 B`) | Improvement |
| :--- | :---: | :---: | :---: |
| First Frame (FF) | 1 (6 B data) | 1 (62 B data) | — |
| Consecutive Frames (CF) | 36 | 4 | **9.0× fewer** |
| Flow Control (FC) frames | 9 | 1 | **9.0× fewer** |
| Total CAN frames on wire | 46 | 6 | **7.7× fewer** |
| Total wire transfer time | 58.09 ms | 6.22 ms | **9.3× faster** |

Standard `tshark` dissects the captured `LINKTYPE_CAN_SOCKETCAN` frames directly:

```text
1   0.000000  →  CANFD 72 ID: 2016 (0x7e0), Length: 64   # FF (62 B data)
2   0.000113  →  CANFD 72 ID: 2024 (0x7e8), Length: 8    # FC (CTS, BS=4, STmin=2ms)
3   0.000452  →  CANFD 72 ID: 2016 (0x7e0), Length: 64   # CF #1 (63 B data)
4   0.002446  →  CANFD 72 ID: 2016 (0x7e0), Length: 64   # CF #2 (63 B data)
5   0.004446  →  CANFD 72 ID: 2016 (0x7e0), Length: 64   # CF #3 (63 B data)
6   0.006220  →  CANFD 72 ID: 2016 (0x7e0), Length: 8    # CF #4 (5 B data, padded to 8 B)
```

---

### 6.7 On-Demand RTR Polling & MAC One-Shot Mode (`showcases/can/rtroneshot`)

Compares on-demand Remote Transmission Requests (`rtr = true` / `autoReplyRtr = true`) against continuous periodic streaming, and contrasts standard CSMA/CR retry against `oneShotMode = true` under contention:

- **RTR Polling vs. Periodic Streaming:** Cuts bus load by **81.8%** (18 frames vs. 99 frames in 0.1 s).
- **Normal Retry vs. One-Shot Mode:** Under 50 arbitration collisions with a higher-priority ECU, `NormalRetryMode` retransmits all 50 delayed samples (100 MAC transmissions), whereas `OneShotMode` immediately discards every contended sample (50 MAC transmissions, zero stale retries).

![RTR polling load reduction and one-shot arbitration loss handling](showcases/can/rtroneshot/doc/media/rtr_oneshot.png)

---

## 7. Verification & Current Scope Notes

- **Automated test coverage:** Protocol compliance suites live under [tests/protocol/can/](tests/protocol/can/) (Classical CAN, CAN FD DLC/ESI/BRS, CAN XL payload/VCID/priority, `CanApp` features, error confinement) alongside module tests [tests/module/can_lifecycle.test](tests/module/can_lifecycle.test) and [tests/module/can_pcap_socketcan.test](tests/module/can_pcap_socketcan.test).
- **Known bounded limitations** (documented in [doc/project/design/can-anatomy.md](doc/project/design/can-anatomy.md)):
  1. `CanErrorInd` is declared in `CanTag.msg`, while runtime error state and counters are currently exposed via `simsignal_t` (`canErrorStateChanged`, `canTecChanged`, `canRecChanged`).
  2. `CanPhy` and `CanBus` do not implement `ILifecycle` directly; bus withdrawal/rejoin is driven by `CanMac`.
  3. `CanFrameHeader.headerCrc` and `crc` remain `0` on packets (SocketCAN DLT 227 does not carry wire CRCs), while `CanBitTiming::buildFrameBitstream` computes CRCs during exact bitstream/stuffing timing.
  4. `CanBitTiming::computePcrc13` initializes its shift register to `0x0000` pending verification of the standardized CAN XL PCRC-13 initial vector.
