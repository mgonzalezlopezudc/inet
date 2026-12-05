# Implementation plan: CAN bus protocol (Classical CAN, CAN FD, CAN XL) and ISO-TP

Checkout and revision: `/home/miguel/workspace/inet-can` (git worktree at `413f502e0d`), no local edits in `src/`.
Plan revision: 2026-12-05 (r6).
Approval: approved by human maintainer in conversation on 2026-12-05 for commits `C1` through `C8` (r6).

## 1. Problem and intended behavior

INET currently has no Controller Area Network (CAN) data-link, physical-bus, or ISO-TP transport model. Users simulating automotive, industrial, or embedded networks cannot model CAN's deterministic non-destructive priority arbitration (CSMA/CR), dual-bitrate CAN FD frames, high-payload CAN XL frames, ISO 11898-1 error confinement, ISO 15765-2 segmented transfers, or Wireshark-compatible SocketCAN packet captures.

Consider a concrete three-ECU automotive bus: ECU A (powertrain, 11-bit ID `0x100`), ECU B (body control, 11-bit ID `0x200`), and ECU C (diagnostics, ISO-TP over CAN FD). When ECU A and ECU B both become ready to transmit while the bus is idle (or at the end of Intermission), both submit their frames to the shared CAN bus. Under ISO 11898-1 CSMA/CR arbitration, ECU A wins without corrupting its frame because `0x100 < 0x200`; ECU B loses arbitration, switches immediately to receive ECU A's frame, and retries automatically once the bus returns to idle after Intermission. If a node suffers repeated transmission errors (such as missing ACK or injected bus faults), its Transmit Error Counter (TEC) increments through Error Active, Error Passive (adding 8-bit Suspend Transmission), and Bus Off (disconnecting from transmission until 128 occurrences of 11 consecutive recessive bits). Meanwhile, ECU C transfers multi-kilobyte diagnostic payloads via ISO-TP (ISO 15765-2) segmented into CAN FD (or extended CAN XL) frames, and `PcapRecorder` exports all bus traffic as `LINKTYPE_CAN_SOCKETCAN` (DLT 227) readable by Wireshark and TShark.

## 2. Current implementation and evidence

Inspection of the active INET checkout establishes the following baseline facts:

