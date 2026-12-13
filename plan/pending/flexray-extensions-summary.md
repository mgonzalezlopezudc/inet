# INET FlexRay Extensions — Human Companion Summary (Revision 10)

> **Kind:** reference · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [flexray-extensions.md](flexray-extensions.md)

**Source plan:** [flexray-extensions.md](flexray-extensions.md) (Revision 10, base branch `inet-flexray` at `cdb9c77d010b`).
The 20 implementation commits through `f8f1ed4d7f` are integrated into `inet-automotive`. The [plan's closeout](flexray-extensions.md#14-approval-gates-verification-checks-and-completion) records verification and calibration.

---

## 1. Executive Overview & Gate Resolution

Revision 10 turns INET's digital 10 Mbit/s TT-D FlexRay protocol model into a reproducible real-time communication, fault-injection, and dependability study platform across **20 dependency-ordered commits**:

| Track | Commits | What it adds | Gate status |
| --- | --- | --- | --- |
| **A. Sync correctness & recovery** | `C1`, `C2a`, `C2` | Per-cycle local sync initialization (`beginCycle`), unified normal clock-error classification (`EXCEEDS_BOUNDS > MISSING_TERM > VALID`), and automatic `NORMAL_PASSIVE` → `NORMAL_ACTIVE` recovery (`pAllowPassiveToActive` 0–31). | **G1 & G2 resolved** via local PS10 v3.0.1 SDL figures |
| **B. Controlled faults** | `C3`, `C4`, `C5` | Quiescent runtime star-branch isolation (`C3`), whole-element digital-link omission (`C4`), and deterministic single-bit wire corruption (`C5`) via `FlexRayFaultLink`. | **G3 resolved** on OMNeT++ `6.5.0` (`FlexRayFaultLink` selected) |
| **C. Workloads & redundancy** | `C6`, `C7`, `C8`, `C14` | Multi-stream periodic & sporadic traffic in `FlexRayDemoApp`, 8-byte serialized application identity, explicit `<reception>` mapping, and cross-channel `latestValue` suppression. | Ready (`G4` routine fixture check at `C6`) |
| **D. Observation & offline analysis** | `C9`, `C10`, `C11`, `C12`, `C12a`, `C13` | Optional `FlexRayEventRecorder` (`application-events.tsv`, `buffer-events.tsv`, `wire-events.tsv`, `manifest.json`) plus exact-decimal Python analyzers for latency, deadlines, goodput, AoI, buffer outcomes, and directed wire utilization. | Ready (`G5` routine feature-isolation check) |
| **E. Oscillator drift & showcases** | `C15`, `C15a`, `C16`, `C17` | Scripted oscillator drift test (`C15`) & showcase (`C15a`), dependability showcase (`C16`), and workload performance showcase (`C17`). | `C15` ready; `C15a`/`C16`/`C17` need reference-run calibrations (`G6`, `G7a`, `G7b`) |

### What G1, G2, and G3 Established

- **G1 (PS10 v3.0.1 Figures 8-6 p. 202, 8-13 p. 211, 8-14 p. 212, 8-17 p. 216, 8-18 p. 218)**: Confirmed per-cycle initialization (`beginCycle`), Boolean overflow return on `measure()` with pair-scoped `localId` protection, `NOSYNC` accepting single-sample correction (`size == 1`) while `SYNC` requires remote evidence (`size >= 2`), and keeping `startupIdentities.clear()` strictly on even cycles.
- **G2 (PS10 v3.0.1 Figures 2-15 p. 62, 2-16 p. 64, 2-17 p. 66, 2-18 p. 68)**: Confirmed **`C2a` is a genuine normative bug fix** (under `EXCEEDS_BOUNDS`, `vClockCorrectionFailed` remains unchanged, whereas parent code increments it on mixed odd errors with `halting = false`). Also pinned two critical `NORMAL_PASSIVE` rules from Figure 2-18:
  1. `EXCEEDS_BOUNDS` with `pAllowHaltDueToClock = false` resets `vAllowPassiveToActive := 0` **even on an even cycle** while leaving `vClockCorrectionFailed` untouched.
  2. On odd `MISSING_TERM` in `NORMAL_PASSIVE`, `vClockCorrectionFailed` increments up to `gMaxWithoutClockCorrectionFatal - 1` and **saturates** there when `halting = false` (and triggers `HALT` when `halting = true`). On odd `WITHIN_BOUNDS`, `vAllowPassiveToActive` increments up to `pAllowPassiveToActive - 1`, saturates there, and tests `zRxStartupPairs` (`>= 1` coldstart, `>= 2` ordinary).
- **G3 (Disposable OMNeT++ `6.5.0` / INET `4.7.0` kernel experiment)**: Testing `ScenarioManager::set-channel-param` (`disabled = true`) on `FlexRayWire` (`cDatarateChannel::MULTI`) proved that **shortening an omitted transmission crashes the OMNeT++ kernel** (`The transmission transmissionId=... references was not found`) in both `OmissionPlusShorten` and `RestoreDuringOmittedPlusShorten`. Because FlexRay PHYs shorten frames on dynamic cutoff (`ABORT`) and stop/crash, **`FlexRayFaultLink` (a 2-port `WireJunction` specialization)** is selected for both `C4` and `C5`.

---

## 2. Commit Dependency & Calibration Map

All architectural design blockers (`G1`–`G3`) are closed; only routine implementation checks (`G4`/`G5`) and reference-run calibrations (`G6`, `G7a`, `G7b`) remain for the three showcases.

```mermaid
flowchart TD
    P0["P0: Baseline build and tests"]

    subgraph SyncTrack["Track A: Sync and Recovery (G1/G2 resolved)"]
        C1["C1: Per-cycle local sync init"]
        C2a["C2a: Classify normal clock results"]
        C2["C2: Passive-to-active recovery"]
    end

    subgraph FaultTrack["Track B: Controlled Faults (G3 resolved)"]
        C3["C3: Quiescent star branch isolation"]
        C4["C4: FlexRayFaultLink omission"]
        C5["C5: Encoded-bit corruption"]
    end

    subgraph AppTrack["Track C and D: Workloads, Observation, Analysis"]
        C6["C6: Periodic traffic streams"]
        C7["C7: Sporadic traffic streams"]
        C8["C8: Serialized app identity"]
        C9["C9: App events and EventRecorder"]
        C10["C10: Latency, deadline, goodput"]
        C11["C11: Age of Information analysis"]
        C12["C12: Buffer and slot observations"]
        C12a["C12a: Offline buffer analysis"]
        C13["C13: Directed wire utilization"]
        C14["C14: Latest-value redundancy"]
    end

    subgraph ExpTrack["Track E: Drift and Showcases"]
        C15["C15: Scripted drift verification"]
        G6{"G6: Calibrate NIT step times"}
        C15a["C15a: Scripted drift showcase"]
        G7a{"G7a: Calibrate dependability run"}
        C16["C16: Dependability showcase"]
        G7b{"G7b: Calibrate workload phases"}
        C17["C17: Workload performance showcase"]
    end

    P0 --> C1 --> C2a --> C2
    P0 --> C3
    P0 --> C4 --> C5
    P0 --> C6
    P0 --> C15 --> G6 --> C15a

    C6 --> C7
    C6 --> C8 --> C9
    C9 --> C10 --> C11
    C9 --> C12 --> C12a
    C9 --> C13
    C8 --> C14
    C9 --> C14

    C2 --> G7a
    C3 --> G7a
    C5 --> G7a
    C11 --> G7a
    C14 --> G7a
    G7a --> C16

    C4 --> G7b
    C11 --> G7b
    C12a --> G7b
    C13 --> G7b
    C14 --> G7b
    G7b --> C17
```

---

## 3. System Class & Module Relationships

Every new class, signal, and helper has an explicit owner and feature-package boundary (`FlexRay` protocol core vs `FlexRayExamples` application & measurement layer). No core INET classes (`WireJunction`, `ScenarioManager`, `Packet`) or `FlexRayPhy` are modified.

```mermaid
classDiagram
    direction TB

    class IScriptable {
        <<interface>>
        +processCommand(node)
    }

    class FlexRayClusterConfiguration {
        +getCycle()
        +getNode(name)
        -allowPassiveToActive : int
    }

    class FlexRayController {
        -buffers : map~BufferKey, TransmitBuffer~
        -slots : array~Slot, 2~
        -missingDoubleCycles : int
        -passiveRecoveryPairs : int
        +bufferEvent : simsignal_t
        +frameRejected : simsignal_t
        +updateBuffer(packet)
        +assembleFrame(ch, slotId)
        +commitTransmission(slot)
        +cancelSchedule()
        +clearController()
        +advanceCycle()
    }

    class TransmitBuffer {
        +configuration : FlexRayTransmitConfiguration*
        +payload : Ptr~Chunk~
        +version : uint64_t
        +valid : bool
    }

    class Slot {
        +selected : TransmitBuffer*
        +version : uint64_t
        +frameSent : bool
        +snapshotValid : bool
    }

    class FlexRayClockCorrection {
        -localIncluded : bool
        -localId : int
        +beginCycle(cap, localId, cycle, includeLocal, ch)
        +measure(id, ch, cycle, dev) bool
        +getOffset(cycle, limit) Term
        +getRate(prevRate, damp, limit) Term
    }

    class FlexRayBufferEvent {
        <<cObject C12>>
        +event : Kind
        +key : optional~FlexRayBufferKey~
        +version : uint64_t
        +previousValidVersion : optional~uint64_t~
        +frameSent : bool
        +reason : string
    }

    class FlexRayDemoApp {
        -configuration : ModuleRefByPar
        -txStreams : vector~StreamState~
        -rxMappings : map~SlotCh, RxStream~
        -highestSeq : map~uint32_t, uint32_t~
        +applicationEvent : simsignal_t
    }

    class FlexRayApplicationIdentity {
        <<codec helper C8>>
        +encodePrefix(streamId, seq) bytes
        +decodePrefix(bytes) pair
    }

    class FlexRayApplicationEvent {
        <<cObject C9/C14>>
        +event : Kind
        +streamId : optional~uint32_t~
        +sequence : optional~uint32_t~
        +channel : optional~FlexRayChannel~
        +usefulBytes : optional~int~
        +rejectionReason : string
    }

    class FlexRayActiveStar {
        -enabled : vector~bool~
        -ingress : map~long, Ingress~
        +branchStateChanged : simsignal_t
        +processCommand(node)
    }

    class WireJunction {
        #txList : vector~TxInfo~
        #pruneFinishedTransmissions()
    }

    class FlexRayFaultLink {
        -enabled : bool
        -corruptionArmed : bool
        -armedIngressPort : int
        -armedBitIndex : int
        +linkStateChanged : simsignal_t
        +frameCorrupted : simsignal_t
        +processCommand(node)
    }

    class FlexRayPhy {
        +wireReceptionStarted : simsignal_t
        +wireReceptionUpdated : simsignal_t
        +isUp() bool
    }

    class NodeStatus {
        +nodeStatusChanged : simsignal_t
    }

    class ConstantDriftOscillator {
        +driftRateChanged : simsignal_t
        +processCommand(node)
    }

    class FlexRayEventRecorder {
        <<optional listener C9/C12/C13>>
        +receiveSignal()
        +finish()
    }

    class OfflineAnalyzers {
        <<Python C10/C11/C12a/C13>>
        +application_analysis.py
        +buffer_analysis.py
        +wire_analysis.py
    }

    FlexRayController --> FlexRayClusterConfiguration : reads schedule
    FlexRayController *-- FlexRayClockCorrection
    FlexRayController *-- "2" Slot
    FlexRayController *-- "0..*" TransmitBuffer
    Slot --> "0..1" TransmitBuffer : selected
    FlexRayController ..> FlexRayBufferEvent : emits synchronously
    FlexRayDemoApp --> FlexRayClusterConfiguration : validates tx and rx
    FlexRayDemoApp ..> FlexRayApplicationIdentity : encodes and decodes
    FlexRayDemoApp ..> FlexRayApplicationEvent : emits synchronously
    FlexRayDemoApp .. FlexRayController : FlexRayReq and FlexRayInd
    FlexRayController .. FlexRayPhy : commands and events

    IScriptable <|.. FlexRayActiveStar : C3
    IScriptable <|.. FlexRayFaultLink : C4 and C5
    IScriptable <|.. ConstantDriftOscillator : existing
    WireJunction <|-- FlexRayFaultLink : 2-port specialization
    FlexRayPhy .. FlexRayFaultLink : FlexRayWireSignal
    FlexRayFaultLink .. FlexRayActiveStar : FlexRayWireSignal

    FlexRayEventRecorder ..> FlexRayDemoApp : subscribes applicationEvent
    FlexRayEventRecorder ..> FlexRayController : subscribes bufferEvent and frameRejected
    FlexRayEventRecorder ..> FlexRayPhy : subscribes wire signals and checks isUp
    FlexRayEventRecorder ..> NodeStatus : subscribes nodeStatusChanged
    FlexRayEventRecorder --> OfflineAnalyzers : TSV and manifest.json
```

---

## 4. Walkthrough by Track (with Examples & Interaction Diagrams)

### 4.1 Track A — Synchronization Fixes & Passive Recovery (`C1`, `C2a`, `C2`)

#### Worked Example 1 — Active-Even / Passive-Odd (`C1`)
Target has key slot 1, `offsetCorrectionOut = 3`, `driftDamping = 2`, `allowHaltDueToClock = false`, initial rate `0`:
- **Cycle 0 (even, `NORMAL_ACTIVE`, `SYNC`)**: Local `0` is inserted in even parity. Remote sync frame arrives `+8` microticks late → `midpoint(0, +8) = +4`, clipped to `+3` (`EXCEEDS_BOUNDS`) → enters `NORMAL_PASSIVE` at `5.010 ms`.
- **Cycle 1 (odd, `NORMAL_PASSIVE`, `NOSYNC`)**: Remote sync frame arrives `+2` microticks late.
  - **Old code**: Local odd `0` was pre-inserted in cycle 0 → odd offset `midpoint(0, +2) = +1`, rate `midpoint(0, 2−8) = −3`, damped by 2 → **`−1`**.
  - **With `C1`**: No local odd entry → odd offset `midpoint(+2) = +2`; local even `0` has no odd partner, so only remote pair `2−8 = −6` enters rate → damped by 2 → **`−4`**.

#### Worked Example 2 — Even-Cycle Bounds Reset in Passive Recovery (`C2a` + `C2`, PS10 Fig 2-18)
Ordinary target with `pAllowPassiveToActive = 2`, `pAllowHaltDueToClock = false`, `offsetCorrectionOut = 3`, `passive = 1`, `fatal = 4`:
1. Cycles `0/1` omitted → enters `NORMAL_PASSIVE` at `10.010 ms` (`missingDoubleCycles = 1`, `passiveRecoveryPairs = 0`).
2. Cycles `2/3` valid with both startup IDs → `missingDoubleCycles` resets to `0`; since `passiveRecoveryPairs (0) < threshold - 1 (1)`, it increments `0 → 1` and stays `NORMAL_PASSIVE` at `20.010 ms`.
3. Cycle `4` (even) receives an out-of-bounds offset (`+8` clipped to `+3`, `EXCEEDS_BOUNDS`) → per PS10 Figure 2-18, `halting = false` **resets `passiveRecoveryPairs` back to `0`** while leaving `missingDoubleCycles = 0`.
4. Cycles `6/7` advance `passiveRecoveryPairs` `0 → 1` (stays passive at `40.010 ms`); cycles `8/9` reach `passiveRecoveryPairs == 1 == 2 - 1` with two startup pairs → recovers to **`NORMAL_ACTIVE` at `50.010 ms`** (not `40.010 ms`).

#### Normal Active / Passive / Halt State Diagram (`C2a` + `C2`)

```mermaid
stateDiagram-v2
    [*] --> NORMAL_ACTIVE : Startup succeeds
    NORMAL_ACTIVE --> NORMAL_PASSIVE : Odd missing >= passive or EXCEEDS_BOUNDS (halting=false)
    NORMAL_ACTIVE --> HALT : Odd missing >= fatal or EXCEEDS_BOUNDS (halting=true)
    NORMAL_PASSIVE --> HALT : Odd missing at fatal-1 or EXCEEDS_BOUNDS (halting=true)
    NORMAL_PASSIVE --> NORMAL_PASSIVE : Even or odd EXCEEDS_BOUNDS (halting=false) resets recoveryPairs
    NORMAL_PASSIVE --> NORMAL_PASSIVE : Odd missing resets recoveryPairs and caps missing at fatal-1
    NORMAL_PASSIVE --> NORMAL_ACTIVE : Odd VALID with recoveryPairs == threshold-1 and startup pairs >= 1 or 2
    HALT --> [*] : No automatic recovery
```

---

### 4.2 Track B — Controlled Communication Faults (`C3`, `C4`, `C5`)

- **`C3` (`FlexRayActiveStar`)**: `<set-branch-state module="star" branch="1" enabled="false"/>` treats identical-state requests as no-ops and allows state changes only when awake and `ingress.empty()`; emits optional `@statistic[branchStateChanged]` (`2 * branch + enabled`).
- **`C4` (`FlexRayFaultLink`)**: 2-port `WireJunction` specialization with `<set-link-state module="faultLink" enabled="false"/>`. Because its upstream `FlexRayWire` stays enabled, the sender's `transmissionId` stays registered in the channel; when `enabled == false`, `FlexRayFaultLink` drops new arrivals locally without recording a `txList` mapping, so any later shortening update (`ABORT` or crash) is ignored cleanly instead of crashing the OMNeT++ kernel.
- **`C5` (`FlexRayFaultLink`)**: `<corrupt-next-frame module="faultLink" ingressPort="0" bitIndex="64"/>` flips `wire->bits[bitIndex]` on the next admitted frame (never calling `setBitError(true)` and never editing the encapsulated intended `Packet`), disarms, and emits `@statistic[frameCorrupted]` (`bitIndex`).

#### Worked Example — Bit 12 vs Bit 64 (`C5`, 11-bit TSS)
- Bit `12` is the first Byte Start Sequence (BSS) bit of header byte 0 → `FlexRayPhy::decodeBytes()` fails → PHY emits `"coding"` error.
- Bit `64` is the MSB of payload byte 0 (`11 TSS + 1 FSS + 5×10 header + 2 BSS = 64`) → PHY decodes the full frame, header CRC passes, and `FlexRayController::receiveFrame()` rejects it with `"frame CRC"`.

```mermaid
sequenceDiagram
    participant SM as ScenarioManager
    participant TX as Sender PHY A
    participant FL as FlexRayFaultLink
    participant RX as Receiver PHY A
    participant CC as Receiver Controller

    SM->>FL: t=40us: corrupt-next-frame(port=0, bitIndex=64)
    Note over FL: Armed one-shot fault
    TX->>FL: t=49us: FlexRayWireSignal (254 bits)
    Note over FL: Flip bits[64] only (keep bitError=false), emit frameCorrupted(64), disarm
    FL->>RX: Forward FlexRayWireSignal (0 ns extra delay)
    Note over RX: BSS/FSS/FES valid -> decodeBytes() succeeds
    RX->>CC: FlexRayPhyEvent(DECODED, corrupted payload byte 0)
    Note over CC: Header CRC OK; Frame CRC mismatch
    CC-->>CC: emit frameRejected("frame CRC")
```

---

### 4.3 Track C — Multi-Stream Workloads, Identity & Latest-Value Redundancy (`C6`, `C7`, `C8`, `C14`)

```xml
<!-- Sender node[0]: periodic identified redundant stream + sporadic dynamic stream -->
<traffic>
    <stream id="1" slotId="3" channels="AB" cycleRepetition="1" cycleOffset="0"
            payloadBytes="16" payloadFormat="identified" period="5ms" phase="0ms"/>
    <stream id="2" slotId="87" channels="A" cycleRepetition="4" cycleOffset="1"
            payloadBytes="16" mode="sporadic"
            minimumInterarrival="2ms" maximumAdditionalDelay="3ms" phase="2ms"/>
</traffic>

<!-- Receive-only node[2]: empty <traffic/>, explicit <reception> (also resolves configurationModule) -->
<reception>
    <stream id="1" slotId="3" channels="AB" payloadFormat="identified"
            payloadBytes="16" receptionPolicy="latestValue"/>
</reception>
```

#### Worked Example — Identified Wire Format & Cross-Channel Suppression
- Stream `1`, sequence `42` (`0x2A`) encodes as `00 00 00 01 00 00 00 2A` followed by `payloadBytes - 8` zero-filled useful bytes (`8` useful bytes for a 16-byte stream; for a 10-byte static stream in a 16-byte slot, bytes `8..9` are `2` useful bytes and bytes `10..15` are discarded static padding).
- Receiver `node[2]` shares one persistent `highestSequence` across channels A and B:
  1. Channel A delivers `seq=42` → **`accepted`** (`highestSequence = 42`).
  2. Channel B delivers `seq=42` → **`equalSequenceSuppressed`**.
  3. Sequence `43` is lost on A; Channel B delivers `seq=44` → **`accepted`** (`highestSequence = 44`).
  4. Delayed `seq=43` or `seq=42` arrives → **`obsoleteSuppressed`**.

```mermaid
sequenceDiagram
    participant AppTx as Sender FlexRayDemoApp
    participant CC_Tx as Sender Controller
    participant Media as PHYs A and B + Dual Stars
    participant CC_Rx as Receiver Controller
    participant AppRx as Receiver FlexRayDemoApp
    participant Rec as FlexRayEventRecorder

    AppTx-->>Rec: applicationEvent(generated, id=1, seq=42, useful=8)
    AppTx->>CC_Tx: FlexRayReq(slot 3, A and B) + [00000001 0000002A ...]
    CC_Tx->>Media: Assemble and transmit on A and B at action point
    Media->>CC_Rx: Decoded frames on A and B
    CC_Rx->>AppRx: FlexRayInd(slot 3, A)
    AppRx-->>Rec: applicationEvent(received, id=1, seq=42, ch=A)
    AppRx-->>Rec: applicationEvent(accepted, id=1, seq=42, ch=A)
    CC_Rx->>AppRx: FlexRayInd(slot 3, B)
    AppRx-->>Rec: applicationEvent(received, id=1, seq=42, ch=B)
    AppRx-->>Rec: applicationEvent(equalSequenceSuppressed, id=1, seq=42, ch=B)
```

---

### 4.4 Track D — Observation & Exact Offline Analysis (`C9`–`C13`)

`FlexRayEventRecorder` (`src/inet/applications/flexray/measurement/`) overrides `numInitStages()` (`NUM_INIT_STAGES`), resolves `outputDir = default("${resultdir}")` via OMNeT++'s `substituteVariables()`, creates missing directories, subscribes at `INITSTAGE_LOCAL` (tracking `opp_component_ptr` handles for safe teardown), checks `phy->isUp()` at `INITSTAGE_LAST` and `finish()`, writes exact decimal-second TSV traces keyed by `module->getFullPath()`, and emits `<prefix>-manifest.json` (`"completed": true`, `configName`, `runNumber`, `seedSet`, `runId`, `wireOperationalInterruptions`, `frameRejections`) only in `finish()`:

| Table | Commit | Columns |
| --- | --- | --- |
| `<prefix>-application-events.tsv` | `C9` / `C14` | `time`, `source`, `event`, `streamId`, `sequence`, `channel`, `usefulBytes`, `rejectionReason` |
| `<prefix>-buffer-events.tsv` | `C12` | `time`, `source`, `event`, `slotId`, `channel`, `cycleRepetition`, `cycleOffset`, `version`, `previousValidVersion`, `frameSent`, `reason` |
| `<prefix>-wire-events.tsv` | `C13` | `time`, `source`, `event`, `transmissionId`, `duration`, `isFrame` |

#### Worked Examples Across the Four Offline Analyzers

1. **Latency, Deadlines & Goodput (`C10`, `application_analysis.py`)**:
   - Window `[0, 45)` ms; messages `(gen, acc, D)` = `(0, 3, 5)` met, `(10, 15, 5)` met at boundary, `(20, 26, 5)` missed (late), `(30, none, 5)` missed, `(40, none, 10)` excluded (`40 + 10 > 45`). Result: **4 eligible, 2 missed (50%)**.
   - Goodput sums `usefulBytes × 8` over unique accepted `(streamId, sequence)` in half-open `[T0, T1)` divided by `T1 - T0`. An acceptance at exact `t == T1` meets a deadline `gen + D == T1` and enters latency, but is outside `[T0, T1)` goodput.
2. **Age of Information (`C11`, `application_analysis.py`)**:
   - Accept `gen=0` at `3 ms`, `gen=5` at `8 ms`, delayed `gen=0` at `10 ms` (ignored), stop at `13 ms`.
   - Over `[3, 13]` ms (duration `10 ms`): area = `27.5 + 27.5 = 55.0 ms²` → **mean AoI `5.5 ms`, max AoI `8 ms`**. Pre-`T0` acceptances initialize `age(T0+)`; pre-`T0` generations first accepted inside `(T0, T1)` start integration at acceptance time `a`.
3. **Buffer Snapshot Lifecycle (`C12` / `C12a`, `buffer_analysis.py`)**:
   - Closed reporting window `[T0, T1]`, replaying strictly `time <= T1`:

```mermaid
sequenceDiagram
    participant Host as Host
    participant CC as FlexRayController
    participant PHY as FlexRayPhy
    participant Rec as FlexRayEventRecorder

    Host->>CC: t=1us: Write slot 2 (v1 = 01 02)
    CC-->>Rec: bufferEvent(bufferUpdated, new=v1)
    Note over CC: t=45us: Static slot 2 opens (snapshotValid=true)
    CC-->>Rec: bufferEvent(snapshotSelected, version=v1)
    Host->>CC: t=47us: Overwrite slot 2 (v2 = 03 04)
    CC-->>Rec: bufferEvent(bufferUpdated, new=v2, prev=v1)
    CC->>PHY: t=49us: Transmit assembled v1 frame
    PHY->>CC: t=74.2us: FRAME_SENT (start of FES)
    Note over CC: t=80us: Slot 2 ends (v1 != current v2 so v2 stays valid)
    CC-->>Rec: bufferEvent(snapshotResolved, version=v1, frameSent=1)
```

   - At `T1 = 60 µs`: `v1` and `v2` are both **pending**. At `T1 = 80 µs`: `v1` is **sent** (not superseded), `v2` is **pending**.
4. **Directed Wire Utilization (`C13`, `wire_analysis.py`)**:
   - Inbound intervals `[1, 4)`, `[3, 5)`, `[8, 12)` ms clipped to `[0, 10)` ms merge into `[1, 5) ∪ [8, 10)` → **60%**. Availability is verified by requiring `hasStatus = true` (`NodeStatus::nodeStatusChangedSignal`) plus `phy->isUp()` checks at `INITSTAGE_LAST` and `finish()` (zero `FlexRayPhy` modifications).

---

### 4.5 Track E — Scripted Drift & Integrated Showcases (`C15`, `C15a`, `C16`, `C17`)

- **Scripted Oscillator Drift (`C15`, `C15a`)**: Uses `DriftingOscillatorBase::processCommand()` (`<set-oscillator drift-rate="100"/>`). Stepping `+100 ppm` (faster ticks, `L / 1.0001`) at `2.010 ms` inside a 5 ms cycle starting at `10 µs` shifts the next boundary from `5.010 ms` to `2.010 ms + 3 ms / 1.0001 ≈ 5.009700030 ms`. `C15a` adds conditional `hasScenarioManager` to `FlexRayShowcase.ned`, opt-in `record=vector?` controller correction statistics, scoped `.elog` quiescence verification (`*.node[0].flexray.phyA` + `*.tap[0]`), and a separate `"synchronization-steps"` study in `analyze.py` so existing `NominalClocks`/`OscillatorDrift` checks stay untouched.
- **Dependability Showcase (`C16`)**: Standalone symmetric 3-ECU dual active-star network (`node[0]`/`node[1]` coldstarters, `node[2]` receive-only target with `FlexRayFaultLink` on both branches wired `port[0]` = star branch `2`, `port[1]` = ECU, `pAllowPassiveToActive = 1`, `passive = 1`, `fatal = 4`):
  - `Reference`, `ChannelAFault`, `RecoverableTargetIsolation` (2 double cycles → passive → active), `FatalTargetIsolation` (5 double cycles → `HALT`, staying halted even after `k+10` restore), `CorruptedRedundantCopy` (bit 64 on `port[0]` of `faultLinkA` proven via `frameCorrupted` vector + `manifest.json["frameRejections"]` `"frame CRC"` count + `application-events.tsv` B delivery, working cleanly in `--cmdenv-express-mode=true`), and `StarBranchIsolation` (`starB` `branch="2"`, `branchStateChanged` vector).
- **Workload Performance Showcase (`C17`)**: Uses the same symmetric 3-ECU dual active-star base (`node[2].hasStatus = true`, `FlexRayFaultLink` on `node[2]` channel A, opt-in `staticSlotStarted` vector filtered to `vecvalue == 3` on `node[0]`, and `"workloads"` study in `analyze.py`) over a 10-cycle `[T0, T1)` window:
  - `PhaseBefore` vs `PhaseAfter` (`assembly − 1 µs` vs `+ 2 µs`),
  - `EarlierSlotEmpty` vs `EarlierSlotOccupied` (16 B dynamic slot 86 delaying slot 87),
  - `FastContinuous` vs `FastSingleShot` (1 ms generation into 5 ms slot),
  - `SparseContinuous` vs `SparseSingleShot` (10 ms generation → repeat vs null frame),
  - `AOnly`, `RedundantAB`, `AOnlyFault`, `RedundantABFault` (goodput, latency, AoI, suppression, directed wire utilization; channel B retains ~1.02% baseline sync-frame utilization in `AOnly` from key slots 1 and 2, rising to ~1.52% in `RedundantAB`).

---

## 5. Implementation and verification

| Check | Status in Revision 10 |
| --- | --- |
| `G1` & `G2` normative SDL verification (PS10 v3.0.1) | **Closed** — exact PDF pages and Figures 2-15..18, 8-6..18 verified visually |
| `G3` omission mechanism experiment (OMNeT++ `6.5.0`) | **Closed** — `FlexRayFaultLink` selected after native disable crashed on shortening |
| Runtime signal checking | NED declares the registered `FlexRayApplicationEvent` and `FlexRayBufferEvent` payload types. OMNeT++ 6.5 resolves the declarations during signal delivery. |
| All C++ event classes, signals, opt-in `@statistic`s, TSV/JSON & Python CLI contracts | **Specified** (`FlexRayApplicationEvent`, `FlexRayBufferEvent`, `manifest.json`, multi-config `experiment.json` with `faultWindows`/`bufferSources`/`wireSources`) |
| `C17` showcase topology, `C15a` `ScenarioManager` & `analyze.py` compatibility | **Specified** (backward-compatible conditional NED parameters & separate study keys) |
| Feature isolation (`FlexRay` vs `FlexRayExamples`) & sealed paths | **Preserved** (`src/inet/common/packet/` and `FlexRayPhy` untouched; `FlexRayEventRecorder` in `FlexRayExamples`) |
| Fixture, feature and calibration checks | See the [verification record](../../doc/project/evidence/protocol/flexray/verification.md) for G4 through G7b and the integration checks. |
