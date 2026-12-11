# Implementation plan: INET CAN correctness, fault modeling, and fidelity improvements

Status: **in progress** (PR 1–10 implemented on `inet-can`; Section 6 validation milestone open). Created 2026-12-06. Revised 2026-12-06.
Follow-up to: [can-bus-protocol.md](../done/can-bus-protocol.md).
Checkout: `/home/miguel/workspace/inet-can`.

## 1. Objective and architectural invariants

Harden the INET CAN implementation (`CanBitTiming`, `CanMac`, `CanPhy`, `CanBus`, `CanInterface`, `CanApp`) to full ISO 11898-1:2024 behavioral compliance, replace simplified fault and queueing abstractions with realistic models, expand observability and regression coverage, and lay the groundwork for optional analytical physical-layer fidelity.

### Architectural invariants

- **Retain the existing module decomposition:** `CanInterface`–`CanMac`–`CanPhy`–`CanBus` with centralized event-driven CSMA/CR arbitration. Do **not** replace the bus with a per-bit simulation engine.
- **Reuse INET infrastructure:** keep INET `Packet`/chunk representation, `inet::queueing` components (`PacketQueue`, comparators, droppers), `ClockUserModuleMixin` / `IClock` for clock drift, and `PcapRecorder::IHelper` for SocketCAN PCAP export.
- **No core or sealed-path edits:** do not modify `src/inet/common/` or bloat global enums (`PacketDropReason`) with CAN-specific values; use standard `PacketDropReason` values paired with CAN-specific drop/abort signals where finer granularity is needed.
- **Protocol correctness first:** complete and validate P0 (ISO 11898-1:2024 correctness) before P1–P5 features. Every P0 fix must be backed by targeted unit or protocol tests and cross-checked against ISO 11898-1:2024.

## 2. Verified baseline findings

Static code inspection of the current implementation confirmed the following baseline:

- **Confirmed P0 defects:**
  - `CanBitTiming.cc` calls `countDynamicStuffBits()` independently on CAN FD arbitration and data fields, losing stuffing state across the BRS boundary.
  - `CanBitTiming.cc` sets `nomFixed = 49` for `CAN_FEFF` (correct: 19 more nominal bits than `CAN_FBFF`'s 30, since FDF replaces `r1` and `res` replaces `r0`), but `buildArbitrationBits(CAN_FEFF)` omits the `res` (`0`) bit between FDF and BRS, producing 35 bits instead of 36 for exact stuffing.
  - `CanBitTiming::buildFrameBitstream` uses the FD and XL CRC helpers. `tests/unit/CanBitTiming_1.test` checks exact CRC values, including the CAN XL initialization vector from ISO 11898-1:2024 Clause 6.6.4.4. Complete frame vectors are still needed to verify which bits enter each CRC.
  - `CanBus.cc` ignores `activeFlag` in `startErrorOrOverload()` and unconditionally aborts in-flight frames on any error or overload signal.
  - `CanBus.cc` ACKs whenever `countActivePeers(activeWinnerPort) > 0`, detects ACK errors at the end of EOF (7 nominal bit times late), and unconditionally raises an active error frame on duplicate arbitration keys at `arbitrationWindow`.
  - `CanMac.cc` uses a fixed `128 * 11 / bitrate` timer for Bus-Off recovery, unconditionally sets `busBusy = false` on recovery, starts 8-bit Error Passive Suspend Transmission at the start of IFS (3 bit times early), and omits several ISO 11898-1:2024 TEC/REC rules and exceptions.
  - `CanMac` and `CanPhy` do not model controller generation capabilities (`canClassic`, `canFdTolerant`, `canFd`, `canXl`) or `listenOnlyMode`.
- **Confirmed P1–P2 gaps:**
  - `CanPhy::bitErrorRate` is a per-attempt frame error probability, and `CanBus` always aborts corrupted frames at `txTime / 2`.
  - `CanMac` eagerly pulls `currentTxFrame` before winning arbitration and does not re-evaluate `txQueue` after arbitration loss or TX failure (priority inversion).
- **Already present in the codebase:**
  - `tests/unit/CanBitTiming_1.test` already exists (needs extension to reference bitstreams and exact stuffing).
  - `CanApp` already implements basic `autoReplyRtr`; `CanNode` already supports multiple `app[numApps]` streams per ECU; `IsoTp` is already integrated.
  - `CanFrameHeaderSerializer.cc` already implements `LINKTYPE_CAN_SOCKETCAN` (DLT 227) including CAN XL's intentional mixed endianness (`prio` BE, `len`/`af` LE).
- **Additional minor bugs spotted during inspection (folded into PR 5 and PR 8):**
  1. `CanApp.ned` declares `dlc` and `sec` parameters that are never read in `CanApp.cc`.
  2. `CanApp.cc` ignores `startTime < 0` when `sendCount != 0` (schedules at `t = 0` despite NED docs stating `< 0` disables periodic sending).
  3. `CanMac.cc` overwrites explicitly requested `CanReq::esi = true` with `errorState == CAN_ERROR_PASSIVE` on retransmission.

## 3. Planned `CanSignal` / `CanBus` interface contract (PR 2–5)

To avoid piecemeal churn across PR 2–5, align the `CanMac` ↔ `CanPhy` ↔ `CanBus` signaling contract upfront:

| Mechanism | Direction | Fields / Signals | Introduced in |
|---|---|---|---|
| Port registration / capability update | `CanMac` → `CanBus` | `CAN_SIG_REJOIN` / `CAN_SIG_PORT_CONFIG` carrying `controllerCapability` (`canClassic`, `canFdTolerant`, `canFd`, `canXl`), `listenOnly`, and current `errorState` | PR 4 (capability, listen-only, `errorState`) |
| Error flag semantics & origin | `CanMac`/`CanPhy` ↔ `CanBus` | `CAN_SIG_ERROR_FRAME` carrying `activeErrorFlag`, `errorType` (`BIT`, `STUFF`, `CRC`, `FORM`, `ACK`), and `isDetector` / `originPort` | PR 3 |
| ACK-slot evaluation | `CanBus` → `CanMac` | `CAN_SIG_ACK_ERROR` scheduled at ACK slot (7 nominal bits before end of EOF); `CAN_SIG_TX_ACKED` / `CAN_SIG_DATA_FRAME` delivered at end of EOF | PR 4 |
| Recessive-sequence notification | `CanBus` → `CanMac` | Notify Bus-Off ports of 11-recessive-bit boundaries (idle intervals, ACK Del + EOF + IFS, Error/Overload Del + IFS) | PR 5 |

## 4. Execution order and PR breakdown

| PR | Scope | Priority | Depends on |
|---:|---|---|---|
| 1 | Frame-length, CRC, and bit-stuffing corrections + unit tests | P0, P6 | — |
| 2 | Arbitration correctness (identical keys, post-arbitration bit errors) | P0, P6 | PR 1 |
| 3 | Error-frame semantics, overload rules, and minimal deterministic RX error hook | P0, P6 | PR 2 |
| 4 | ACK-slot processing, controller capabilities, and `listenOnlyMode` | P0, P1, P6 | PR 3 |
| 5 | Error confinement (TEC/REC rules & exceptions), Suspend Transmission, and Bus-Off recovery | P0, P6 | PR 3, PR 4 |
| 6 | Extensible fault injection, genuine BER, burst errors, and error positions | P1, P6 | PR 3, PR 4, PR 5 |
| 7a | `CanMac` retry reselection (`reselectOnRetry`), loopback modes, and drop signals | P2, P6 | PR 2 |
| 7b | FIFO, priority, and latest-value overwrite TX queues + optional RX buffer in `CanInterface` | P2, P6 | PR 7a |
| 8 | Periodic `CanApp`, INET clock integration, payload patterns, and `CanApp` bugfixes | P3, P6 | PR 1 |
| 9 | Observability (missing CAN metrics, `@display` status) and SocketCAN PCAP edge cases | P5, P6 | PR 4, PR 5, PR 6 |
| 10 | Optional analytical propagation-delay and bit-timing constraint model | P4, P6 | PR 4, PR 6 |

---

## 5. Detailed PR specifications

### PR 1 — Frame-length, CRC, and bit-stuffing corrections (P0)

**Files:** `src/inet/linklayer/can/common/CanBitTiming.{h,cc}`, `tests/unit/CanBitTiming_1.test`

- [ ] Fix `buildArbitrationBits(CAN_FEFF)` / `computeFrameDuration()` to include the missing `res` (`0`) bit between FDF and BRS (36 nominal arbitration bits instead of 35).
- [ ] Preserve dynamic bit-stuffing state `(lastBit, runLen)` continuously from `arbBits` into `dataBits` across the CAN FD BRS boundary. (Because `FDF=1, res=0` precedes `BRS`, no stuff bit can occur at `BRS` itself; the first cross-boundary stuff bit can only occur inside `DLC` in the data phase.)
- [ ] Add a helper returning the stuffed bitstream so CAN FD CRC-17/21 can be computed over stuffed bits per ISO 11898-1:2024 Clause 6.6.11.5.
- [ ] Verify all base bit-count constants and fixed stuff-bit counts for CBFF, CEFF, FBFF, FEFF, and CAN XL (including ADS/DAS boundaries and XL fixed stuffing every 10 bits) against ISO 11898-1:2024 and reference bitstreams generated by a standalone Python reference script from ISO 11898-1:2024 bitfield/polynomial definitions (plus published Bosch/CiA CRC vectors).
- [ ] Extend `tests/unit/CanBitTiming_1.test` with exact reference test vectors for CRC-15, CRC-17, CRC-21, PCRC-13, FCRC-32, exhaustive CAN FD DLC/payload lengths (0..64 B), CAN XL min/max payloads (1 B and 2048 B), and exact stuffing across the BRS boundary (e.g., `BRS=1, ESI=1, DLC=0xF`).

**Acceptance:** `CanBitTiming_1.test` verifies exact bit counts, stuff counts, and CRC values against independent reference bitstreams; all existing CAN protocol tests pass.

---

### PR 2 — Arbitration correctness (P0)

**Files:** `src/inet/physicallayer/wired/can/CanBus.{h,cc}`, `src/inet/physicallayer/wired/can/CanSignal.msg`, `tests/protocol/can/Iso11898Arbitration.test`

- [ ] Remove the unconditional `duplicateCollision` active-error-frame abort in `CanBus::resolveArbitration()`.
- [ ] When two or more nodes tie on the arbitration key:
  - Compare the full post-arbitration on-wire bitstream (including `BRS`, `ESI`, `DLC`, `SDT`/`SEC`/`VCID`/`AF`, payload, and CRC).
  - If all bits are identical (e.g., identical Remote frames or identical Data frames), allow simultaneous transmission to succeed: notify all co-winners (`CAN_SIG_ARB_WON` / `CAN_SIG_TX_ACKED`), exclude **all** co-winners from RX delivery, and require at least one **other** eligible receiver to ACK.
  - If bits differ (including `BRS=0` vs. `BRS=1` in nominal phase or differing data/CRC bits), compute the first differing bit position and schedule the bit error at that exact bit time, attributing the error to the node(s) sending recessive while monitoring dominant.
- [ ] Add protocol tests for mixed 11-bit/29-bit ordering, identical keys + identical payloads (with and without a third receiver for ACK), and identical keys + differing payloads or `BRS`/`ESI`.

**Acceptance:** Identical simultaneous frames succeed when a third eligible receiver ACKs; differing simultaneous frames abort at the first differing bit time.

---

### PR 3 — Error-frame semantics, overload rules, and deterministic RX error hook (P0)

**Files:** `src/inet/physicallayer/wired/can/CanBus.{h,cc}`, `src/inet/physicallayer/wired/can/CanPhy.{ned,h,cc}`, `src/inet/physicallayer/wired/can/CanSignal.msg`, `src/inet/linklayer/can/mac/CanMac.{h,cc}`, `tests/protocol/can/Iso11898ErrorAndOverloadFrames.test`

- [ ] Distinguish Active Error Flags (6 dominant bits) and Passive Error Flags (6 recessive bits) in `CanBus`.
- [ ] Ensure a Passive Error Flag from a **receiver** does **not** abort an otherwise valid ongoing transmission by another node (only the receiver records an RX error), whereas a Passive Error Flag from the **active transmitter** still terminates its own transmission.
- [ ] Model active error-flag superposition (6–12 dominant bits) followed by the 8-bit recessive Error Delimiter, and propagate `errorType` and detector/non-detector role to `CanMac`.
- [ ] Restrict Overload Frames in `CanBus` to the conditions in ISO 11898-1:2024 Clause 6.6.21.3.2. An LLC-requested overload starts at the first intermission bit, with at most two such frames to delay the next frame. A reactive overload starts one bit after the specified dominant-bit detection in intermission, EOF, or an error or overload delimiter. Add a deterministic `overloadFrameSchedule` trigger in `CanMac`/`CanPhy` so overload-frame injection is directly testable without synthetic bus-only harnesses.
- [ ] Add a minimal deterministic RX error-injection parameter (`rxErrorFrameSchedule` in `CanPhy`, parallel to `errorFrameSchedule`): `CanPhy` notifies `CanMac` of the injected RX error so `CanMac` (which owns `errorState`) emits the appropriate Active or Passive Error Flag, making passive-receiver error flags (PR 3) and REC `+8` rules (PR 5) directly testable without waiting for PR 6.
- [ ] Add protocol tests for passive-receiver error signaling (valid transmission completes) and valid/invalid/consecutive overload frames.

**Acceptance:** Passive receiver error flags never abort valid frames; overload frames only occur in valid phases and respect the 2-frame consecutive limit.

---

### PR 4 — ACK-slot processing, controller capabilities, and `listenOnlyMode` (P0, P1)

**Files:** `src/inet/linklayer/can/mac/CanMac.{ned,h,cc}`, `src/inet/physicallayer/wired/can/CanPhy.{ned,h,cc}`, `src/inet/physicallayer/wired/can/CanBus.{h,cc}`, `src/inet/physicallayer/wired/can/CanSignal.msg`, new protocol tests

- [ ] Add `controllerCapability` (`canClassic`, `canFdTolerant`, `canFd`, `canXl`, default `canXl` for backward compatibility) and `listenOnlyMode` (`bool`, default `false`) to `CanMac`, registering port capabilities, listen-only state, and current `errorState` with `CanBus`.
- [ ] Implement mixed-generation behavior per ISO 11898-1:2024:
  - `canClassic` receiving CAN FD or CAN XL (`FDF=1`) raises a form error at the `r0`/`FDF` bit (Active or Passive Error Flag per its `errorState`) and never ACKs.
  - `canFdTolerant` receiving CAN FD or CAN XL (`FDF=1`) enters Protocol Exception (waits for 11 consecutive recessive bits, no error frame, no ACK).
  - `canFd` handles Classical + FD; on CAN XL (`XLF=1`, i.e., `res=1`), enters protocol exception per ISO 11898-1:2024 Clauses 6.6.11.3, 6.6.17.2, and 6.6.7.5 (no error frame, no ACK, waits for 11 consecutive recessive bits).
  - `canXl` handles Classical + FD + XL.
- [ ] Implement `listenOnlyMode`: node receives frames and monitors bus, but never transmits, never ACKs, and never emits active error flags.
- [ ] Replace `countActivePeers()` in `CanBus` with ACK aggregation over eligible (capable, active, non-listen-only, non-co-winner, error-free) receivers.
- [ ] Move ACK evaluation and ACK-error abort to the **ACK slot** (7 nominal bit times before end of EOF): on ACK error, skip EOF and start the Error Frame immediately after the ACK Delimiter.
- [ ] Add protocol tests for mixed-generation networks, listen-only buses (no ACK), and exact ACK-slot abort timing.

**Acceptance:** ACK requires at least one eligible error-free receiver; ACK errors abort 7 nominal bit times before end of EOF; incompatible generations follow ISO 11898-1:2024.

---

### PR 5 — Error confinement, Suspend Transmission, and Bus-Off recovery (P0)

**Files:** `src/inet/linklayer/can/mac/CanMac.{h,cc}`, `src/inet/physicallayer/wired/can/CanBus.{h,cc}`, `tests/protocol/can/Iso11898ErrorConfinement.test`, `tests/protocol/can/Iso11898BusOffRecovery.test`

- [ ] Implement all ISO 11898-1:2024 Clause 8.1.4.2 TEC/REC rules and exceptions (modeling the three ISO states: `ERROR_ACTIVE`, `ERROR_PASSIVE`, `BUS_OFF`):
  - TX Exception 1 (TEC stays unchanged when an error-passive transmitter detects an ACK error and sees no dominant bit during its passive error flag).
  - TX Exception 2 (stuff error during arbitration when sending recessive stuff bit and monitoring dominant: TEC unchanged).
  - RX `+8` rules (dominant bit as first bit after receiver's error flag; bit error while sending active error/overload flag).
  - Distinguish error-detecting vs. non-detecting receivers; skip REC updates for bus-off and non-participating nodes.
- [ ] Fix Error Passive Suspend Transmission timing: start the 8-bit `suspendTimer` at `CAN_SIG_BUS_IDLE` (end of 3-bit Intermission), not at `CAN_SIG_TX_ACKED` (start of IFS). Cancel suspension if another node starts transmitting during the 8-bit window.
- [ ] Replace the fixed `128 * 11 / bitrate` Bus-Off timer with bus-driven counting of 128 occurrences of 11 consecutive recessive bits by tracking continuous recessive runs across frame endings (ACK Delimiter 1 + EOF 7 + IFS 3, or Error/Overload Delimiter 8 + IFS 3) and subsequent Bus Idle (`floor(recessiveBits / 11)`). ISO 11898-1:2024 Clauses 6.6.7.5 and 8.1.4.4 define bus re-integration after a restart request.
- [ ] Fix `CanMac` Bus-Off recovery so `busBusy` reflects actual bus state rather than unconditionally setting `busBusy = false`.
- [ ] Fix `CanMac::tryStartArbitration()` so retransmissions preserve explicitly requested `CanReq::esi = true` (`wantEsi = requestedEsi || errorState == CAN_ERROR_PASSIVE`).
- [ ] Add protocol tests for Bus-Off recovery under saturated traffic (~128 frames, not 1408 bit times), 3+8 bit Suspend Transmission timing, and RX `+8` / TX Exception 2 rules.

**Acceptance:** TEC/REC transitions, Suspend Transmission timing, and Bus-Off recovery under idle and saturated traffic match ISO 11898-1:2024.

---

### PR 6 — Extensible fault injection, genuine BER, and error positions (P1)

**Files:** `src/inet/physicallayer/wired/can/CanPhy.{ned,h,cc}`, `src/inet/physicallayer/wired/can/CanBus.{h,cc}`, `showcases/can/`, `tests/protocol/can/`

- [ ] Rename `CanPhy::bitErrorRate` to `frameErrorRate` and update all showcases and tests in the same PR.
- [ ] Implement genuine BER on `CanPhy` via `faultModel` (`"none"`, `"ber"`, `"burst"`) with separate `nominalBitErrorRate` and `dataBitErrorRate` parameters evaluated independently per phase (`P_nom = 1 - (1 - BER_nom)^N_nom`, `P_data = 1 - (1 - BER_data)^N_data`; if both trigger, the earlier nominal error wins), plus a two-state Gilbert–Elliott burst model using `O(1)` geometric run-length sampling (not per-bit stepping).
- [ ] Distinguish shared bus-level noise (correlated across all receivers) from node-local TX/RX error injection, with selectable `errorType` (`bit`, `stuff`, `crc`, `form`, `ack`).
- [ ] Replace midpoint abortion (`txTime / 2`) in `CanBus` with error-type-accurate abort positions (sampled bit offset for bit/stuff/form errors; after CRC delimiter for CRC errors; ACK slot for ACK errors).
- [ ] Add protocol tests verifying BER scaling with frame length (e.g., 0 B CBFF vs. 64 B FD vs. 2048 B XL) and error-position timing.

**Acceptance:** Frame error rates scale with exact bit length under BER; burst and deterministic RX/TX faults produce expected error types and abort positions.

---

### PR 7a — `CanMac` retry reselection, loopback modes, and drop signals (P2)

**Files:** `src/inet/linklayer/can/mac/CanMac.{ned,h,cc}`, new protocol tests

- [ ] Eliminate priority inversion: add `reselectOnRetry` (`bool`, default `true`) to `CanMac`. Because INET's `IPacketQueue` has no `pushBack()`, peek the head of `txQueue` via `IPacketCollection` (`dynamic_cast<IPacketCollection *>(txQueue.get())`) while bidding (sending an encapsulated copy in `CAN_SIG_ARB_BID`) and pull the frame only on `CAN_SIG_ARB_WON` (or on TX completion if reselection on TX failure is also enabled); when `oneShotMode = true` and arbitration is lost while peeking, explicitly pull and drop the losing packet so it is not retried. Keep eager pull when `reselectOnRetry = false` (or when `txQueue` is not an `IPacketCollection`) for FIFO-style controllers.
- [ ] Add `loopbackMode` (`"none"`, `"internal"`, `"external"`) to `CanMac`.
- [ ] Emit CAN-specific drop/abort signals alongside standard `PacketDropReason` values so callers can distinguish arbitration loss (one-shot), TX failure (one-shot), bus-off, and queue overflow without modifying INET's global `PacketDropReason` enum.
- [ ] Add protocol tests for high-priority arrival after arbitration loss and internal/external loopback.

**Acceptance:** Priority preemption on retry works without frame loss or duplication; loopback modes and drop causes are verified.

---

### PR 7b — FIFO, priority, and latest-value overwrite TX queues + optional RX buffer (P2)

**Files:** `src/inet/linklayer/can/CanInterface.ned`, `src/inet/linklayer/can/common/` (queueing components), `src/inet/linklayer/can/mac/CanMac.{ned,h,cc}`, new tests

- [ ] Implement reusable `inet::queueing` components for `CanInterface.queue` (without adding a redundant `numTxMailboxes` layer on top of `IPacketQueue::packetCapacity`):
  - Selectable FIFO (`comparatorClass = ""`) vs. priority TX queue (`comparatorClass = "inet::can::CanIdPacketComparator"`), documented and tested.
  - Latest-value overwrite queue (`CanLatestValueQueue` implementing `IPacketQueue`, with `packetCapacity` modeling bounded mailbox slots) replacing an existing queued frame with the same CAN ID.
- [ ] Add an optional bounded RX buffer (`rxBufferCapacity`, `rxDrainInterval` / host read delay so the buffer can actually experience backpressure, and `rxOverflowPolicy = "dropNewest" | "overwriteOldest"`) in `CanInterface` / `CanMac` with overflow signaling.
- [ ] Add tests for latest-value overwrite, FIFO vs. priority ordering, and RX buffer overflow policies.

**Acceptance:** All queueing and buffering policies are selectable via NED/INI without duplicating `PacketQueue` internals.

---

### PR 8 — Periodic `CanApp`, clock integration, and payload patterns (P3)

**Files:** `src/inet/applications/canapp/CanApp.{ned,h,cc}`, new tests

- [ ] Fix existing `CanApp` bugs: honor `startTime < 0` as disabling periodic TX, and wire up the unused `dlc` and `sec` NED parameters.
- [ ] Integrate INET's `ClockUserModuleMixin` / `IClock` into `CanApp` for oscillator clock drift.
- [ ] Keep `CanApp` single-stream (multi-stream ECUs continue using `CanNode.app[numApps]`), and add:
  - Non-accumulating periodic release (`t_k = startTime + k * period + releaseJitter`),
  - Sporadic traffic mode (`minInterArrivalTime` + stochastic offset),
  - Relative `deadline` parameter with deadline-miss signal/statistic,
  - Configurable `payloadPattern` (`constant`, `alternating`, `worstCaseStuffing`, `counter`, `prbs`) and optional sequence/freshness counter bytes.
- [ ] Tighten existing `autoReplyRtr`: restrict to Classical CAN (`CBFF`/`CEFF`), match requested DLC, and support optional `rtrReplyDelay`.
- [ ] Add tests for drifted clocks, non-accumulating jitter, deadline-miss detection, and payload stuffing patterns.

**Acceptance:** `CanApp` integrates `IClock`, tracks deadlines and freshness, and supports controlled stuffing-overhead studies.

---

### PR 9 — Observability and SocketCAN PCAP edge cases (P5)

**Files:** `src/inet/physicallayer/wired/can/CanBus.{ned,h,cc}`, `src/inet/physicallayer/wired/can/CanPhy.{ned,h,cc}`, `src/inet/linklayer/can/mac/CanMac.{ned,h,cc}`, `tests/module/can_pcap_socketcan.test`

- [ ] Add only genuinely missing CAN signals/statistics (avoiding duplication of `PacketQueue::queueingTime` / `queueLength` or existing `CanMac` packet counters):
  - `CanBus`: phase utilization (arbitration, data, error, overload, IFS) and nominal-rate vs. data-rate occupancy.
  - `CanPhy`: dynamic and fixed bit-stuffing overhead, injected error type and bit position.
  - `CanMac`: arbitration attempts/wins (paired with existing `canArbitrationLost`), arbitration/TX delay, retransmissions, effective payload throughput.
- [ ] Add concise Qtenv `@display` status updates on `CanBus` (bus phase) and `CanMac` (error state).
- [ ] Extend `tests/module/can_pcap_socketcan.test` to cover Classical CAN RTR frames with `len8_dlc` (`dlc = 9..15`) and verify clean `tshark` dissection; cover `CAN_ERR_FLAG` serialization/deserialization in `tests/unit/CanBitTiming_1.test` (without inventing synthetic SocketCAN error-frame packet emission in `CanMac`).

**Acceptance:** All new metrics record cleanly as INET scalars/vectors; `can_pcap_socketcan.test` passes byte-level and `tshark` checks.

---

### PR 10 — Optional analytical propagation-delay and bit-timing model (P4)

**Files:** `src/inet/physicallayer/wired/can/CanBus.{ned,h,cc}`, `src/inet/physicallayer/wired/can/CanPhy.{ned,h,cc}`, `src/inet/linklayer/can/common/CanBitTiming.{h,cc}`, new tests

- [ ] Keep all P4 features **opt-in** (disabled by default, zero overhead when off) and **analytical** (no per-bit TQ stepping):
  - Opt-in cable length / node positions and node-specific propagation delays on `CanBus` (with clear interaction rules for `arbitrationWindow`).
  - Optional arbitration-loss reporting at the actual losing bit time instead of immediately after centralized arbitration.
  - Optional TX/RX bitrate mismatch detection (explicitly defining how per-PHY nominal/data bitrates supersede `CanBus::nominalBitrate` for mismatch checks) and analytical bit-timing constraint checks (`timeQuanta`, `propSeg`, `phaseSeg1`, `phaseSeg2`, `sjw`, `oscillatorTolerance` independent of application `IClock`): flag bit/form/arbitration errors when `2 * maxPropDelay > propSeg` or cumulative clock mismatch exceeds the SJW resynchronization bound.
  - Sample-point-aligned BRS transition timing in `CanBitTiming`.
- [ ] Add tests verifying that valid cable lengths succeed while lengths or clock tolerances exceeding the analytical ISO 11898-1:2024 budget fail as expected.

**Acceptance:** Zero runtime overhead when disabled; when enabled, bus-length and tolerance limits match analytical CAN bit-timing equations.

---

## 6. Validation milestone (P6 — exit gate for PR 1–10)

Once PR 1–10 are landed:
- [ ] **Analytical RTA validation:** compare worst-case response times on a multi-ECU priority bus against Tindell–Davis CAN response-time analysis bounds.
- [ ] **External behavioral cross-check:** compare representative arbitration, frame-timing, and error-frame scenarios against a small, permissively licensed or self-captured SocketCAN trace.
- [ ] **Performance benchmark:** measure simulation speed (events/s and wall-clock time) on a 50-ECU bus at 80% load (10 s simulated time) to confirm event-driven scalability.

## 7. Out-of-scope future roadmap (P7)

Deferred to separate plans after Section 6 validation completes:
- **High priority:** CAN-to-CAN gateway, CAN-to-Ethernet/TSN gateway, SAE J1939, Unified Diagnostic Services (UDS / ISO 14229, building on existing `IsoTp`).
- **Medium priority:** AUTOSAR communication abstractions, CANopen, SocketCAN real-time emulation, TTCAN, CAN XL Ethernet tunneling.
- **Separate project:** FlexRay.

## 8. Verification commands

Run after each PR using the active INET debug build:

```sh
# Build INET (debug)
make -j$(nproc) MODE=debug

# Unit tests
opp_run_unit_tests --load . -p inet -m debug -f 'CanBitTiming_.*\.test'

# CAN protocol tests
opp_run_protocol_tests -m debug -w '^tests/protocol/can$' -f '^Iso11898.*\.test$'

# CAN module tests (lifecycle + SocketCAN PCAP / TShark)
opp_run_module_tests --load . -p inet -m debug -f 'can_(lifecycle|pcap_socketcan)\.test'

# Architecture, naming, interface, and seal gates
doc/project/enforcement/check-architecture.sh src/inet/linklayer/can src/inet/physicallayer/wired/can src/inet/applications/canapp
doc/project/enforcement/check-naming.sh --base origin/master
doc/project/enforcement/check-interfaces.sh
doc/project/enforcement/check-source-seals.sh --base origin/master

# Feature-off matrix check (before final merge)
opp_featuretool disable Can IsoTp && make -j$(nproc) MODE=debug && opp_featuretool enable Can IsoTp
```