- **No existing CAN or ISO-TP models:** `src/inet/linklayer/`, `src/inet/physicallayer/wired/`, `src/inet/transportlayer/`, `src/inet/node/`, and `.oppfeatures` contain no CAN or ISO-TP modules, headers, or features.
- **Reusable wired shared-medium precedent:** [EthernetPlcaInterface.ned](../../src/inet/linklayer/ethernet/EthernetPlcaInterface.ned) composes an `INetworkInterface` (`extends NetworkInterface`) from `ITrafficConditioner`, `IPacketQueue`, MAC, and PHY submodules. [WireJunction.ned](../../src/inet/physicallayer/wired/common/WireJunction.ned) models a protocol-agnostic passive wired hub, but blindly rebroadcasts frames and cannot resolve wired-AND dominant/recessive arbitration, ACK aggregation, or error-frame superposition.
- **Reusable queueing and MAC base:** [PacketQueue.ned](../../src/inet/queueing/queue/PacketQueue.ned) supports pluggable `IPacketComparatorFunction` sorting (reusable for CAN ID priority TX queueing under [D-QUEUEING](../../doc/project/design/decisions.md#d-queueing)). [MacProtocolBase.h](../../src/inet/linklayer/base/MacProtocolBase.h) provides `NetworkInterface` registration, lifecycle stages (`INITSTAGE_LINK_LAYER`, `ModuleStartOperation`, `ModuleStopOperation`, `handleCrashOperation`), and `IPacketQueue` integration.
- **Zero-core-edit protocol identity:** [Protocol.cc](../../src/inet/common/Protocol.cc) registers every `Protocol` instance in `getIdToProtocol()` and `getNameToProtocol()` from its constructor. New `Protocol` objects (`inet::can::protocol`, `inet::isotp::protocol`) can therefore live inside their own protocol subtrees without editing `src/inet/common/Protocol.h` ([AR-EXT-NOCORE](../../doc/project/rule/architecture.md#ar-ext-nocore)).
- **Sealed path avoidance for PCAP:** `src/inet/common/packet/` is listed as a sealed recursive path in [seal-list.md](../../doc/project/audit/seal-list.md). However, `LINKTYPE_CAN_SOCKETCAN = 227` is **already defined** in [IPcapWriter.h](../../src/inet/common/packet/recorder/IPcapWriter.h#L136), and [PcapRecorder.cc](../../src/inet/common/packet/recorder/PcapRecorder.cc#L282-L338) delegates unknown protocols to registered `PcapRecorder::IHelper` implementations (following [Ieee80211RadiotapPcapRecorderHelper.cc](../../src/inet/physicallayer/wireless/ieee80211/radiotap/Ieee80211RadiotapPcapRecorderHelper.cc)). SocketCAN PCAP export therefore requires **no edits** to sealed `src/inet/common/packet/`.
- **Test runner alignment:** Protocol tests under `tests/protocol/` use C++ `ProtocolTester` signal matchers ([AUTHORING.md](../../tests/protocol/lib/AUTHORING.md)); shell-based external checks (such as `tshark` verification of PCAP files) belong in `tests/module/` using `opp_test` `%postrun-command`.

### Reference technical specifications (`../inet-standards/`)

The plan is grounded in the following authoritative specifications downloaded into `../inet-standards/`:

| Local file (`../inet-standards/`) | Source | Governs |
| --- | --- | --- |
| `bosch-can-spec-2.0.pdf` | Robert Bosch GmbH, CAN Specification Version 2.0 (Part A & B) | Classical CAN 11/29-bit framing, bitwise arbitration, bit stuffing, CRC-15, Error/Overload frames, TEC/REC fault confinement |
| `linux-can.h` | Linux kernel `include/uapi/linux/can.h` | `struct can_frame`, `struct canfd_frame`, `struct canxl_frame`, flag bitmasks (`CAN_EFF_FLAG`, `CAN_RTR_FLAG`, `CANFD_BRS/ESI/FDF`, `CANXL_XLF/SEC/RRS`, `CANXL_VCID_OFFSET`) |
| `linux-socketcan-can.rst` | Linux kernel `Documentation/networking/can.rst` | SocketCAN semantics, CAN CC/FD/XL MTU rules, error-message framing, acceptance filter semantics (`received_id & mask == id & mask`) |
| `LINKTYPE_CAN_SOCKETCAN.html` | tcpdump.org / libpcap DLT 227 specification | Exact `LINKTYPE_CAN_SOCKETCAN` (227) frame detection, byte layout, mixed endianness for CAN XL, RTR length handling, padding rules |
| `wireshark-packet-socketcan.c` | Wireshark `epan/dissectors/packet-socketcan.c` | Reference dissector for DLT 227 Classical CAN, CAN FD, and CAN XL external validation (`TR-VALIDATE-EXTERNAL`) |
| `linux-iso15765-2.rst` & `linux-can-isotp.h` | Linux kernel `Documentation/networking/iso15765-2.rst` & `include/uapi/linux/can/isotp.h` | ISO 15765-2:2024 addressing modes (Normal, Extended, Mixed; physical vs functional), `tx_id`/`rx_id` channel pairs, padding, and CC/FD options |

*Note on paywalled ISO documents:* Official ISO 11898-1:2024 (CAN FD / CAN XL normative clauses) and ISO 15765-2:2024 PDFs are paywalled and are not downloaded automatically; if licensed copies are placed in `../inet-standards/`, exact clause citations in source comments (`QR-CMT-STANDARD`) should be cross-checked against them during `C1`–`C7`.

## 3. Scope and acceptance criteria

### In scope

1. **ISO 11898-1:2024 Data Link & Physical Coding (event-driven full protocol semantics):**
   - **Classical CAN (CC):** 11-bit Base (CBFF) and 29-bit Extended (CEFF) IDs; Data frames (0–8 B) and Remote frames (RTR); CRC-15; dynamic bit stuffing duration model.
   - **CAN FD:** 11-bit (FBFF) and 29-bit (FEFF) Data frames; DLC 0–15 mapping to `{0..8, 12, 16, 20, 24, 32, 48, 64}` B; FDF, BRS (dual nominal/data bitrate), ESI; CRC-17/CRC-21 with stuff-count and fixed stuff bits.
   - **CAN XL:** 11-bit Priority ID, 8-bit SDT, SEC, 11-bit DLC (1–2048 B payload), 8-bit VCID, 32-bit AF; XLF/FDF; arbitration at nominal bitrate and data phase at XL data bitrate; 13-bit PCRC and 32-bit FCRC; fixed stuff bits in data phase.
   - **Arbitration & Timing:** Deterministic non-destructive CSMA/CR bitwise priority arbitration (no per-bit simulation events); configurable bit-stuffing duration mode (`"exact"`, `"average"`, `"worst-case"`, `"none"`); Interframe Space (3-bit Intermission, 8-bit Suspend Transmission for Error Passive, Bus Idle).
   - **ACK & Error Confinement (ISO 11898-1:2024 Clause 12):** Wired-AND ACK slot; TEC/REC counters; Error Active, Error Passive, and Bus Off states; Active/Passive Error frames and Overload frames; 128 × 11-recessive-bit Bus-Off recovery; configurable fault injection in `CanPhy`.
   - **Acceptance Filtering:** Configurable ID+mask (and XL VCID+AF) hardware acceptance filters owned by `CanMac`.
2. **INET Node, Interface, and Application Integration:**
   - Standard `INetworkInterface`-compliant `CanInterface` (`extends NetworkInterface`), lightweight ECU compound module `CanNode` (including `PcapRecorder`), and a single configurable `CanApp` supporting periodic, burst/event, Remote-frame (`RTR=1`) auto-reply, sink, and ISO-TP traffic modes, with configurable `interfaceName` (`InterfaceReq`) for multi-bus nodes.
3. **SocketCAN Wire Serialization & PCAP Capture:**
   - Dual-representation headers + serializers (`CanFrameHeaderSerializer` for the 8 B CC/FD or 12 B XL SocketCAN header prefix), protocol dissector and printer (`AR-PKT-DUAL`, `AR-OBS-INTROSPECTION`), and `CanSocketCanPcapRecorderHelper` adding fixed-record trailing padding (16 B `can_frame` / 72 B `canfd_frame`) to export `LINKTYPE_CAN_SOCKETCAN` (DLT 227) for Classical CAN, CAN FD, and CAN XL.
4. **ISO-TP (ISO 15765-2:2024) Transport Layer:**
   - Segmentation and reassembly (SF, FF, CF, FC) over Classical CAN (8 B) and CAN FD (up to 64 B), with an optional `maxPayloadLength` override for experimental CAN XL payloads; Flow Control (`CTS`, `WAIT`, `OVFLW`, `BS`, `STmin`, `N_WFTmax`); observable protocol timers (`N_As`, `N_Ar`, `N_Bs`, `N_Cr`); Normal, Normal Fixed, and Extended addressing; configurable frame padding.
5. **Packaging, Tests, and Examples:**
   - Independent `.oppfeatures` entries (`Can`, `IsoTp`, `CanExamples`); unit tests, ISO 11898-1 and ISO 15765-2 protocol tests with per-commit reviewer documents (`TR-PLAN-PROTOCOL`), external TShark/Wireshark PCAP module test (`TR-VALIDATE-EXTERNAL`), and runnable examples under `examples/can/`.

### Out of scope (optional follow-ups)

- Bit-level physical-layer timing simulation (Sync/Prop/Phase1/Phase2 time quanta, SJW clock drift resynchronization, electrical waveforms). The `ICanPhy` / `ICanBus` contracts leave room for a future bit-level PHY fidelity variant ([AR-MOD-FIDELITY](../../doc/project/rule/architecture.md#ar-mod-fidelity)).
- Higher-layer automotive protocols beyond ISO-TP (J1939, CANopen, UDS/ISO 14229, SOME/IP), bespoke `CanSocket` wrappers, and CAN-to-Ethernet/TSN gateway modules.
- Edits to `LinkLayerNodeBase.ned` or `StandardHost.ned` (untouched so existing IP/Ethernet fingerprints and tests are unaffected).

### Acceptance criteria

- Simultaneous transmissions on `CanBus` resolve strictly by ISO 11898-1:2024 on-wire arbitration order without corrupting the winner; losers receive the winning frame and retransmit after 3-bit Intermission.
- Frame transmission durations match the ISO 11898-1:2024 bit-count formulas in Section 4 for CBFF, CEFF, FBFF, FEFF, and CAN XL across nominal, FD data, and XL data bitrates within 1 ns tolerance.
- Injected errors and unacknowledged frames drive TEC/REC through Error Active → Error Passive → Bus Off and back via 128 × 11 recessive bits per ISO 11898-1 Clause 12.
- ISO-TP segments and reassembles payloads up to 4095 B (and >4095 B via 32-bit escape FF_DL) with Flow Control `BS`/`STmin`/`WAIT`/`OVFLW` and timeout handling.
- Recorded PCAP files use DLT 227, match Linux SocketCAN byte layouts, and dissect cleanly in `tshark`.
- Building with `Can` and `IsoTp` features disabled succeeds cleanly (`TR-CI-FEATURE-MATRIX`), and zero files under `src/inet/common/` are modified (`AR-EXT-NOCORE`, `SR-*`).

## 4. Proposed design and reasons

### Vocabulary and directory layout (`NR-NED-ROLE`, `AR-ORG-DOMAINS`)

| Artifact | Path / Name |
| --- | --- |
| CAN link-layer package & namespace | `src/inet/linklayer/can/`, `inet.linklayer.can`, `inet::can` |
| CAN physical-layer package & namespace | `src/inet/physicallayer/wired/can/`, `inet.physicallayer.wired.can`, `inet::physicallayer` |
| ISO-TP transport package & namespace | `src/inet/transportlayer/isotp/`, `inet.transportlayer.isotp`, `inet::isotp` |
| CAN application & ECU node | `src/inet/applications/canapp/CanApp.*`, `src/inet/node/can/CanNode.ned` |
| Protocol identities | `inet::can::protocol` (`"can"`, LinkLayer), `inet::isotp::protocol` (`"isotp"`, TransportLayer) |
| Interfaces (contracts) | `linklayer/can/contract/`: `ICanInterface`, `ICanMac`; `physicallayer/wired/can/`: `ICanPhy`, `ICanBus`; `transportlayer/isotp/contract/`: `IIsoTp` |
| Headers & serializers | `CanFrameHeader` / `CanFrameHeaderSerializer`, `IsoTpHeader` / `IsoTpHeaderSerializer` |
| Introspection | `CanProtocolDissector`, `CanProtocolPrinter`, `IsoTpProtocolDissector`, `IsoTpProtocolPrinter` |
| Metadata tags | `CanReq`, `CanInd`, `CanErrorInd`, `IsoTpReq`, `IsoTpInd`, `IsoTpErrorInd` |
| PCAP helper | `CanSocketCanPcapRecorderHelper` (`PcapRecorder::IHelper`) |
| Features | `Can`, `IsoTp`, `CanExamples` in `.oppfeatures` |

### Component architecture and reuse decisions (`PLR-DESIGN`, `AR-EXT-REUSE`)

| Proposed addition | Responsibility | Required consumer | Reuse option | Reason for the choice |
| --- | --- | --- | --- | --- |
| `CanBus` (`ICanBus`) | Shared multidrop bus: CSMA/CR arbitration resolution, wired-AND ACK aggregation, Error/Overload frame superposition, propagation delay | `CanPhy` | `WireJunction` | `WireJunction` blindly rebroadcasts frames and cannot model non-destructive bitwise arbitration, ACK slot aggregation, or active error flags. |
| `CanPhy` (`ICanPhy`) | Bridges `CanMac` and `CanBus`; carrier sense, `CanSignal` TX/RX timing, configurable fault injection | `CanInterface`, `CanMac` | `EthernetCsmaPhy` | `EthernetCsmaPhy` models CSMA/CD jamming/collisions and Ethernet mPackets, incompatible with non-destructive CSMA/CR and dual-bitrate BRS/XL switching. |
| `CanMac` (`ICanMac`, extends `MacProtocolBase`) | CAN FSM: TX queue pull, arbitration retry, ACK check, hardware acceptance filter, TEC/REC error confinement, Error/Overload frames, IFS/Suspend Transmission | `CanInterface` | `MacProtocolBase` (reused as base) | Reuses INET interface registration, lifecycle, and `IPacketQueue` hooks while owning ISO 11898-1 MAC state and lightweight acceptance filtering (`QR-DESIGN-MINIMAL`). |
| `CanIdPacketComparator` | Orders queued TX frames by strict ISO 11898-1 arbitration priority, reading `CanReq` (or `CanFrameHeader` if already encapsulated) | `PacketQueue` in `CanInterface` | `PacketQueue` + `IPacketComparatorFunction` (reused) | Avoids a custom TX queue (`D-QUEUEING`) and works directly on tagged packets arriving from upper layers before `CanMac` encapsulates `CanFrameHeader`. |
| `CanSocketCanPcapRecorderHelper` | Maps `inet::can::protocol` to `LINKTYPE_CAN_SOCKETCAN` (227) and pads CC/FD records to 16 B / 72 B | `PcapRecorder` | `PcapRecorder::IHelper` (reused) | Avoids modifying sealed `src/inet/common/packet/recorder/PcapRecorder.cc` (`SR-*`, `AR-EXT-NOCORE`). |
| `IsoTp` (`IIsoTp`) | ISO 15765-2 segmentation, reassembly, flow control, `N_As`/`N_Ar`/`N_Bs`/`N_Cr` timers, addressing modes | `CanNode`, `CanApp` | None in INET | No automotive CAN transport segmentation protocol exists in INET. |
| `CanApp` | Configurable periodic, event/burst, Remote-frame auto-reply, and sink traffic generator over `can` or `isotp` (with `interfaceName` / `InterfaceReq`) | `CanNode` | `ActivePacketSource` / `PassivePacketSink` | Generic queueing sources lack CAN ID/format/DLC/RTR tagging and ISO-TP addressing; one unified `CanApp` avoids three redundant app classes. |

### State ownership boundary (`QR-STATE-OWNER`)

| Component | Owned state | Explicitly not owned |
| --- | --- | --- |
| `CanMac` | Current TX frame, arbitration-retry state, acceptance filter rules, TEC/REC counters, Error Active / Error Passive / Bus Off state, Bus-Off recovery counter, Suspend Transmission timer | Bus medium occupancy, other nodes' bids, transceiver bitrates |
| `CanPhy` | Nominal/FD/XL bitrates, stuffing mode, transceiver fault-injection schedule/BER, link-level TX/RX duration calculation | MAC error-confinement counters, arbitration resolution |
| `CanBus` | Active bus phase (`IDLE`, `ARBITRATION`, `DATA`, `ERROR_OVERLOAD`, `IFS`), pending bids, winning port, ACK participation set, propagation delay | Per-node queues, acceptance filters, TEC/REC |

### `CanNode` submodule topology

```
CanNode (extends NodeBase)
├── interfaceTable: InterfaceTable
├── pcapRecorder[numPcapRecorders]: PcapRecorder
├── app[numApps]: <default("CanApp")> like IApp
├── at: MessageDispatcher                 (app <-> isotp when present, else app <-> li)
├── isotp: <default("")> like IIsoTp      (optional; registers inet::isotp::protocol & handles inet::can::protocol on li)
├── li: MessageDispatcher                 (isotp or at <-> CAN interfaces)
└── can[numCanInterfaces]: <default("CanInterface")> like ICanInterface
      ├── egressTC (optional ITrafficConditioner)
      ├── queue: PacketQueue (comparator = CanIdPacketComparator)
      ├── mac: CanMac (owns CanAcceptanceFilter helper & TEC/REC FSM)
      ├── phy: CanPhy (thin transceiver: bitrates, timing, fault injection)
      └── ingressTC (optional ITrafficConditioner)
```

`CanNode` uses conditional wiring (`at ↔ li` only when `isotp` is absent; `at ↔ isotp ↔ li` when `isotp` is present) so `inet::can::protocol` is never registered twice on `li` (`AR-COM-REGISTRY`). When `isotp` is present, it registers both `inet::isotp::protocol` and pass-through `inet::can::protocol` services upward to `at`, intercepts CAN frames whose ID matches its `channelTable`, and passes non-matching raw CAN frames straight through between `upperLayer` and `lowerLayer`. `CanApp` registers as an RX protocol consumer on `at` only when `receiveEnabled = true` (at most one RX consumer per protocol per `CanNode` when `numApps > 1`, until a future `CanSocket` / ID-demux layer is added). Both `CanApp` and `IsoTp` attach `InterfaceReq` (defaulting to `can[0]`, or a configured `interfaceName`) so `li` dispatches unambiguously when `numCanInterfaces > 1`.

### Event-driven CSMA/CR arbitration handshake

```mermaid
sequenceDiagram
    participant A as CanMac A (ID 0x100)
    participant B as CanMac B (ID 0x200)
    participant Bus as CanBus (via CanPhy)
    Note over A,B: Bus becomes IDLE / end of 3-bit Intermission
    A->>Bus: ARBITRATION_BID (0x100, CBFF Data)
    B->>Bus: ARBITRATION_BID (0x200, CBFF Data)
    Note over Bus: Resolve bids at end of arbitrationWindow (0x100 < 0x200)
    Bus-->>B: ARBITRATION_LOST (switch to RX, keep frame in queue)
    Bus-->>B: DATA_FRAME (0x100, duration = T_frame)
    Note over Bus: At ACK slot, B (Error Active/Passive) drives ACK dominant
    Bus-->>A: TX_ACKED (TEC-- if > 0)
    Note over Bus: 3-bit Intermission -> IDLE
    B->>Bus: ARBITRATION_BID (0x200, retry)
```

### Exact ISO 11898-1:2024 arbitration order, timing formulas, and error rules

1. **On-wire arbitration precedence (ISO 11898-1:2024 Clause 10.4.2.6):** `CanBitTiming::compareArbitrationPriority()` compares the exact on-wire arbitration bit sequence MSB-first (dominant `0` beats recessive `1`):
   - Bits `0..10`: 11-bit Base ID / Priority ID.
   - Bit `11`: `RTR` (`0`=CBFF Data, `1`=CBFF Remote), `SRR` (`1` for CEFF/FEFF), `RRS` (`0` for FBFF and CAN XL).
   - Bit `12`: `IDE` (`0` for CBFF/FBFF/CAN XL; `1` for CEFF/FEFF).
   - If `IDE == 0`: Bit `13` is `r0`/`FDF` (`0` for CBFF, `1` for FBFF/CAN XL); if `FDF == 1`, Bit `14` is `res`/`XLF` (`0` for FBFF, `1` for CAN XL).
   - If `IDE == 1`: Bits `13..30` are the 18-bit Extended ID, followed by `RTR`/`RRS` (`0` Data / FD, `1` CEFF Remote) and `r1`/`FDF` (`0` CEFF, `1` FEFF).
   - Consequence for identical 11-bit IDs: `CBFF Data < FBFF < CAN XL < CBFF Remote < CEFF Data < FEFF < CEFF Remote`.
2. **Frame duration formulas (`CanBitTiming`):** With `stuffingMode @enum("exact","average","worst-case","none") = default("exact")`:
   - **Classical CAN:** `T = (N_base + 8*L + N_stuff) / R_nom`, where `N_base = 47` (CBFF) or `67` (CEFF) includes SOF(1)+Arb+Ctrl+CRC(15)+CRCdelim(1)+ACK(2)+EOF(7)+IFS(3), and `L ∈ [0..8]`.
   - **CAN FD (`BRS=1`):**
     - Nominal-rate bits: `N_nom = 30` (FBFF: SOF(1)+BaseID(11)+RRS(1)+IDE(1)+FDF(1)+res(1)+BRS(1) = 17, plus CRC-delim(1)+ACK(2)+EOF(7)+IFS(3) = 13) or `49` (FEFF: 36 + 13), plus dynamic stuff bits `N_stuff_arb` in SOF..BRS.
     - Data-rate bits: `N_data = 1(ESI) + 4(DLC) + 8*L + 4(StuffCount) + N_crc + N_fixed_stuff`, where `N_crc = 17` (`L ≤ 16`) or `21` (`L > 16`), `N_fixed_stuff = 1 + floor((4 + N_crc)/4)` (`6` for CRC-17, `7` for CRC-21; starting with a fixed stuff bit immediately before the 4-bit stuff count), plus dynamic stuff bits over ESI..Data (`N_stuff_data`).
     - `T = (N_nom + N_stuff_arb) / R_nom + (N_data + N_stuff_data) / R_fd` (when `BRS=0`, CAN FD framing—stuff-count, CRC-17/21, fixed stuff bits—still applies, with all bits transmitted at `R_nom`).
   - **CAN XL:**
     - Nominal-rate bits: `N_nom = 18 + N_stuff_arb + 14` (SOF(1)+PrioID(11)+RRS(1)+IDE(1)+FDF(1)+XLF(1)+resXL(1)+ADH(1) = 18 with dynamic stuffing + DAS nominal bits(2)+ACK(2)+EOF(7)+IFS(3) = 14).
     - Data-rate bits: `N_xl_raw = 3(DH1/DH2/DL1) + 8(SDT) + 1(SEC) + 11(DLC) + 3(SBC) + 13(PCRC) + 8(VCID) + 32(AF) + 8*L + 32(FCRC) + 4(FCP) + 2(DAS data bits) = 117 + 8*L` (with `L ∈ [1..2048]`), plus fixed stuff bits `floor(N_xl_raw / 10)` (1 fixed stuff bit every 10 bits; no dynamic stuffing in XL data phase).
     - `T = N_nom / R_nom + (N_xl_raw + floor(N_xl_raw / 10)) / R_xl`.
   - **Arbitration window & duplicate IDs:** `arbitrationWindow` is folded into the start of `T_frame` (not added on top of `T_frame`) so frame duration matches `CanBitTiming` even when cable propagation delay is non-zero. If two nodes submit identical arbitration keys in the same window (invalid in ISO 11898-1 when payloads differ), `CanBus` flags a bit error and triggers an Active Error Frame.
3. **Deterministic Error/Overload superposition rule:** When an error or overload is triggered at a single bus instant (e.g., CRC/bit error or ACK error), `CanBus` schedules an Error/Overload frame of **6 dominant bits + 8 recessive delimiter bits** (`14 / R_nom`). If a second node raises an Active Error Flag at offset `Δt ∈ (0, 6 / R_nom]` during an active flag, `CanBus` extends the dominant phase by `Δt` (capped at `12 / R_nom`) before the 8-bit delimiter.
4. **SocketCAN wire split (`AR-PKT-DUAL`, grounded in `LINKTYPE_CAN_SOCKETCAN.html` & `linux-can.h`):**
   - `CanFrameHeaderSerializer` serializes **only the header prefix** (payload remains a separate chunk in `Packet`):
     - **Classical CAN (8 B):** `can_id[4]` (**big-endian**, with `CAN_EFF_FLAG=0x80000000`, `CAN_RTR_FLAG=0x40000000`, `CAN_ERR_FLAG=0x20000000`) + `len[1]` (`0..8`) + `flags/pad[1]` (`0x00`) + `res0[1]` (`0x00`) + `len8_dlc[1]` (`0` or `9..15` when `len == 8`). For RTR frames, `len` stores the requested DLC while 0 payload octets follow.
     - **CAN FD (8 B):** `can_id[4]` (**big-endian**) + `len[1]` (`0..64`) + `flags[1]` (**must set `CANFD_FDF=0x04`**, plus `CANFD_BRS=0x01`, `CANFD_ESI=0x02`) + `res[2]` (`0x0000`).
     - **CAN XL (12 B, mixed endianness per `LINKTYPE_CAN_SOCKETCAN.html`):** `prio[4]` (**big-endian**, 11-bit Priority ID in bits `0..10`, 8-bit VCID in bits `16..23`, `CANXL_VCID_OFFSET=16`) + `flags[1]` (**must set `CANXL_XLF=0x80`**, plus `CANXL_SEC=0x01`, `CANXL_RRS=0x02`) + `sdt[1]` + `len[2]` (**little-endian**, `1..2048`) + `af[4]` (**little-endian**).
   - `CanSocketCanPcapRecorderHelper` (in `C6`) writes `LINKTYPE_CAN_SOCKETCAN` (227) records using `CanFrameHeaderSerializer` + payload, optionally padding Classical frames to 16 B (`can_frame`) and CAN FD frames to 72 B (`canfd_frame`), or emitting unpadded frames (`8..16` B CC, `8..72` B FD with `CANFD_FDF=0x04`, `13..2060` B XL with `CANXL_XLF=0x80`) as permitted by `LINKTYPE_CAN_SOCKETCAN.html`.
5. **Lifecycle (`AR-LIFE-OPERATIONS`):** `CanMac`, `CanPhy`, and `IsoTp` create self-message timers in `initialize()`, cancel them in `handleStopOperation()` / `handleCrashOperation()` (withdrawing any active bus participation from `CanBus`), reuse them on `handleStartOperation()`, and delete them in destructors.

## 5. Affected components and compatibility

- **New directories (all unsealed):** `src/inet/linklayer/can/`, `src/inet/physicallayer/wired/can/`, `src/inet/transportlayer/isotp/`, `src/inet/applications/canapp/`, `src/inet/node/can/`, `examples/can/`, `tests/protocol/can/`, `tests/protocol/isotp/`, `tests/unit/CanBitTiming_1.test`, `tests/module/can_lifecycle.test`, `tests/module/can_pcap_socketcan.test`.
- **Modified existing files:** Only `.oppfeatures` (adding `Can`, `IsoTp`, `CanExamples`). Zero files under `src/inet/common/` (including sealed `src/inet/common/packet/`), `src/inet/networklayer/`, or existing node types are modified.
- **Compatibility:** Strictly additive. Zero breaking changes to existing NED parameters, C++ APIs, packet formats, or recorded baselines.

## 6. Future commits and dependencies

| Commit and proposed subject | Dependencies | Detailed entry |
| --- | --- | --- |
| `C1: Can: add protocol identity, frame headers, bit-timing utilities, and header serializer` | none | [C1](#c1-can-add-protocol-identity-frame-headers-bit-timing-utilities-and-header-serializer) |
| `C2: Can: add shared CAN bus, PHY, Classical CAN MAC, interface, and ECU node` | `C1` | [C2](#c2-can-add-shared-can-bus-phy-classical-can-mac-interface-and-ecu-node) |
| `C3: Can: add CAN FD dual-bitrate (BRS) and 64-byte payload support` | `C2` | [C3](#c3-can-add-can-fd-dual-bitrate-brs-and-64-byte-payload-support) |
| `C4: Can: add CAN XL 2048-byte payload and SDT/VCID/AF support` | `C3` | [C4](#c4-can-add-can-xl-2048-byte-payload-and-sdtvcidaf-support) |
| `C5: Can: add ISO 11898-1 error confinement (TEC/REC), Error/Overload frames, and Bus-Off recovery` | `C4` | [C5](#c5-can-add-iso-11898-1-error-confinement-tecrec-erroroverload-frames-and-bus-off-recovery) |
| `C6: Can: add SocketCAN PCAP recorder helper and TShark validation` | `C5` | [C6](#c6-can-add-socketcan-pcap-recorder-helper-and-tshark-validation) |
| `C7: IsoTp: add ISO 15765-2 segmentation, reassembly, and flow control` | `C4` | [C7](#c7-isotp-add-iso-15765-2-segmentation-reassembly-and-flow-control) |
| `C8: Can: add runnable examples and feature-matrix packaging` | `C6`, `C7` | [C8](#c8-can-add-runnable-examples-and-feature-matrix-packaging) |

### C1: Can: add protocol identity, frame headers, bit-timing utilities, and header serializer

Dependencies: none.
Purpose and scope: Establish the CAN data model, header-prefix serialization, introspection, and pure protocol math in `src/inet/linklayer/can/common/` and `.oppfeatures` (`Can` feature).

**Protocol gap and non-applicability of protocol tests:** Introduces value types, pure bit-timing/CRC/arbitration helpers, and serializers without a runnable MAC/PHY exchange. Protocol tests (`TR-PLAN-PROTOCOL`) do not apply to `C1`; unit tests directly verify the pure functions and serialization round-trips.

**Proposed implementation:**
- `CanProtocol.h/.cc`: self-registering `const Protocol protocol("can", "CAN", Protocol::LinkLayer)` in `namespace inet::can`.
- `CanFrameHeader.msg` and `CanTag.msg` (`CanReq`, `CanInd`, `CanErrorInd`).
- `CanFrameHeaderSerializer.h/.cc`: serializes/deserializes the 8 B (CC/FD) or 12 B (XL) SocketCAN header prefix, registered via `ChunkSerializerRegistry`.
- `CanProtocolDissector.h/.cc` and `CanProtocolPrinter.h/.cc`.
- `CanBitTiming.h/.cc`: DLC-to-length maps (CC/FD/XL), CRC-15/17/21/13/32, bit-stuffing counters, on-wire arbitration comparator, and exact/average/worst-case frame duration formulas.
- `CanIdPacketComparator.h/.cc`: `IPacketComparatorFunction` reading `CanReq` (or `CanFrameHeader` fallback).
- `.oppfeatures`: add `Can` feature.

**Existing tests:** None exist.
**Task: Write unit tests.** Add `tests/unit/CanBitTiming_1.test` verifying DLC tables, CRC vectors, exact on-wire arbitration order (`CBFF Data < FBFF < CAN XL < CBFF Remote < CEFF Data < FEFF < CEFF Remote`), CC/FD/XL duration formulas, and `CanFrameHeaderSerializer` round-trips.
**Verification:** Proposed command: `opp_run_unit_tests --load . -p inet -m debug -f 'CanBitTiming_1\.test'`. Limits: covers pure math and header serialization, not bus arbitration or MAC FSM.

### C2: Can: add shared CAN bus, PHY, Classical CAN MAC, interface, and ECU node

Dependencies: `C1`.
Purpose and scope: Implement `ICanBus`, `CanBus`, `ICanPhy`, `CanPhy`, `CanSignal` (`src/inet/physicallayer/wired/can/`), `ICanMac`, `ICanInterface`, `CanMac` (with owned `CanAcceptanceFilter`), `CanInterface` (`src/inet/linklayer/can/`), `CanNode` (with `pcapRecorder[numPcapRecorders]`, `src/inet/node/can/`), and `CanApp` (`src/inet/applications/canapp/`).

**Current protocol bug or gap:** INET lacks a CAN bus and Classical CAN MAC implementing ISO 11898-1:2024 Clause 10 (CBFF/CEFF framing, non-destructive CSMA/CR arbitration, ACK slot, IFS, hardware acceptance filtering).

**Proposed correction:** Add event-driven `CanBus` + `CanPhy` + `CanMac` + `CanInterface` + `CanNode` + `CanApp` using `C1` headers, tags, `CanBitTiming`, and `CanIdPacketComparator`.

**Existing tests:** None exist.

**Task: Write protocol tests.** Add `ProtocolTester` cases:
- `tests/protocol/can/Iso11898Arbitration.test`: Three `CanNode` ECUs on a 500 kbps `CanBus` simultaneously send CBFF `0x100`, CBFF `0x200`, and CEFF `0x10000001` at `t = 1 ms` (plus Data vs Remote on `0x120`). Assert via `on("ecu*.can[0].mac").signal("packetSentToLower")` and `signal("packetReceivedFromLower")` with `filterPacket("can.canId == ...")` that `0x100` completes first, `0x200` retries after 3-bit Intermission with zero drops, and Data beats Remote on `0x120`. Fails before `C2` (modules absent); passes after `C2`.
- `tests/protocol/can/Iso11898ClassicalCanExchange.test`: Two ECUs exchange 0 B and 8 B CBFF/CEFF frames at 500 kbps (`stuffingMode = "exact"` and `"none"`). Assert `packetReceivedFromLower` timestamps match Section 4 duration formulas within 1 ns and `CanInd` fields match.
- `tests/protocol/can/Iso11898AcceptanceFilter.test`: Receiver with filter `id=0x200, mask=0x7F0` emits `packetSentToUpper` with `CanInd::canId == 0x205` (checked via `.filterEvent(...)` on the `CanInd` tag, since `CanFrameHeader` is popped before upward delivery) and `never(on("ecuB.can[0].mac").signal("packetSentToUpper").filterEvent(... canInd->getCanId() == 0x305))` while still ACKing `0x305` on the bus.

**Task: Write the reviewer document.** Add `tests/protocol/can/can-bus-arbitration-and-classical.md` associated with `C2`, including Mermaid sequence diagrams for simultaneous CSMA/CR arbitration and Classical CAN frame/IFS timing.

**Verification:** Proposed command: `opp_run_protocol_tests -m debug -w '^tests/protocol/can$' -f '^Iso11898(Arbitration|ClassicalCanExchange|AcceptanceFilter)\.test$'`. Limits: Classical CAN nominal-rate operation without FD/XL or error confinement.

### C3: Can: add CAN FD dual-bitrate (BRS) and 64-byte payload support

Dependencies: `C2`.
Purpose and scope: Extend `CanMac`, `CanPhy`, and `CanBus` for ISO 11898-1:2024 CAN FD frames (FBFF/FEFF, DLC 0–15 up to 64 B, BRS dual bitrate, ESI, CRC-17/21 + stuff-count).

**Current protocol bug or gap:** After `C2` (assumed parent), `CanMac`/`CanPhy` only support Classical CAN up to 8 B at a single nominal bitrate and cannot switch to `dataBitrate` when `BRS=1`.

**Proposed correction:** Enable FD frame formatting in `CanMac`, dual-bitrate duration computation in `CanPhy`, DLC-to-length validation (`{0..8, 12, 16, 20, 24, 32, 48, 64}` B), ESI propagation on `CanInd`, and rejection of `FDF=1 && RTR=1`.

**Existing tests:** None exist.

**Task: Write protocol tests.** Add `ProtocolTester` cases:
- `tests/protocol/can/Iso11898CanFdBrs.test`: 500 kbps nominal / 2 Mbps data bus; send 64 B FD frame with `BRS=0` then `BRS=1`. Assert via `packetSentToLower` / `packetReceivedFromLower` timestamps that both deliver 64 B intact and `BRS=1` duration matches Section 4's dual-rate formula within 1 ns. Fails before `C3` (FD rejected / single-rate); passes after `C3`.
- `tests/protocol/can/Iso11898CanFdDlcAndEsi.test`: Verify non-linear DLC lengths (12, 24, 48, 64 B), CBFF vs FBFF arbitration on identical 11-bit ID, and `can.esi` propagation.

**Task: Write the reviewer document.** Add `tests/protocol/can/can-fd-support.md` associated with `C3`, including a Mermaid timing diagram contrasting `BRS=0` vs `BRS=1`.

**Verification:** Proposed command: `opp_run_protocol_tests -m debug -w '^tests/protocol/can$' -f '^Iso11898CanFd(Brs|DlcAndEsi)\.test$'`. Limits: does not cover CAN XL or error-passive ESI toggling (`C5`).

### C4: Can: add CAN XL 2048-byte payload and SDT/VCID/AF support

Dependencies: `C3`.
Purpose and scope: Extend `CanMac`, `CanPhy`, `CanBus`, and `CanMac`'s acceptance filter for ISO 11898-1:2024 CAN XL frames (11-bit Priority ID, 1–2048 B payload, SDT, SEC, VCID, AF, PCRC-13, FCRC-32, fixed-stuffing data phase at `xlDataBitrate`).

**Current protocol bug or gap:** After `C3` (assumed parent), frames are limited to 64 B CAN FD and lack CAN XL header fields (SDT, VCID, AF), XL arbitration precedence (`FDF=1, XLF=1`), and XL fixed-stuffing data-phase timing.

**Proposed correction:** Add CAN XL TX/RX path in `CanMac`/`CanPhy`/`CanBus` with `xlDataBitrate` parameter (up to 20 Mbps), 1–2048 B payload bounds, fixed stuff-bit data-phase duration calculation, and VCID+AF acceptance filter matching.

**Existing tests:** None exist.

**Task: Write protocol tests.** Add `ProtocolTester` cases:
- `tests/protocol/can/Iso11898CanXlPayload.test`: 500 kbps nominal / 10 Mbps XL data bus; send 1 B, 512 B, and 2048 B CAN XL frames with SDT, SEC, VCID, and AF populated. Assert `packetReceivedFromLower` payload length, `filterPacket("can.xlf == true && can.vcid == ...")`, and exact XL frame duration within 1 ns. Fails before `C4`; passes after `C4`.
- `tests/protocol/can/Iso11898CanXlPriorityAndVcid.test`: Verify mixed CBFF/FBFF/XL arbitration on identical 11-bit ID (`CBFF < FBFF < XL`) and VCID+AF acceptance filtering.

**Task: Write the reviewer document.** Add `tests/protocol/can/can-xl-support.md` associated with `C4`, including Mermaid diagrams of mixed CC/FD/XL arbitration and XL arbitration-vs-data phase switching.

**Verification:** Proposed command: `opp_run_protocol_tests -m debug -w '^tests/protocol/can$' -f '^Iso11898CanXl(Payload|PriorityAndVcid)\.test$'`. Limits: assumes error-free bus until `C5`.

### C5: Can: add ISO 11898-1 error confinement (TEC/REC), Error/Overload frames, and Bus-Off recovery

Dependencies: `C4`.
Purpose and scope: Implement ISO 11898-1:2024 Clause 12 error confinement, Active/Passive Error frames, Overload frames, Suspend Transmission, and Bus-Off recovery in `CanMac`, `CanPhy`, and `CanBus`.

**Current protocol bug or gap:** After `C4` (assumed parent), `CanMac` does not track TEC/REC, does not emit Error/Overload frames on bus errors or missing ACK, and never transitions to Error Passive or Bus Off.

**Proposed correction:** Add TEC/REC state machine in `CanMac` (emitting `canErrorStateChanged` and `canTecChanged`/`canRecChanged` signals; setting FD `ESI=1` and 8-bit Suspend Transmission when Error Passive; 128 × 11-recessive-bit Bus-Off recovery), deterministic Error/Overload superposition in `CanBus`, fault injection in `CanPhy` (`errorFrameSchedule` / `bitErrorRate`), and lifecycle timer cleanup.

**Existing tests:** None exist.

**Task: Write protocol tests.** Add `ProtocolTester` cases:
- `tests/protocol/can/Iso11898ErrorConfinement.test`: Inject 16 TX errors on ECU A; assert `on("ecuA.can[0].mac").signal("canErrorStateChanged").filterValue(ERROR_PASSIVE)` at TEC = 128, subsequent FD frame carries `can.esi == true` and 8-bit Suspend Transmission delay, and successful TX decrements TEC. Fails before `C5`; passes after `C5`.
- `tests/protocol/can/Iso11898BusOffRecovery.test`: Drive ECU A past TEC > 255; assert `canErrorStateChanged` to `BUS_OFF`, `never(on("ecuA.can[0].mac").signal("packetSentToLower"))` while ECU B and C continue exchanging frames, followed by recovery to `ERROR_ACTIVE` after 128 × 11 recessive bits.
- `tests/protocol/can/Iso11898ErrorAndOverloadFrames.test`: Verify Active Error Flag aborts an in-flight frame for all nodes and triggers retransmission; ACK error on a lone node increments TEC up to Error Passive (`TEC = 128`) and then **stops** incrementing TEC per ISO 11898-1:2024 Clause 12.1.4.2 Exception 1 (remaining Error Passive rather than going Bus Off); and Overload Frame delays the next frame by `14 / R_nom`.
- `tests/module/can_lifecycle.test`: Stop and restart (and crash) an active `CanNode` via `LifecycleController` mid-transmission; assert pending timers are cancelled, `CanBus` withdraws the stopped port without hanging, no send occurs while down, and normal TX/RX resumes after restart.

**Task: Write the reviewer document.** Add `tests/protocol/can/can-error-confinement.md` associated with `C5`, including a Mermaid `stateDiagram-v2` of Error Active / Error Passive / Bus Off transitions and a sequence diagram of Active Error Flag abort + retransmission.

**Verification:** Proposed commands: `opp_run_protocol_tests -m debug -w '^tests/protocol/can$' -f '^Iso11898(ErrorConfinement|BusOffRecovery|ErrorAndOverloadFrames)\.test$'` and `opp_run_module_tests --load . -p inet -m debug -f 'can_lifecycle\.test'`. Limits: event-level frame/slot error injection, not per-bit sampling error.

### C6: Can: add SocketCAN PCAP recorder helper and TShark validation

Dependencies: `C5`.
Purpose and scope: Add `CanSocketCanPcapRecorderHelper` in `src/inet/linklayer/can/common/` implementing `PcapRecorder::IHelper` for `LINKTYPE_CAN_SOCKETCAN` (DLT 227) across CC, FD, and XL frames without modifying sealed `src/inet/common/packet/`.

**Protocol gap and test category:** This commit adds a PCAP export adapter rather than a new on-wire bus exchange; verification uses a module test (`tests/module/can_pcap_socketcan.test`) that inspects the written PCAP file directly and runs `tshark` for external validation (`TR-VALIDATE-EXTERNAL`), so a `tests/protocol/` reviewer document does not apply.

**Proposed implementation:** Register `CanSocketCanPcapRecorderHelper` (`Register_Class`) returning `LINKTYPE_CAN_SOCKETCAN` for `inet::can::protocol`, serializing `CanFrameHeader` + payload and padding CC frames to 16 B (`can_frame`) and FD frames to 72 B (`canfd_frame`), with CAN XL written as `12 + len` B (`canxl_frame`).

**Existing tests:** None exist.

**Task: Write module test.** Add `tests/module/can_pcap_socketcan.test`: Run a 2-ECU bus exchanging CBFF, CEFF, Remote, CAN FD (64 B, BRS+ESI), and CAN XL (256 B, SDT/VCID/AF) frames with `CanNode`'s `PcapRecorder` configured with `helpers = "inet::can::CanSocketCanPcapRecorderHelper"`. Verify PCAP global header link-type 227 and exact byte layouts in `%postrun-command`, and when `tshark` is installed, verify `tshark -r` decodes all frames without malformed-packet warnings.

**Verification:** Proposed command: `opp_run_module_tests --load . -p inet -m debug -f 'can_pcap_socketcan\.test'`. Limits: `tshark` CAN XL decoding depends on host `tshark` version; byte-level assertions run unconditionally.

### C7: IsoTp: add ISO 15765-2 segmentation, reassembly, and flow control

Dependencies: `C4`.
Purpose and scope: Implement ISO-TP transport protocol in `src/inet/transportlayer/isotp/` (`IsoTpProtocol` defining `inet::isotp::protocol`, `IsoTpHeader` + serializer/dissector/printer, `IsoTpTag`, `IIsoTp`, `IsoTp`), wire optional `isotp` in `CanNode`, add ISO-TP mode to `CanApp`, and add `IsoTp` feature to `.oppfeatures`.

**Current protocol bug or gap:** INET has no ISO 15765-2 transport layer to segment payloads larger than a single CAN/CAN-FD frame or enforce Flow Control (`BS`, `STmin`, `WAIT`, `OVFLW`) and `N_*` timing supervision.

**Proposed correction:** Implement `IsoTp` over `inet::can::protocol` via `MessageDispatcher` (`D-REGISTRY`), supporting SF/FF/CF/FC PCI encoding for Classical CAN (8 B) and CAN FD (up to 64 B with SF/FF escape lengths, plus optional `maxPayloadLength` override for experimental CAN XL), Normal/NormalFixed/Extended addressing (mapped via a configurable `channelTable` parameter `(localAddr, remoteAddr) <-> (txCanId, rxCanId)` or explicit `IsoTpReq` CAN IDs), optional byte padding, `BS`/`STmin`/`N_WFTmax`, and the four observable timers (`N_As`, `N_Ar`, `N_Bs`, `N_Cr`).

**Existing tests:** None exist.

**Task: Write protocol tests.** Add `ProtocolTester` cases:
- `tests/protocol/isotp/Iso15765SingleAndMultiFrame.test`: Transfer 5 B (SF), 100 B (FF+FC+CF on Classical CAN with SN wrap-around past 15), and 5000 B (32-bit escape FF_DL on CAN FD). Assert `on("ecuB.isotp").signal("packetSentToUpper")` delivers exact reassembled payloads and `on("ecuA.isotp").signal("packetSentToLower")` emits the expected `IsoTpHeader` PCI sequence (`SF`, `FF`, `CF` with SN wrap-around; because CAN headers carry no next-protocol field, `CanProtocolDissector` dissects payloads via `&Protocol::unknown`, so PCI assertions target `ecuA.isotp` or the typed `IsoTpHeader` chunk). Fails before `C7`; passes after `C7`.
- `tests/protocol/isotp/Iso15765FlowControlAndTimers.test`: Verify `BS=2` pauses after 2 CFs until next `FC(CTS)`, `STmin=5ms` spaces consecutive CFs by ≥5 ms, `FC(WAIT)` up to `N_WFTmax` vs abort on exceeding `N_WFTmax`, `FC(OVFLW)` abort, and `N_Bs`/`N_Cr` timeout error indications.
- `tests/protocol/isotp/Iso15765CanFdAndAddressing.test`: Verify CAN FD padding to valid DLC (12/16/64 B) and Normal Fixed / Extended addressing (`N_TA` in byte 0).

**Task: Write the reviewer document.** Add `tests/protocol/isotp/isotp-transport.md` associated with `C7`, including Mermaid sequence diagrams for multi-frame FF/FC(CTS)/CF with block size and `FC(WAIT)` / `N_Cr` timeout handling.

**Verification:** Proposed command: `opp_run_protocol_tests -m debug -w '^tests/protocol/isotp$' -f '^Iso15765.*\.test$'`. Limits: covers 1-to-1 physical addressing and functional SF broadcast; does not model UDS (ISO 14229) application semantics.

### C8: Can: add runnable examples and feature-matrix packaging

Dependencies: `C6`, `C7`.
Purpose and scope: Add runnable examples under `examples/can/` (Classical CAN arbitration, CAN FD mixed-rate, CAN XL high-payload, Error/Bus-Off, ISO-TP diagnostics, SocketCAN PCAP) and `.oppfeatures` entry `CanExamples`.

**Protocol gap and non-applicability of protocol tests:** Packaging and example networks add no new protocol logic; protocol tests from `C2`–`C5` and `C7` cover all protocol claims.

**Verification:** Smoke-run each `examples/can/` configuration in Cmdenv (`inet -u Cmdenv -c <config> --sim-time-limit=1s`) and verify feature-off compilation (`opp_featuretool disable Can IsoTp && make -j$(nproc) MODE=debug`, then re-enable).

## 7. Verification methods and expected results

All checks below are **planned** (no code exists yet; no tests have been executed). Follow [run-the-gates.md](../../doc/project/guide/run-the-gates.md) for every commit:

1. **Fresh build before tests:**
   ```bash
   make -j$(nproc) MODE=debug
   ```
   And before final push:
   ```bash
   make -j$(nproc) MODE=release
   ```
2. **Focused unit, module, and protocol tests:** Run each commit's explicit selector listed in Section 6 (`opp_run_unit_tests`, `opp_run_module_tests`, `opp_run_protocol_tests`).
3. **Architecture, naming, interface, and seal gates:**
   ```bash
   doc/project/enforcement/check-architecture.sh src/inet/linklayer/can src/inet/physicallayer/wired/can src/inet/transportlayer/isotp
   doc/project/enforcement/check-naming.sh --base origin/master
   doc/project/enforcement/check-interfaces.sh
   doc/project/enforcement/check-source-seals.sh --base origin/master
   ```
4. **Feature-off matrix check (`TR-CI-FEATURE-MATRIX`):** Disable `Can` and `IsoTp` via `opp_featuretool` and verify a clean build of the rest of INET, proving zero core-to-CAN dependency leaks.

## 8. Risks, unresolved decisions, and approval scope

- **Unresolved checkout SHA:** Because `.git` points to a parent worktree outside the sandbox, record the exact `git rev-parse HEAD` at the start of implementation.
- **Paywalled ISO PDFs:** `bosch-can-spec-2.0.pdf`, `linux-can.h`, `linux-socketcan-can.rst`, `LINKTYPE_CAN_SOCKETCAN.html`, `wireshark-packet-socketcan.c`, `linux-iso15765-2.rst`, and `linux-can-isotp.h` are stored in `../inet-standards/` and directly verify Classical CAN, SocketCAN DLT 227 (including CAN XL mixed endianness), and ISO-TP API/addressing. Official ISO 11898-1:2024 and ISO 15765-2:2024 PDFs are paywalled; if licensed copies are added to `../inet-standards/`, verify exact clause numbers and CAN XL bit-stuffing edge cases against them during `C1`–`C7`.
- **Simultaneous arbitration window:** In `CanBus`, nodes waking from the same Intermission submit bids at identical `simTime()`. Default `arbitrationWindow = maxPropagationDelay` (capped at half a nominal bit time) with a warning if configured cable delay violates the ISO 11898-1 bit-time budget.
- **Permissions and seals:** No sealed paths (`src/inet/common/packet/`) or recorded baselines are modified, so no separate seal or baseline permission is required.
- **Approval scope:** Approving this plan authorizes implementing commits `C1` through `C8` under the scope and constraints above. Any material change to scope, public contracts, or sealed paths requires renewed approval under [PLR-REVISION](../../doc/project/rule/planning.md#plr-revision).
