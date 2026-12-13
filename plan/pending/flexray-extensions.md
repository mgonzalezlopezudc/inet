# INET FlexRay — Extension implementation plan for AI agents

**Revision 10 — Synchronization correctness, dependability and performance evaluation**

Revision 10 resolved design gates G1–G3 using the local FlexRay v3.0.1 specification and an OMNeT++ 6.5 kernel experiment. The 20 implementation commits through `f8f1ed4d7f` are integrated in `inet-automotive` at `dff1f47123`. Section 14 records the implementation and verification status. The subsequent roadmap remains separate.

## 1. Metadata and objective

| Item | Value |
|---|---|
| Repository | `mgonzalezlopezudc/inet` |
| Base branch | `inet-flexray` |
| Inspected revision | [`cdb9c77d010be242715227752d34368fb5bcfb5c`](https://github.com/mgonzalezlopezudc/inet/commit/cdb9c77d010be242715227752d34368fb5bcfb5c) |
| Proposed development branch | `inet-flexray-extensions` |
| Plan path | `plan/pending/flexray-extensions.md` |
| Human companion summary | `plan/pending/flexray-extensions-summary.md` |
| Revision | 10 |
| Disposition | Implementation integrated into `inet-automotive`. Closeout authorized on 2026-12-13. |
| Protocol specification (PS10) | `standards/flexray-protocol-3.0.1.pdf` (v3.0.1, Oct 2010; SHA-256 `416c9396c3105740878887cf50d338b2d614cbc51c341b0f759ffd147bf6bd35`) |
| Electrical specification (EPL10) | `standards/flexray-epl-3.0.1.pdf` (v3.0.1; SHA-256 `b1c695cf72a3b5d0f408c1928cd9f38dbbcb5fbeee3ba436e244afff1d3f19eb`) |
| Conformance specification (PCTS10) | `standards/flexray-protocol-conformance-3.0.1.pdf` (v3.0.1; SHA-256 `8aee8305c21f8674a81603c8f9b3ea9b8e05f81864a43afd5fe3e330385f244e`) |
| Kernel / toolchain observed for G3 | OMNeT++ `6.5.0` (CLANG `21.1.8`), INET `4.7.0` debug build |

Improve protocol correctness and make the existing digital 10 Mbit/s TT-D model useful for reproducible real-time communication and dependability research. Preserve distributed controller timing, independent channels, and the existing architecture.

The series covers passive synchronization corrections and automatic recovery (`C1`, `C2a`, `C2`), controlled communication faults (`C3`, `C4`, `C5`), periodic and sporadic workloads (`C6`, `C7`), application identity (`C8`), timing/freshness/buffer/wire observations and offline analysis (`C9`–`C13`), redundant latest-value reception (`C14`), scripted oscillator drift (`C15`, `C15a`), and two integrated research showcases (`C16`, `C17`).

This plan describes the implemented series and its verification. Changes to recorded expectations require separate approval under the baseline rules.

## 2. Implementation series

| ID | Proposed commit subject | Dependencies | Gate status |
|---|---|---|---|
| C1 | `flexray: fix: initialize local sync measurements per cycle` | P0 | G1 **resolved** |
| C2a | `flexray: fix: classify normal clock correction results consistently` | C1 | G2 **resolved** (confirmed normative fix) |
| C2 | `flexray: add: automatic recovery from normal passive` | C2a | G2 **resolved** |
| C3 | `flexray: add: quiescent runtime star branch isolation` | P0 | Independent |
| C4 | `flexray: add: optional digital-link omission` | P0 | G3 **resolved** (`FlexRayFaultLink`) |
| C5 | `flexray: add: deterministic encoded-bit corruption` | C4 | G3 **resolved** (`FlexRayFaultLink`) |
| C6 | `flexray: add: configured periodic traffic streams` | P0 | G4 routine check |
| C7 | `flexray: add: sporadic traffic streams` | C6 | Independent |
| C8 | `flexray: add: serialized application message identity` | C6 | Independent |
| C9 | `flexray: add: identifiable application event observations` | C8 | G5 routine check |
| C10 | `flexray: add: application latency and deadline analysis` | C9 | Independent |
| C11 | `flexray: add: age of information analysis` | C10 | Independent |
| C12 | `flexray: add: buffer and slot outcome observations` | C9 | G5 routine check |
| C12a | `flexray: add: offline buffer outcome analysis` | C12 | Independent |
| C13 | `flexray: add: directed wire utilization analysis` | C9 | G5 routine check |
| C14 | `flexray: add: latest-value redundant reception` | C8, C9 | Independent |
| C15 | `flexray: add: scripted oscillator drift verification` | P0 | Independent |
| C15a | `flexray: add: scripted oscillator drift showcase` | C15 | G6 calibration |
| C16 | `flexray: add: dependability showcase` | C2, C3, C4, C5, C10, C11, C14 | G7a calibration |
| C17 | `flexray: add: workload performance showcase` | C4, C10, C11, C12a, C13, C14 | G7b calibration |

The commit identifiers below refer to the original implementation sequence. The showcase commits record the reference-run calibrations for G6, G7a and G7b.

Deferred: abrupt star interruption, random-drift oscillator compatibility, within-frame frequency variation, additional redundancy policies, detailed resource utilization, PCAP, FIBEX, schedule tools, guardians, automotive gateways, other synchronization modes and bit rates, transport, and AUTOSAR services. See Section 13.

## 3. Repository requirements and architecture

Follow `doc/project/README.md` in the active checkout, especially:

- `doc/project/guide/write-an-implementation-plan.md` and `doc/project/rule/planning.md`: `PLR-GROUNDED`, `PLR-SCOPE`, `PLR-DESIGN`, `PLR-VERIFICATION`, `PLR-APPROVAL`, `PLR-REVISION`.
- `doc/project/rule/architecture.md` and `doc/project/rule/quality.md`: `AR-EXT-REUSE`, `AR-EXT-NOCORE`, `AR-OBS-SIGNALS`, `AR-LIFE-OPERATIONS`, `QR-DESIGN-MINIMAL`, `QR-STATE-OWNER`, `QR-OBJECT-OWNERSHIP`.
- `doc/project/rule/pull-request.md`, `classification.md`, and `testing.md`: `PR-SERIES-PLAN`, `PR-SPLIT-ONE-CHANGE`, `TR-PLAN-PROTOCOL`, `TR-FOCUSED-EVIDENCE`, `TR-BASELINE-DELIBERATE`.
- `doc/project/guide/run-the-gates.md` and `doc/project/audit/seal-list.md`.

The recursively sealed `src/inet/common/packet/` subsystem is excluded. No protocol-specific core modifications, speculative class hierarchies, or centralized schedules. Keep every commit independently buildable and reviewable. Add applicable tests, documentation, release-note obligations, and `Plan:` / final `Change:` trailers in the causative commit. No unapproved baseline changes.

Preserve `D-FLEXRAY-PORTS`: a single controller owns the local schedule and cross-channel decisions; PHYs own digital activity on individual channels; configuration supplies the schedule; hosts generate and consume data; observation modules only subscribe.

```mermaid
flowchart TB
    H[Host] <--> D[Message dispatcher]
    D <--> C[Controller]
    X[Cluster configuration] --> C
    O[Local oscillator clock] --> C
    O --> A[PHY A]
    O --> B[PHY B]
    C <--> A
    C <--> B
    A <--> MA[Channel A medium]
    B <--> MB[Channel B medium]
```

## 4. P0 — Baseline preparation

Record checkout, local modifications, `AGENTS.md`, compiler, OMNeT++, INET, `opp_repl`, and feature configuration. Confirm the local standards SHA-256 digests in `standards/flexray-sources.md` (verified). Establish the baseline build and directly relevant protocol, module, unit, serializer, and example results; confirm fixtures and runner selectors.

From the repository root:

```bash
make -j$(nproc) MODE=debug
make -j$(nproc) MODE=release
opp_run_protocol_tests --load . -p inet -m debug --no-build \
    -w '^tests/protocol/flexray$' -f '^FlexRay.*\.test$'
opp_run_unit_tests --load . -p inet -m debug --no-build \
    -f 'FlexRay(ClockCorrection|FrameCodec)_1\.test$'
opp_run_module_tests --load . -p inet -m debug --no-build \
    -f '(FlexRayInvalidConfiguration_1|WireJunctionTransmissionTracking_1)\.test$'
```

Follow `doc/project/evidence/protocol/flexray/verification.md` for serializer, example, and feature-isolation commands. Report pre-existing failures without altering expectations. Previous recorded results are not fresh execution evidence.

# 5. Synchronization subseries (G1 and G2 resolved)

## Normative evidence summary (G1 and G2)

Graphical SDL diagrams in `standards/flexray-protocol-3.0.1.pdf` (SHA-256 `416c9396c310...`) were rendered and inspected directly:

- **Figure 8-6 (p. 202, `Wait for cycle start [CSP]`)**: Initializes `zSyncCalcResult := WITHIN_BOUNDS` before `CALC_OFFSET`, runs `CALC_OFFSET` every cycle, and runs `CALC_RATE` on odd cycles only.
- **Figure 8-13 (p. 211, `INIT_MEASUREMENT`)**: On even cycles clears `zsDev(1:15)(even:odd)(A:B)!Valid := false`, `Startup := false`, `zsID(1:15) := 0`, `zLine := 0`. On odd cycles preserves even data (`zEO := odd`). If `zCspMode != SYNC` (`NOSYNC`), returns immediately with no local entry. If `zCspMode == SYNC`, allocates `zLine := 1; zsID(1) := pKeySlotID` only on even cycles, and sets `zsDev(1)(zEO)(configuredChannels)!Valid := true; Value := 0` in the current parity only (`Startup` stays `false`).
- **Figure 8-14 (p. 212, `MEASUREMENT`)**: Looks up `vRF!Header!FrameID` in `zsID`; if absent and `zLine >= gSyncFrameIDCountMax`, sets overflow and drops the sample (`measure()` returns `false`); otherwise appends `zLine++`, stores deviation, and sets `!Startup := true` when `SuFIndicator == 1` and `|dev| <= pdAcceptedStartupRange`.
- **Figure 8-17 (pp. 216–217, `CALC_OFFSET`)**: `length(zsMListAB) == 0` → `MISSING_TERM`, `zOffsetCorrection := 0`. `length == 1`: if `zCspMode == SYNC` → `MISSING_TERM`, `0`; else (`NOSYNC`) → `MIDTERM(zsMListAB)`. `length > 1` → `MIDTERM(zsMListAB)`. Out-of-bounds clips to `±pOffsetCorrectionOut` and sets `zSyncCalcResult := EXCEEDS_BOUNDS`.
- **Figure 8-18 (pp. 218–219, `CALC_RATE`)**: `length(zsMRateAB) == 0` OR (`length == 1` AND `zCspMode == SYNC`): preserves `zSyncCalcResult` if already `EXCEEDS_BOUNDS`, else sets `MISSING_TERM`, and leaves `zRateCorrection` unchanged (previous rate). Otherwise computes `MIDTERM + previousRate`, damps toward zero by `pClusterDriftDamping`, clips to `±pRateCorrectionOut`, and on clipping sets `zSyncCalcResult := EXCEEDS_BOUNDS`.
- **CSP mode assignments**: `SYNC` in `COLDSTART_COLLISION_RESOLUTION`, `COLDSTART_CONSISTENCY_CHECK`, `COLDSTART_JOIN` (Clauses 7.2.4.7–7.2.4.12, pp. 186–191) and in `NORMAL_ACTIVE` when `pKeySlotUsedForSync` (`node->keySlotId != 0`, Fig 2-12 p. 57, Fig 2-16 p. 64). `NOSYNC` in `COLDSTART_GAP`, `INTEGRATION_COLDSTART_CHECK`, `INTEGRATION_CONSISTENCY_CHECK` (pp. 188–193), `NORMAL_ACTIVE` without key slot, and **always `NOSYNC` in `NORMAL_PASSIVE`** (Fig 2-15 p. 62).
- **Figure 2-15 (p. 62), Figure 2-16 (p. 64), Figure 2-17 (p. 66, `NORMAL_ERROR_CHECK`), Figure 2-18 (p. 68, `PASSIVE_ERROR_CHECK`)**: Exact counter and state transitions frozen in `C2a` and `C2` below.

## C1 — `flexray: fix: initialize local sync measurements per cycle`

Dependencies: P0. Owner: `FlexRayController` (select CSP mode) and `FlexRayClockCorrection` (measurements and arithmetic). Files: `src/inet/linklayer/flexray/{FlexRayControllerSync.cc,FlexRayClockCorrection.h,FlexRayClockCorrection.cc}` and `tests/unit/FlexRayClockCorrection_1.test`. No public controller API or additional CSP state machine.

**Current gap.** `FlexRayController::beginCycleMeasurements()` calls `beginPair()` only on even cycles and includes `NORMAL_PASSIVE` as a `SYNC` state; `FlexRayClockCorrection::beginPair()` pre-inserts `0` in both even and odd parities on channel A only, biasing the fault-tolerant midpoint toward zero when passive or after an active-even → passive-odd transition.

**Frozen helper contract (PS10 Figures 8-13, 8-14, 8-17, 8-18):**

- Replace `beginPair(int capacity, int localId)` with:
  `void beginCycle(int capacity, int configuredLocalId, int cycleCount, bool includeLocal, std::array<bool, 2> channels);`
- Store `bool localIncluded = false;` (current cycle's `zCspMode == SYNC`), `int capacity = 0;`, and `int localId = 0;` (`configuredLocalId` when allocated on the even start of the current pair, else `0`).
- On **even** `cycleCount`: `measurements.clear(); localId = 0;`. If `includeLocal && configuredLocalId != 0`: set `localId = configuredLocalId` and insert `measurements[localId][0][ch] = 0` for each `ch` where `channels[ch]` is true.
- On **odd** `cycleCount`: retain even entries. If `includeLocal && configuredLocalId != 0 && localId == configuredLocalId` (an entry already allocated on the even cycle; never allocate a new local ID on an odd cycle per Fig 8-13): insert `measurements[localId][1][ch] = 0` for each `ch` where `channels[ch]` is true.
- `localIncluded = includeLocal && configuredLocalId != 0 && localId == configuredLocalId;`
- `bool measure(int id, int channel, int cycleCount, int deviation)`: preserve Boolean contract (`false` denotes capacity overflow `measurements.size() >= capacity` for a new `id`, matching Fig 8-14). If `localId != 0 && id == localId`, return `true` without writing (preventing any injected own-ID sample from overwriting the local zero entry or synthesizing a bogus odd-cycle pair against an active-even local zero entry after transitioning to passive). Otherwise keep first eligible measurement per `(id, cycleCount % 2, channel)`.
- `getOffset(int cycleCount, int limit)` and `getRate(int previousRate, int damping, int limit)`: retain existing list construction, channel selection, integer midpoint, damping, and clipping. Missing-term threshold uses `localIncluded`: `offsets.size() <= static_cast<size_t>(localIncluded)` (i.e. `0` in `NOSYNC`, `<= 1` in `SYNC`), and identically `rates.size() <= static_cast<size_t>(localIncluded)`. A local even entry without an odd counterpart produces no rate pair.

**Controller integration (`FlexRayControllerSync.cc`):**

- Call `beginCycleMeasurements()` on every cycle start (`CYCLE_START`) when `synchronize` is true (remove the `cycleCount % 2 == 0` guard around `correction.beginCycle(...)`).
- **Critical invariant**: keep `if (cycleCount % 2 == 0) startupIdentities.clear();` strictly on **even** cycles so odd-cycle startup-pair matching retains even-cycle identities.
- Derive `bool includeLocal = node->keySlotId != 0 && (sendingStartupFrames() || state == NORMAL_ACTIVE);` (excludes `NORMAL_PASSIVE`, `COLDSTART_GAP`, and integration-check states, matching the PS10 CSP mode table above).

**Test tasks:** add `tests/protocol/flexray/FlexRayPassiveClockMeasurement.test`, reviewer document `tests/protocol/flexray/passive-clock-measurement.md`; adapt `tests/unit/FlexRayClockCorrection_1.test` to `beginCycle`.

Common fixture: `FlexRayPassiveTestNetwork`, two adjacent nodes, nominal phase-aligned clocks, 125 ns A delay, 250 ns B delay when present, compensation A=5/B=10, decoding correction=55 microticks, epoch 10 µs, default 5 ms cycle, TSS 11, 35 µs static slots, action point 4 µs, `simtime-resolution=fs`, seed 0. Target key slot 1 (sync/startup CRC `0x11B`, continuous entries on every configured channel); scripted source has no key slot and no running controller. Use `FlexRayTestSupport::sendFrame` with slot 2, actual cycle count, `sync=true`, `startup=true`, valid CRC, 8 payload words. Target's normal epoch is synchronized; passive threshold 1, fatal threshold 4 unless specified.

| Case | Stimulus | Observable oracle (parent → C1) |
|---|---|---|
| Passive midpoint | Omit cycles 0/1; send in cycle 2 at 10,049.100 µs | Passive at 10.010 ms; residual +4 in both; offset +2 → +4 |
| Active control | Send in cycle 0 at 49.100 µs | Residual +4, offset +2 unchanged |
| Missing remote | Omit cycles 0–2 | Passive entry then `MISSING_TERM` offset status in cycle 2 |
| Active-even / passive-odd | Offset limit=3, halting=false, rate 0, damping=2. Send 49.200 µs (even +8), then 5,049.050 µs (odd +2) | Passive at 5.010 ms; even offset clipped +3 (`EXCEEDS_BOUNDS`); odd offset +1 → +2 and rate −1 → −4 (remote diff −6, damping 2) |

Unit tests (`FlexRayClockCorrection_1.test`): A-only, B-only, and AB local initialization; same-channel vs cross-channel pair; capacity overflow; `NOSYNC` single-sample valid vs `SYNC` local-only `MISSING_TERM`; active-even/passive-odd absent local odd sample and ignored odd own-ID sample; existing FTM/rounding/damping regressions.

Focused protocol: `^FlexRay(PassiveClockMeasurement|SyncLoss|SyncBounds|SyncRatePairing|SyncCorrection|SyncCrossChannelContentError|SyncOffsetBoundary|Ttd.*)\.test$`. Unit: `^FlexRayClockCorrection_1\.test$`. Coverage: selected TT-D corrections, not general CSP conformance. Note: `C1` intentionally changes passive-mode clock correction; check baselines under `TR-BASELINE-DELIBERATE` before regenerating any affected fingerprint.

## C2a — `flexray: fix: classify normal clock correction results consistently`

Dependencies: C1. Owner/files: `src/inet/linklayer/flexray/FlexRayControllerSync.cc` (`advanceCycle`), `src/inet/linklayer/flexray/FlexRayController.h` (if a private helper declaration is needed), and `tests/protocol/flexray/FlexRayTestSupport.h` (add read-only friend accessor `static int missingDoubleCycles(const FlexRayController& controller)`).

**Current gap (confirmed normative defect under G2).** Current `advanceCycle()` independently computes `outOfBounds` and `missing` and updates `missingDoubleCycles` before checking `outOfBounds`. In an odd cycle where `offsetTerm.status == EXCEEDS_BOUNDS` and `rateTerm.status == MISSING_TERM` with `pAllowHaltDueToClock = false`, parent code increments `missingDoubleCycles` from `0` to `1` while entering `NORMAL_PASSIVE`. Under PS10 Figure 8-18 (p. 218) and Figures 2-17/2-18 (pp. 66, 68), CSP produces a single `zSyncCalcResult` with precedence `EXCEEDS_BOUNDS > MISSING_TERM > WITHIN_BOUNDS`, and `EXCEEDS_BOUNDS` **must neither increment nor reset `vClockCorrectionFailed` (`missingDoubleCycles`)**.

**Frozen classification and normal-state error table (PS10 Figures 8-18, 2-17, 2-18):**

Combined cycle result `result`:
- Even cycle: `offsetTerm.status`.
- Odd cycle: `EXCEEDS_BOUNDS` if either `offsetTerm.status == EXCEEDS_BOUNDS || rateTerm.status == EXCEEDS_BOUNDS`; else `MISSING_TERM` if either is `MISSING_TERM`; else `VALID` (`WITHIN_BOUNDS`).

Keep `appliedRate = rateTerm.value` on odd cycles unchanged (per Fig 8-18, `rateTerm.value` holds `previousRate` on `MISSING_TERM` and the clipped rate on `EXCEEDS_BOUNDS`).

| Current state | Cycle | `result` | `missingDoubleCycles` update | Next state (`halting=true` / `halting=false`) |
|---|---|---|---|---|
| `NORMAL_ACTIVE` | Even | `VALID` or `MISSING_TERM` | Unchanged | `NORMAL_ACTIVE` / `NORMAL_ACTIVE` |
| `NORMAL_ACTIVE` | Odd | `VALID` | Reset to `0` | `NORMAL_ACTIVE` / `NORMAL_ACTIVE` |
| `NORMAL_ACTIVE` | Odd | `MISSING_TERM` | Increment by `1`; check thresholds | If `>= fatal`: `HALT` / `NORMAL_PASSIVE`; else if `>= passive`: `NORMAL_PASSIVE` / `NORMAL_PASSIVE`; else `NORMAL_ACTIVE` |
| `NORMAL_ACTIVE` | Even or Odd | `EXCEEDS_BOUNDS` | **Unchanged** | `HALT` / `NORMAL_PASSIVE` |
| `NORMAL_PASSIVE` | Even | `VALID` or `MISSING_TERM` | Unchanged | `NORMAL_PASSIVE` / `NORMAL_PASSIVE` |
| `NORMAL_PASSIVE` | Odd | `VALID` | Reset to `0` | `NORMAL_PASSIVE` (until `C2` recovery) |
| `NORMAL_PASSIVE` | Odd | `MISSING_TERM` | If `< fatal - 1`: increment by `1`; else saturate at `fatal - 1` | If `< fatal - 1`: `NORMAL_PASSIVE`; else `HALT` / `NORMAL_PASSIVE` |
| `NORMAL_PASSIVE` | Even or Odd | `EXCEEDS_BOUNDS` | **Unchanged** | `HALT` / `NORMAL_PASSIVE` |

**Tests:** add `tests/protocol/flexray/FlexRayNormalCorrectionResult.test`, reviewer `tests/protocol/flexray/normal-correction-result.md`. Reuse `C1` A-bus target (ordinary non-key-slot target for single remote sample), 10 µs epoch, nominal timing, compensation 5/55, `passive=1`, `fatal=2`, `halting=false`, scripted sync slot 1:
- **Mixed odd error (`halting=false`)**: omit cycle 0; in cycle 1 send at `5,014.200 µs` (`offset=+8` clipped to `+3` `EXCEEDS_BOUNDS`, `rate=MISSING_TERM`). Combined result is `EXCEEDS_BOUNDS`; target enters `NORMAL_PASSIVE` at `10.010 ms + 75 ns` with `FlexRayTestSupport::missingDoubleCycles(controller) == 0` (parent had `1`). Omit cycles 2/3 → `missingDoubleCycles` becomes `1` (parent had `2`).
- **Control (`halting=true`, high limit)**: omit cycles 0/1 → `NORMAL_PASSIVE` at 10.010 ms (`missingDoubleCycles == 1`); omit cycles 2/3 → `HALT` at 20.010 ms (second consecutive odd `MISSING_TERM` hits `fatal - 1 == 1`).
- **Mixed odd error (`halting=true`)**: immediate `HALT` at `10.010 ms + 75 ns` with `missingDoubleCycles == 0`.
- **Even-only bounds error (`halting=false`)**: send cycle 0 at `14.200 µs` → `NORMAL_PASSIVE` at `5.010 ms` with `missingDoubleCycles == 0`.
- **Saturation in passive (`halting=false`, `fatal=2`)**: omit cycles 0/1, 2/3, 4/5 → `missingDoubleCycles` saturates at `fatal - 1 == 1` and resets to `0` on a subsequent odd `VALID`.

Protocol selector: `^FlexRay(NormalCorrectionResult|PassiveClockMeasurement|Sync.*|Ttd.*)\.test$`.

## C2 — `flexray: add: automatic recovery from normal passive`

Dependencies: C2a. Owner: controller and cluster configuration; files `src/inet/linklayer/flexray/{FlexRayClusterConfiguration.h,FlexRayClusterConfiguration.cc,FlexRayController.h,FlexRayController.cc,FlexRayControllerSync.cc}` and `tests/protocol/flexray/FlexRayTestSupport.h` (add `epochAt(controller, invokeTime, cycle, epochTime, synchronize)`).

**Configuration changes (`FlexRayClusterConfiguration`):**
- Add `int allowPassiveToActive = 0;` to `FlexRayNodeConfiguration`.
- Replace `requireMode(*element, "pAllowPassiveToActive", "0");` with `node.allowPassiveToActive = readInteger(*element, "pAllowPassiveToActive", 0, 31, 0);` (default `0`, rejecting `< 0` and `> 31`).

**Controller recovery state & exact PS10 Figure 2-15/2-16/2-18 transitions:**
- Add private `int passiveRecoveryPairs = 0;` (`vAllowPassiveToActive` in PS10) to `FlexRayController`.
- Reset `passiveRecoveryPairs = 0` in `cancelSchedule()` (covers stop/crash/abort/startup restart) and whenever entering `NORMAL_PASSIVE` from `NORMAL_ACTIVE` (Fig 2-15, p. 62).
- Evaluate recovery only when already in `NORMAL_PASSIVE` during the completed cycle (never on the cycle entering passive), strictly following Figure 2-18 (p. 68):
  - **Even cycle (`VALID` or `MISSING_TERM`)**: no-op (`passiveRecoveryPairs` unchanged).
  - **Even or odd cycle `EXCEEDS_BOUNDS`**: if `halting` → `HALT`; else `passiveRecoveryPairs = 0` (even on an even cycle) and stay `NORMAL_PASSIVE`.
  - **Odd cycle `MISSING_TERM`**: if `missingDoubleCycles < fatal - 1` → `missingDoubleCycles++`, `passiveRecoveryPairs = 0`, stay `NORMAL_PASSIVE`; else if `halting` → `HALT`; else saturate `missingDoubleCycles = fatal - 1`, `passiveRecoveryPairs = 0`, stay `NORMAL_PASSIVE`.
  - **Odd cycle `VALID`**: `missingDoubleCycles = 0`. If `node->allowPassiveToActive > 0`:
    - If `passiveRecoveryPairs < node->allowPassiveToActive - 1`: `passiveRecoveryPairs++`; stay `NORMAL_PASSIVE`.
    - Else (`passiveRecoveryPairs == node->allowPassiveToActive - 1`, saturated): count distinct remote startup pairs `pairs` where `(channels[0] & channels[1]) != 0` in `startupIdentities`. Required minimum: `node->keySlotId != 0 ? 1 : 2`. If `pairs >= required`, transition to `NORMAL_ACTIVE` (Fig 2-16 p. 64; next cycle starts in `SYNC` if `keySlotId != 0`, `NOSYNC` otherwise); else stay `NORMAL_PASSIVE` with `passiveRecoveryPairs` remaining at `allowPassiveToActive - 1`.

No HALT restart. No second measurement table; a private `countStartupPairs()` helper may be shared with `startupCycleEnd()` while preserving the latter's `startupSourceId` check.

**Fixture**: `FlexRayPassiveTestNetwork`, 3 nodes ordered left source (`node[0]`), target (`node[1]`), right source (`node[2]`); adjacent A delays 125 ns, B delays 250 ns, nominal clocks, fs, seed 0. Scripted sources have no running controller; send IDs 1 and 2 with `startup=true, sync=true`, valid CRC, 8 words. Target ordinary TX slot 3 (continuous, A, header CRC `0x5D2`); coldstart target variant key slot 4 (continuous on attached channels, header CRC `0x73A`). Target delay compensation A=5/B=10, decoding=55, damping=2, passive=1, fatal=4, halting=true unless varied. Epoch 10 µs at cycle 0, target only, synchronized. Write ordinary payload before 1 µs; observe absence of TX from passive entry onward. Source sends at `t(k,s) = 10 + 5000*k + 35*(s-1) + 4 µs`.

| Case | Recovery setting / received pairs | Expected |
|---|---|---|
| Entry | Missing 0/1 | Passive at 10.010 ms |
| Disabled | `0`, both IDs in cycles 2–5 | Still passive after 30.010 ms |
| Ordinary threshold 1 | `1`, both IDs in 2/3 | Active 20.010 ms; slot 3 TX 20.084 ms |
| Ordinary threshold 2 | `2`, both IDs in 2–5 | Active 30.010 ms; slot 3 TX 30.084 ms |
| Insufficient then sufficient | `1`, ID 1 only in 2/3, both in 4/5 | Active 30.010 ms, not 20.010 ms |
| Coldstart | `1`, key slot 4, one remote ID in 2/3 | Active 20.010 ms |
| Redundant identity | `1`, ID 1 on AB in 2/3 | Ordinary target stays passive |
| Channel mismatch | `1`, ID 1 on A even / B odd only | Rate missing, no pair, stays passive |
| Interrupted by missing | `2`; both IDs 2/3, omit 4/5, both 6–9 | Active 50.010 ms (reset at 4/5) |
| Interrupted by even bounds (`halting=false`) | `2`; both IDs 2/3 (`passiveRecoveryPairs`→1), cycle 4 even offset +8 with limit 3 (`EXCEEDS_BOUNDS` resets `passiveRecoveryPairs`→0 per Fig 2-18), both IDs 6–9 | Active 50.010 ms, NOT 40.010 ms |
| Fatal missing | Omit 0–7, halting enabled | `HALT` at 40.010 ms; no subsequent ordinary TX |
| Counter wrap | Initial count 60; omit 60/61; threshold 2; both IDs 62/63 and 0/1 | Active at 30.010 ms into cycle 2 |
| Startup-range qualification | `pdAcceptedStartupRange=4`, bounds >8, threshold 1; both sources +100 ns (4 ticks) vs +125 ns (5 ticks) in 2/3 | Recovers at `20.010100 ms` (+4 ticks); stays passive at `20.010125 ms` (+5 ticks) |
| Sync-only frames | Two distinct sync-only (`startup=false`) IDs in 2/3, threshold 1 | Valid terms, 0 startup pairs, stays passive |
| Lifecycle reset | Threshold 2; omit 0/1, both IDs 2/3 (passive at 20.010 ms); stop target 21 ms, restart 22 ms; invoke `FlexRayTestSupport::epochAt("node[1].flexray.controller", 22.1ms, 0, 25.010ms, true)`; omit new 0/1 (passive 35.010 ms); both IDs new 2/3 (stays passive 45.010 ms); both IDs new 4/5 | Active 55.010 ms; slot 3 TX 55.084 ms (proves `passiveRecoveryPairs` cleared on lifecycle stop/restart) |

Tests: `tests/protocol/flexray/FlexRayNormalPassiveRecovery.test`, reviewer `tests/protocol/flexray/normal-passive-recovery.md`; update `tests/module/FlexRayInvalidConfiguration_1.test` to accept `pAllowPassiveToActive` 0/1/31 and reject −1/32. Protocol selector: `^FlexRay(NormalPassiveRecovery|NormalCorrectionResult|PassiveClockMeasurement|Sync.*|Ttd.*)\.test$`; module: `^FlexRayInvalidConfiguration_1\.test$`.

# 6. Controlled communication faults (G3 resolved)

## C3 — `flexray: add: quiescent runtime star branch isolation`

Dependencies: P0. Owner: `FlexRayActiveStar`. Files: `src/inet/physicallayer/wired/flexray/FlexRayActiveStar.{h,cc,ned}` and `tests/networks/flexray/FlexRayStarTestNetwork.ned`.

Inherit `public IScriptable` on `FlexRayActiveStar` and override `void processCommand(const cXMLElement& node) override` with `Enter_Method("processCommand")`:

```xml
<scenario>
    <at t="2ms"><set-branch-state module="star" branch="1" enabled="false"/></at>
    <at t="12ms"><set-branch-state module="star" branch="1" enabled="true"/></at>
</scenario>
```

**Strict contract:**
- Accept only tag `<set-branch-state>` with mandatory attributes `module`, `branch`, `enabled`; reject unknown attributes or child elements.
- Parse `branch` as strict base-10 integer in `0 <= branch < static_cast<int>(enabled.size())`; reject out-of-range or non-integer values with diagnostic containing `"invalid branch index"`. Parse `enabled` strictly as `"true"` or `"false"`; reject others with `"invalid enabled boolean"`. Disconnected branches within valid gate range are permitted.
- Evaluate idempotency before busy/sleep checks: if `enabled[branch] == newState`, return immediately as a no-op with no signal (including during busy forwarding). For any state-changing request (`enabled[branch] != newState`), throw `cRuntimeError` containing `"star is asleep"` if `asleep` is true, or `"star is busy"` if `!ingress.empty()`.
- `ingress.empty()` reflects active forwarding records after `forwardTimer` (priority `-10`, preceding default-priority `0` `ScenarioTimer` at equal timestamps). Downstream propagation of already-emitted signals is unaffected.
- Declare in `FlexRayActiveStar.ned`:
  - `@signal[branchStateChanged](type=long);`
  - `@statistic[branchStateChanged](record=vector?);` (optional/off by default so existing star tests/fingerprints are unchanged; opt in with `**.branchStateChanged.result-recording-modes = +vector`).
- Emit `static_cast<long>(2 * branch + (newState ? 1 : 0))` only on actual state change.
- In `tests/networks/flexray/FlexRayStarTestNetwork.ned`, add `bool hasScenarioManager = default(false);` and `scenarioManager: ScenarioManager if hasScenarioManager;` so existing star tests retain identical module trees and fingerprints.

**Tests:** `tests/protocol/flexray/FlexRayActiveStarRuntimeIsolation.test`, `tests/protocol/flexray/active-star-runtime-isolation.md`, and `tests/module/FlexRayStarBranchState_1.test`. Three awake ECUs, star 100 ns delay, 75 ns branches, epoch 10 µs, continuous A slot 2, 16 bytes, seed 0. Disable branch 1 at 2 ms, restore at 12 ms → node 1 receives cycles 0 and 3 only, node 2 receives all four. Verify reverse-direction isolation, restore, idempotent no-op during busy activity, and error diagnostics for invalid index (`3`), invalid boolean (`"maybe"`), busy change at `60 µs`, and sleeping star (`initiallyAsleep=true` at `2 µs`). Run busy/sleeping physical-stimulus error cases in the protocol suite if needed to avoid duplicating test support. Selectors: protocol `^FlexRayActiveStar(RuntimeIsolation|Forwarding|Contention|Cluster|Wakeup|Overrun)\.test$`; module `^FlexRayStarBranchState_1\.test$`.

## C4 — `flexray: add: optional digital-link omission`

Dependencies: P0. Owner: optional `FlexRayFaultLink`. Files: `src/inet/physicallayer/wired/flexray/FlexRayFaultLink.{ned,h,cc}`.

**G3 Resolution Evidence (executed on OMNeT++ `6.5.0`, INET `4.7.0` debug build):**
A disposable two-node `FlexRayWire` (`cDatarateChannel::MULTI`, 125 ns delay) fixture tested `ScenarioManager::set-channel-param` (`par="disabled"`) across all five required scenarios:
- `DisableBeforeAdmission`, `DisableDuringAdmittedPlusShorten`, and `RestoreDuringOmittedNoShorten` completed without kernel error.
- **`OmissionPlusShorten`** (disable at 40.200 ms, frame starts at 40.212 ms, sender crashes/shortens `txId=309` at 40.220 ms) and **`RestoreDuringOmittedPlusShorten`** (re-enable at 40.218 ms, shorten `txId=310` at 40.222 ms) **both failed with a fatal OMNeT++ 6.5.0 kernel error**:
  `Cannot send transmission update packet (inet::flexray::FlexRayWireSignal)flexRayShortening: The transmission transmissionId=... references was not found (either nonexistent or already finished)`.

Because FlexRay PHYs legitimately shorten transmissions during dynamic-segment cutoff (`ABORT`) and node stop/crash, native channel disabling violates the required omission + update contract. **Selected mechanism: `FlexRayFaultLink`** (2-port specialization of `WireJunction` implementing `IScriptable`), shared by `C4` and `C5` with zero modifications to generic `WireJunction`.

```mermaid
flowchart LR
    P[FlexRay PHY] <--> L[Optional FlexRayFaultLink]
    L <--> M[Passive bus or star]
```

**Concrete NED and C++ contract:**
- `src/inet/physicallayer/wired/flexray/FlexRayFaultLink.ned`:
  - `simple FlexRayFaultLink extends WireJunction` (inherits `inout port[];`, `@wireJunction`, and inherited `WireJunction` statistics `packetReceived`/`channelOwner`, which count base-admitted forwarding calls only; no extra gates because `WireJunction::initialize()` requires `getGateNames().size() == 1`).
  - Parameters: `bool initiallyEnabled = default(true);`, `@class(::inet::flexray::FlexRayFaultLink);`.
  - Signals/statistics: `@signal[linkStateChanged](type=long);` and `@statistic[linkStateChanged](record=vector?);` (`1` enabled, `0` disabled, emitted only on actual state change).
- `FlexRayFaultLink : public physicallayer::WireJunction, public IScriptable`:
  - In `initialize()`: call `WireJunction::initialize()`; verify `numPorts == 2` and both `gate(outputGateBaseId + 0)->isConnected()` and `gate(outputGateBaseId + 1)->isConnected()`, else throw `cRuntimeError`. Set `enabled = par("initiallyEnabled").boolValue();`.
  - In `processCommand(const cXMLElement& node)`: accept `<set-link-state module="..." enabled="true|false"/>`; validate strict attributes (`module`, `enabled`) and `"true"`/`"false"` boolean; reject unknown tags/attributes; emit `linkStateChanged` only on state change.
  - In `handleMessage(cMessage *msg)`:
    - `auto *signal = check_and_cast<cPacket *>(msg);`
    - If `!signal->isUpdate() && !enabled`: call `pruneFinishedTransmissions(); delete signal; return;` (do NOT call `WireJunction::handleMessage`, so no `txList` mapping is created and inherited `packetReceived`/`numMessages` count only base-admitted calls).
    - Otherwise (enabled new element, OR any update regardless of `enabled`): delegate to `WireJunction::handleMessage(msg)` (admitted elements retain their `txList` mapping and forward shortening updates cleanly; omitted elements have no mapping so `WireJunction` ignores their updates cleanly).
  - Zero processing delay; preserve total link propagation (e.g., direct `125 ns` vs `0 ns + 125 ns`, or star branch `75 ns` vs `0 ns + 75 ns`).

**Tests:** `tests/networks/flexray/FlexRayFaultLinkTestNetwork.ned`, `tests/protocol/flexray/FlexRayDigitalLinkOmission.test`, `tests/protocol/flexray/digital-link-omission.md`, and `tests/module/FlexRayFaultLinkConfiguration_1.test` (validating 2-port requirement, unconnected port error, invalid `<set-link-state>` attributes/boolean).
- Transparency: direct vs fault-link-enabled with equal total propagation → identical wire start/end, encoding offset/duration, decoded bytes, delivery, and sync deviations (including overlap and shortening).
- Omission suite: two AB ECUs with fault link on target A; disable 2 ms, restore 12 ms → A receives cycles 0 and 3 only, B receives all four; test both directions, disable after admission + shortening, omission + shortening, restore during omission + shortening, and bounded `txList` size.

Selectors: protocol `^FlexRay(DigitalLinkOmission|StaticDualChannel|DynamicDualChannel|DynamicOverrun)\.test$`; module `^(WireJunctionTransmissionTracking|FlexRayFaultLinkConfiguration)_1\.test$`.

## C5 — `flexray: add: deterministic encoded-bit corruption`

Dependencies: C4. Files: `src/inet/physicallayer/wired/flexray/FlexRayFaultLink.{h,cc,ned}`.

Extend `FlexRayFaultLink` with one armed one-shot command:
```xml
<corrupt-next-frame module="faultLink" ingressPort="0" bitIndex="64"/>
```

**Concrete contract:**
- State: `bool corruptionArmed = false; int armedIngressPort = -1; int armedBitIndex = -1;`
- Parse-time validation in `processCommand`: validate exact attributes (`module`, `ingressPort`, `bitIndex`); require strict integer `ingressPort` in `{0, 1}` and `bitIndex >= 0`; throw `cRuntimeError` immediately on invalid port, negative/malformed `bitIndex`, or unknown attributes. A new command replaces any previously pending armed operation.
- Arrival-time execution in `handleMessage`: applies ONLY when `enabled`, `!signal->isUpdate()`, `corruptionArmed`, `arrivalPort == armedIngressPort`, and `auto *wire = dynamic_cast<FlexRayWireSignal *>(msg)` with `wire != nullptr && wire->isFrame()` (null frames qualify; driven-low symbols, updates, omitted arrivals, and the opposite port do NOT consume the armed fault).
- Check `armedBitIndex < static_cast<int>(wire->bits.size())`, else throw `cRuntimeError("Bit index %d out of range for %zu-bit FlexRay wire signal", armedBitIndex, wire->bits.size())`.
- Flip `wire->bits[armedBitIndex] = !wire->bits[armedBitIndex];` in the incoming `FlexRayWireSignal` owned by `FlexRayFaultLink` before delegating to `WireJunction::handleMessage(msg)`.
- **Critical invariant**: Do **NOT** call `wire->setBitError(true)` and do **NOT** modify `wire->getEncapsulatedPacket()`. `FlexRayPhy::completeReception()` short-circuits to `"coding"` whenever `hasBitError()` is true; flipping only `wire->bits[bitIndex]` ensures bit 12 (first BSS) triggers PHY `"coding"` rejection while bit 64 (first payload bit) decodes normally and triggers controller `"frame CRC"` rejection.
- Disarm (`corruptionArmed = false`) after consuming, emit `@signal[frameCorrupted](type=long)` (`@statistic[frameCorrupted](record=vector?);`) with `static_cast<long>(armedBitIndex)`, and log `EV_INFO` with `ingressPort`, `bitIndex`, and `transmissionId`.

**Tests:** `tests/protocol/flexray/FlexRayDigitalBitCorruption.test`, `tests/protocol/flexray/digital-bit-corruption.md`, and extend `tests/module/FlexRayFaultLinkConfiguration_1.test` (invalid `ingressPort`, negative/malformed `bitIndex`, unknown attribute, out-of-range `bitIndex` on a selected frame).
- Protocol cases: static slot 2 frame at 49 µs (epoch 10 µs, 11-bit TSS), arm at 40 µs on sender→receiver port:
  - Bit 12 (first BSS) → PHY `"coding"` rejection.
  - Bit 64 (first payload bit) → decoded frame, controller `"frame CRC"` rejection.
  - Control without arming succeeds; corrupt A only leaves B unaffected; disable at 40 µs + arm at 41 µs + enable at 2 ms retains armed fault across omitted cycle 0 and consumes it once on cycle 1 at 5,049 µs.

Selectors: protocol `^FlexRay(DigitalBitCorruption|DigitalLinkOmission|FrameValidation|StaticDualChannel)\.test$`; module `^FlexRayFaultLinkConfiguration_1\.test$`.

# 7. Application workloads

## C6 — `flexray: add: configured periodic traffic streams`

Dependencies: P0. Owner: `FlexRayDemoApp`; files `src/inet/applications/flexray/FlexRayDemoApp.{h,cc,ned}`.

**NED additions (`FlexRayDemoApp.ned`):**
- `string configurationModule = default(parent.configurationPath);`
- `string nodeName = default(parent.nodeName);`
- `xml traffic = default(xml("<traffic/>"));`

No changes to `FlexRayNode.ned` or `IFlexRayHost`. Standalone fixtures override `configurationModule`/`nodeName` explicitly.

**XML schema (`<traffic>`):**
- Root must be `<traffic>`. Empty root retains legacy mode (`configurationModule` is never resolved in legacy mode).
- Nonempty `<traffic>` selects configured mode and requires `staticSlot == 0 && dynamicSlot == 0`.
- Each child must be `<stream>` with attributes:
  - Mandatory: `id` (uint32 > 0, unique within generating host), `slotId` (int), `channels` (`"A"`, `"B"`, or `"AB"` — reject `"BA"` or other values), `payloadBytes` (even int `>= 2`), `period` (positive `simtime_t` via `SimTime::parse`, remaining `> 0` after conversion).
  - Optional: `cycleRepetition` (default `1`), `cycleOffset` (default `0`), `phase` (default `"0s"`, nonnegative finite `simtime_t`).
  - Reject unknown attributes or child elements.

**Lifecycle, validation & write path:**
- In `initialize(INITSTAGE_LOCAL)`: parse and validate XML structure/syntax/attribute types; if configured mode is active, call `configuration.reference(this, "configurationModule", true)` **once** (never repeat in `handleStartOperation()`, as `ModuleRefByPar::reference()` throws in debug mode on re-initialization).
- In `handleStartOperation()`: reset `"counter"` stream counters to `0`, and validate every stream against `configuration->getCycle()` and `configuration->getNode(par("nodeName").stringValue())`:
  - Each requested channel must be attached on `node->channels`.
  - Exact matching `FlexRayBufferKey{slotId, ch, cycleRepetition, cycleOffset}` must exist in `node->transmit` for every channel in `channels` (implicitly enforces valid FlexRay `cycleRepetition` and `cycleOffset`).
  - One stream per `(slotId, channel, cycleRepetition, cycleOffset)` transmit buffer.
  - Payload length: static `payloadBytes <= 2 * cycle.staticPayloadWords`; dynamic `payloadBytes == 2 * entry.payloadWords`.
- Generation payload (`"counter"` format): 2-byte big-endian counter modulo `2^16` starting at `0` on each operational start, remaining `payloadBytes - 2` bytes set to `0x00`. Redundant `channels="AB"` writes send identical logical contents to A and B, setting `request->setCycleRepetition(stream.cycleRepetition)` AND `request->setCycleOffset(stream.cycleOffset)` on every `FlexRayReq`.
- Scheduling: in `maybeRun()` (at `t_RUN`), schedule each stream's reusable `cMessage` timer at `simTime() + stream.phase`, then reschedule `scheduleAfter(stream.period, timer)` on each release (`t_RUN + phase + n * period`). In `handleMessageWhenUp()`, dispatch configured stream timers inside an `if (message->isSelfMessage())` branch before the incoming packet/status `else` branch. Cancel all stream timers in `clearTimers()` on stop/crash; delete them in `~FlexRayDemoApp()`.

**Tests (`G4` routine check):** `tests/module/FlexRayMultiStreamTraffic_1.test` (periods 5/10 ms, repetition 4 offset 1, identical AB contents, invalid duplicate ID/buffer, nonexistent buffer, unattached channel, invalid cycle filter, wrong length, legacy+configured conflict, stop/start). Because `FlexRayNode.ned` hardcodes `dispatcher: MessageDispatcher`, define a test-local compound node wiring production `FlexRayDemoApp ↔ RecordingDispatcher ↔ FlexRayInterface` (where `RecordingDispatcher` subclasses `MessageDispatcher` and overrides `arrived(cMessage *, cGate *, const SendOptions&, simtime_t)` to record host `FlexRayReq` writes before delegating unchanged to `MessageDispatcher::arrived`). Use the 3-node `examples/flexray/passive.xml` schedule plus static slot 4 ordinary-frame header CRC `0x019`. Selectors: module `^FlexRayMultiStreamTraffic_1\.test$`; existing protocol `^FlexRay(StaticSingleShot|StaticDualChannel|DynamicDualChannel)\.test$`.

## C7 — `flexray: add: sporadic traffic streams`

Dependencies: C6. Files: `src/inet/applications/flexray/FlexRayDemoApp.{h,cc,ned}`.

Extend `<stream>` in `<traffic>`:
- Optional `mode` attribute: `"periodic"` (default) or `"sporadic"` (reject other values).
- For `mode="sporadic"`: require `minimumInterarrival` (`> 0` after `SimTime::parse`) and `maximumAdditionalDelay` (`>= 0` finite `simtime_t`); reject `period`. For `mode="periodic"`: reject `minimumInterarrival` and `maximumAdditionalDelay`.
- First release at `t_RUN + phase`. Subsequent interarrival = `minimumInterarrival + (maxDelay > 0 ? SimTime(uniform(0.0, maxDelay.dbl())) : SIMTIME_ZERO)` using module RNG 0 (configurable via standard OMNeT++ `**.rng-0` mapping); clamp to `>= minimumInterarrival` against floating-point rounding and ensure `> 0`. Zero `maximumAdditionalDelay` performs no RNG draw.

**Tests:** `tests/module/FlexRaySporadicTraffic_1.test` (min 2 ms, max 3 ms, seed 0; exact 2 ms when max=0; intervals in `[2, 5]` ms; repeatability; periodic coexistence; lifecycle cancellation; invalid attribute combinations). Selector: `^FlexRay(SporadicTraffic|MultiStreamTraffic)_1\.test$`.

## C8 — `flexray: add: serialized application message identity`

Dependencies: C6. Files: `src/inet/applications/flexray/FlexRayDemoApp.{h,cc,ned}` and `src/inet/applications/flexray/FlexRayApplicationIdentity.{h,cc}` (small application-local codec; no public simulation module or new protocol registration).

**Wire encoding (`FlexRayApplicationIdentity`):**
- 8-byte big-endian prefix: `uint32_t streamId` (bytes `0..3`), `uint32_t sequence` (bytes `4..7`). Reference `id=1, seq=42`: `00 00 00 01 00 00 00 2A`.
- Remaining logical bytes `8 .. payloadBytes - 1` are filled deterministically with `0x00` by the sender and treated as `usefulBytes = payloadBytes - 8` synthetic data irrespective of byte values (never infer length from trailing zeros; exclude only static padding beyond `payloadBytes`).
- Local sender sequence counter uses `uint64_t`, starts at `0`, **persists across stop/start** in the same run (unlike C6 `"counter"` streams, which reset to `0` on operational start). Before generating when `nextSequence > UINT32_MAX`, `throw cRuntimeError("FlexRay identified stream %u sequence overflow", streamId)`.
- Each `streamId` must have at most one generating host per run (validated offline via manifest and trace).

**XML extensions (`FlexRayDemoApp.ned`):**
- In `<traffic><stream>`: optional `payloadFormat` attribute: `"counter"` (default) or `"identified"` (reject other values). When `payloadFormat="identified"`, require `payloadBytes >= 8` (even).
- New NED parameter: `xml reception = default(xml("<reception/>"));`.
  ```xml
  <reception>
      <stream id="1" slotId="3" channels="AB" payloadFormat="identified" payloadBytes="16"/>
  </reception>
  ```
- `<reception>` validation:
  - **Receive-only configuration resolution**: `initialize(INITSTAGE_LOCAL)` must call `configuration.reference(this, "configurationModule", true)` whenever **either** `<traffic>` **or** `<reception>` is nonempty.
  - In `handleStartOperation()`: validate each `<reception><stream>` against `configuration`: mandatory attributes `id` (`uint32 > 0`), `slotId` (`1 <= slotId <= min(2047, staticSlots + minislots)`), `channels` (`"A"`, `"B"`, or `"AB"` — must be attached on `node->channels`), `payloadFormat` (must be `"identified"`), `payloadBytes` (even, `>= 8`; if static slot, `<= 2 * staticPayloadWords`). Reject unknown attributes.
  - Expand `channels="AB"` into two `(slotId, channel)` lookup entries pointing to the same logical stream. Reject duplicate `(slotId, channel)` mappings. If multiple `<stream>` entries share the same `id`, require identical `payloadBytes` and `payloadFormat` (and in `C14`, identical `receptionPolicy`).
- Reception validation on `FlexRayInd`:
  - Unmapped `(slotId, channel)` continues legacy raw reception (`receivedOnA`/`receivedOnB`).
  - Mapped `(slotId, channel)`: preserve raw `receivedOnA`/`receivedOnB` signal emission, then validate payload bytes with canonical rejection reasons:
    1. `bytes.size() < 8` → reject with reason `"tooShort"` (ID/seq absent).
    2. Static slot (`slotId <= staticSlots`): require `bytes.size() >= payloadBytes`; dynamic slot: require `bytes.size() == payloadBytes` → else reject with `"lengthMismatch"` (decoded ID/seq reported when `bytes.size() >= 8`).
    3. Decoded `streamId != mapping.id` → reject with `"unexpectedStreamId"` (decoded ID/seq reported).
  - Valid frames pass to admission (`C8` logs acceptance/rejection; `C9` emits structured events; `C14` applies `latestValue` policy).

**Tests:** `tests/unit/FlexRayApplicationMessageCodec_1.test`, `tests/module/FlexRayApplicationMessageIdentity_1.test` (reference bytes `00 00 00 01 00 00 00 2A`, min 8 B, `UINT32_MAX` + overflow `cRuntimeError`, static padding exclusion e.g. 10 B in 16 B frame, receive-only node with empty `<traffic/>`, all three rejection reasons, full production wire path, identical AB identities).

# 8. Observation and analysis

## Observation architecture & concrete schemas

Keep model emission and recording separate (`AR-OBS-SIGNALS`, `AR-ORG-VIS-SPLIT`). Existing numeric vectors and `showcases/flexray/analyze.py` remain unchanged for existing studies. Introduce **one narrowly scoped optional experiment-side listener**:

- **Location**: `src/inet/applications/flexray/measurement/FlexRayEventRecorder.{ned,h,cc}`, NED package `inet.applications.flexray.measurement` (recursively covered by `FlexRayExamples` in `.oppfeatures`, verified by `G5`). Not instantiated by default; disabled recorder writes no files.
- **Typed C++ observation objects.** Emitters deliver synchronous `cObject` subclasses. Listeners copy the fields they need during the callback. OMNeT++ checks the fully qualified payload type declared in NED against the class registered in the emitting module's C++ file.
  - `C9`: `FlexRayDemoApp` emits `applicationEvent` with `inet::flexray::FlexRayApplicationEvent` in `FlexRayExamples`. The original event kinds are `GENERATED`, `RECEIVED`, `ACCEPTED` and `REJECTED`. C14 adds `EQUAL_SEQUENCE_SUPPRESSED` and `OBSOLETE_SUPPRESSED`.
  - `C12`: `FlexRayController` emits `bufferEvent` with `inet::flexray::FlexRayBufferEvent` in the core `FlexRay` feature, alongside the existing `hostWriteRejected` string signal. Buffer event kinds are `BUFFER_UPDATED`, `BUFFER_INVALIDATED`, `SNAPSHOT_SELECTED`, `SNAPSHOT_RESOLVED`, `BUFFER_CLEARED` and `WRITE_REJECTED`. The buffer key is optional for rejected writes with an invalid channel or missing request tag.
  - `C13`: existing `FlexRayWireSignal` emitted on `wireReceptionStarted` and `wireReceptionUpdated` by `FlexRayPhy`.
  - `C16` (optional rejection summary): existing string signal `frameRejected` on `FlexRayController`.
- **`FlexRayEventRecorder.ned` parameters:**
  - `bool enabled = default(false);`
  - `string outputDir = default("${resultdir}");` (expanded with `getEnvir()->getConfig()->substituteVariables(par("outputDir"))`; creates missing parent directories via `std::filesystem::create_directories` before opening files).
  - `string outputPrefix = default("");` (mandatory non-empty when `enabled == true`; refuses to overwrite existing files — throws `cRuntimeError` if any target output file already exists).
  - `string applicationSources = default("");` (space-separated module paths, subscribed to `applicationEvent` in `C9`).
  - `string bufferSources = default("");` (added in `C12`, subscribed to `bufferEvent`).
  - `string wireSources = default("");` (added in `C13`, subscribed to `wireReceptionStarted` and `wireReceptionUpdated` on each listed `FlexRayPhy`; requires `findContainingNode(phy)->getSubmodule("status") != nullptr` (`hasStatus = true` on the observed node, else throws `cRuntimeError` at initialization) and subscribes to `NodeStatus::nodeStatusChangedSignal`, checking `check_and_cast<const NodeStatus *>(obj)->getState() != NodeStatus::UP`).
  - `string rejectionSources = default("");` (added in `C9` with default empty; subscribes to existing `frameRejected` string signal on listed `FlexRayController` modules to record exact per-reason rejection counts into `manifest.json` even under `--cmdenv-express-mode=true`).
- **Initialization, teardown & completion:**
  - Override `int numInitStages() const override { return NUM_INIT_STAGES; }` so both `INITSTAGE_LOCAL` and `INITSTAGE_LAST` execute.
  - Store all subscribed `(opp_component_ptr<cModule>, simsignal_t)` pairs and unsubscribe safely in `~FlexRayEventRecorder()` (avoiding dangling pointers during arbitrary teardown order).
  - At `INITSTAGE_LOCAL`, when `enabled == true`: require at least one non-empty source list (else throw `cRuntimeError`), resolve every declared source via `getModuleByPath(...)` (missing source throws `cRuntimeError`), subscribe immediately (capturing time-zero activity), open only the TSV tables whose source list is nonempty, and write header lines.
  - At `INITSTAGE_LAST` (after `INITSTAGE_PHYSICAL_LAYER` starts each `FlexRayPhy`): verify `phy->isUp()` on each listed wire PHY; if `!phy->isUp()`, record `"initialNotOperating"` into `wireOperationalInterruptions` for that PHY's full path.
  - In `finish()`: re-check `phy->isUp()` on each listed wire PHY (recording `"finalNotOperating"` if down), flush and close all open TSV streams, then write `<outputDir>/<outputPrefix>-manifest.json` with `"completed": true`, reading metadata via `getEnvir()->getConfigEx()->getActiveConfigName()`, `getActiveRunNumber()`, `const char *runId = getVariable(CFGVAR_RUNID)` (default `""` if `nullptr`), and `extern cConfigOption *CFGID_SEED_SET; getEnvir()->getConfig()->getAsInt(CFGID_SEED_SET)`. Destructor closes streams without writing `completed: true` if simulation aborted.
- **Exact file naming & formatting conventions:**
  - `source` column and `manifest.json` paths: always `module->getFullPath()`.
  - Timestamps: exact decimal seconds string via `simTime().str()` (exact at `fs` resolution, parsed offline with Python `Decimal`).
  - Optional/missing fields: empty string `""` between tabs. Channels: `"A"` or `"B"` (or `""`). Booleans: `"0"` or `"1"`.
  - Files:
    - `<prefix>-application-events.tsv` (`C9`, extended outcomes in `C14`):
      `time\tsource\tevent\tstreamId\tsequence\tchannel\tusefulBytes\trejectionReason`
      - `event` values: `generated`, `received`, `accepted`, `rejected`, plus (`C14`) `equalSequenceSuppressed`, `obsoleteSuppressed`.
    - `<prefix>-buffer-events.tsv` (`C12`):
      `time\tsource\tevent\tslotId\tchannel\tcycleRepetition\tcycleOffset\tversion\tpreviousValidVersion\tframeSent\treason`
      - `event` values: `bufferUpdated`, `bufferInvalidated`, `snapshotSelected`, `snapshotResolved`, `bufferCleared`, `writeRejected`.
      - `reason` values: `singleShotConsumed`, `lifecycle`, or existing write-rejection text (empty for other events).
    - `<prefix>-wire-events.tsv` (`C13`):
      `time\tsource\tevent\ttransmissionId\tduration\tisFrame`
      - `event` values: `receptionStarted` (`duration` = full duration), `receptionUpdated` (`duration` = remaining duration).
    - `<prefix>-manifest.json`:
      ```json
      {
        "schemaVersion": 1,
        "completed": true,
        "runId": "...",
        "configName": "...",
        "runNumber": 0,
        "seedSet": 0,
        "traceStart": "0",
        "finishTime": "0.24",
        "sources": {
          "application": ["..."],
          "buffer": ["..."],
          "wire": ["..."],
          "rejection": ["..."]
        },
        "signals": {
          "application": ["applicationEvent"],
          "buffer": ["bufferEvent"],
          "wire": ["wireReceptionStarted", "wireReceptionUpdated"],
          "rejection": ["frameRejected"]
        },
        "wireOperationalInterruptions": {},
        "frameRejections": {}
      }
      ```

## C9 — `flexray: add: identifiable application event observations`

Dependencies: C8. Files: `src/inet/applications/flexray/{FlexRayApplicationEvent.h,FlexRayDemoApp.h,FlexRayDemoApp.cc,FlexRayDemoApp.ned}` and `src/inet/applications/flexray/measurement/FlexRayEventRecorder.{h,cc,ned}`.

Emit `applicationEvent` on `FlexRayDemoApp`:
- `generated`: once per logical release of an identified stream, before AB `FlexRayReq` writes (`streamId`, `sequence`, `channel=""`, `usefulBytes=payloadBytes-8`, `rejectionReason=""`).
- `received`: once per format-validated raw identified copy (`streamId`, `sequence`, `channel="A"|"B"`, `usefulBytes`).
- `accepted`: once per application admission (every valid copy in `C9`; filtered by `latestValue` in `C14`).
- `rejected`: once per configured-mapping validation failure (`channel`, `rejectionReason` in `{"tooShort", "lengthMismatch", "unexpectedStreamId"}`, `streamId`/`sequence` populated when `bytes.size() >= 8`, `usefulBytes=""`).

**Tests (`G5` routine feature-isolation check):** `tests/module/FlexRayApplicationEvents_1.test` (identified 16 B redundant slot 3 stream: 1 `generated`, 2 `received`, 2 `accepted`, `usefulBytes=8`; malformed payload → `rejected` not `accepted`; compare identical config with recorder disabled vs enabled for behavioral/fingerprint neutrality; verify `FlexRay`-only build with `FlexRayExamples` disabled and enabled). Selector: `^FlexRay(ApplicationEvents|ApplicationMessageIdentity)_1\.test$`.

## C10 — `flexray: add: application latency and deadline analysis`

Dependencies: C9. Files: `showcases/flexray/application_analysis.py`, `showcases/flexray/tests/test_application_analysis.py`.

**`experiment.json` multi-config schema:**
```json
{
  "schemaVersion": 1,
  "configs": {
    "Reference": {
      "runNumber": 0,
      "seedSet": 0,
      "T0": "0.1",
      "Tg": "0.15",
      "T1": "0.15",
      "streams": [
        {
          "streamId": 1,
          "source": "FlexRayWorkloadShowcase.node[0].host",
          "destinations": ["FlexRayWorkloadShowcase.node[2].host"],
          "deadline": "0.005"
        }
      ],
      "faultWindows": [
        { "name": "isolation", "faultTime": "0.100", "restoreTime": "0.120" }
      ],
      "bufferSources": ["FlexRayWorkloadShowcase.node[0].flexray.controller"],
      "wireSources": [
        "FlexRayWorkloadShowcase.node[2].flexray.phyA",
        "FlexRayWorkloadShowcase.node[2].flexray.phyB"
      ]
    }
  }
}
```
All time fields are exact decimal seconds strings (`decimal.Decimal`); `Tg` defaults to `T1` (`T0 <= Tg <= T1`); `deadline`, `faultWindows` (used by `C16` recovery metrics), `bufferSources` (used by `C12a`/`C17`), and `wireSources` (used by `C13`/`C17`) are optional per config.

**Public Python API & CLI:**
- `analyze_application_run(manifest_path, events_path, experiment_config) -> dict` (returning per `(streamId, destination)` metrics as JSON-serializable `dict`, with `Decimal` or string exact values) and `main()` CLI (`--experiment <path> --config <name> --prefix <dir/prefix> [--json-out <path>]`) imported by `showcases/flexray/analyze.py`.

**Validation:** verify recorder manifest `completed == true`, matching `configName`, `runNumber`, and `seedSet`, all declared sources and destinations subscribed (`getFullPath()` exact match), trace covers `[0, T1]` (`traceStart <= T0` and `finishTime >= T1`), one generating host per `streamId`, unique `(streamId, sequence)` generation records, nonnegative latency, and known generation for every accepted record. Reject missing/contradictory inputs with `ValueError`.

**Metrics (evaluated per `(streamId, destination)`):**
- **Deadline miss ratio**: eligible cohort `{m : T0 <= gen(m) < T1 and gen(m) + deadline <= T1}`; met iff first `accepted` time `<= gen(m) + deadline`; never-delivered eligible messages count as missed; empty cohort → `None`.
- **Logical delivery ratio & latency**: cohort `{m : T0 <= gen(m) < Tg}`, first `accepted` time `<= T1` (late arrivals included in delivery ratio and latency, counted separately as late); empty cohort or zero accepted → `None`. Raw channel latency (`received - gen`) reported separately per channel.
- **Goodput (owned in `C10`, reused in `C17`)**: sum `usefulBytes * 8` over **unique** `(streamId, sequence)` whose first `accepted` event falls in half-open `[T0, T1)`, divided by `T1 - T0` (bits/s); require `T1 > T0`; report whether any acceptance occurred before `T0` (warm-up indicator). Repeated/duplicate deliveries do not add goodput.

Reference case (ms): gen/acc/D = `0/3/5`, `10/15/5`, `20/26/5`, `30/none/5`, `40/none/10`, `T1=45` → 4 eligible, 2 missed (50%). Test exact boundary `acc == T1 == gen + D` (meets deadline, contributes to latency, excluded from `[T0, T1)` goodput), duplicates, multiple destinations, missing subscription, incomplete manifest, and C9 integration trace. Run `python3 -m unittest discover -s showcases/flexray/tests -p 'test_application_analysis.py'`.

## C11 — `flexray: add: age of information analysis`

Dependencies: C10. Same files (`showcases/flexray/application_analysis.py`, `test_application_analysis.py`). Extends `analyze_application_run(...)` output with `aoi` per `(streamId, destination)`.

For each `(streamId, destination)`, `age(t) = t - gen(freshest accepted up to t)`. Delayed copies with `gen <= freshest_gen` do not reset AoI.

**Exact boundary semantics:**
- Scan all `accepted` events with `acc <= T1` in file order, joining to `generated` records (including messages generated before `T0`).
- **Pre-`T0` warm-up**: if any acceptance has `acc <= T0`, initialize `freshest_gen = max(gen for acc <= T0)`, start integration at `t_start = T0` with `age(T0+) = T0 - freshest_gen` (left limit `T0-` is outside `[T0, T1)` and excluded from `maxObservedAge`).
- **No pre-`T0` acceptance**: wait for the first acceptance with `T0 < acc < T1` (a message generated before `T0` and first accepted at `a` inside `(T0, T1)` DOES qualify and starts integration at `t_start = a` with `age(a+) = a - g`).
- Effective integration duration `T1 - t_start`: if no acceptance occurs in `[0, T1)` or first acceptance is at exact `t == T1` (duration `0`), report `meanAoI = None`, `maxAoI = None`, `effectiveDuration = 0`.
- `maxObservedAge` takes the maximum over all left limits at update boundaries inside `(t_start, T1)` and the right-endpoint limit at `T1`. Report time-averaged AoI, maximum observed AoI, effective duration, and piecewise trajectory points.

Reference case: accept `gen=0` at `3 ms`, `gen=5` at `8 ms`, delayed `gen=0` at `10 ms` (ignored), `T1=13 ms` → mean `(27.5 + 27.5)/10 = 5.5 ms`, max `8 ms`. Test pre-`T0` warm-up, pre-`T0` generation accepted inside `[T0, T1)`, acceptance at exact `T0` and exact `T1`, duplicates, and empty delivery.

## C12 — `flexray: add: buffer and slot outcome observations`

Dependencies: C9. Files: `src/inet/linklayer/flexray/{FlexRayBufferEvent.h,FlexRayController.h,FlexRayController.cc,FlexRayControllerDynamic.cc,FlexRayController.ned}` and `src/inet/applications/flexray/measurement/FlexRayEventRecorder.{h,cc,ned}`.

Append `bool snapshotValid = false;` as the last field of `FlexRayController::Slot` (preserving existing 7-field positional aggregate initialization in `endStaticSlot()`).

| `event` | Fields populated | Emission site |
|---|---|---|
| `bufferUpdated` | `key`, `version=new`, `previousValidVersion` (if prior valid) | `updateBuffer()` when `!invalidate` |
| `bufferInvalidated` | `key`, `version=new`, `previousValidVersion` (if prior valid) | `updateBuffer()` when `invalidate` |
| `snapshotSelected` | `key`, `version=slot.version` | `assembleFrame()` only when `buffer.valid` (`slot.snapshotValid = true`) |
| `snapshotResolved` | `key`, `version=slot.version`, `frameSent=slot.frameSent` | `commitTransmission()` (normal static/dynamic end) and `cancelSchedule()` (before `slots = {}`), only when `slot.snapshotValid` |
| `bufferCleared` | `key`, `previousValidVersion=buffer.version`, `reason="singleShotConsumed"` or `"lifecycle"` | `commitTransmission()` (when valid single-shot matching-version buffer is cleared) and `clearController()` (for each previously valid buffer after `cancelSchedule()`) |
| `writeRejected` | `key` (when `FlexRayReq` valid, else empty), `reason` (existing string) | `updateBuffer()` rejection branches (preserving existing `hostWriteRejected` string signal) |

Source-grounded disposal paths: `endStaticSlot()` and `finishDynamicSlot()` (used by `DYNAMIC_ADVANCE`, `DYNAMIC_RESYNC`, `DYNAMIC_CUTOFF`, `endDynamicSegment()`) call `commitTransmission(slot)`. Inside `commitTransmission(slot)`, emit **`snapshotResolved` BEFORE `bufferCleared(singleShotConsumed)`** so `C12a` always observes `frameSent == 1` prior to single-shot consumption. `enterStartupListen()`, stop, and crash call `cancelSchedule()` (resolving open valid snapshots with current `slot.frameSent` without clearing buffers as sent); `clearController()` calls `cancelSchedule()` then clears valid buffers with `reason="lifecycle"`. Writes arriving while the controller is operationally down (`handleMessageWhenDown()`) are silently deleted as in parent code. Never emit snapshot events for static null frames (`!buffer.valid`).

**Tests (`G5` feature check):** extend `tests/protocol/flexray/FlexRayStaticSingleShot.test` and `static-communication.md`; add `tests/protocol/flexray/FlexRayBufferOutcomes.test` (bare `FlexRay`-only fixture with test-local `cListener`, no app dependency) and `tests/module/FlexRayBufferRecording_1.test` (`FlexRayExamples`-enabled fixture exercising `FlexRayEventRecorder` writing `buffer-events.tsv`). Selectors: protocol `^FlexRay(BufferOutcomes|StaticSingleShot|StaticNullFrame|DynamicOverrun|TtdLifecycle)\.test$`; module `^FlexRayBufferRecording_1\.test$`.

## C12a — `flexray: add: offline buffer outcome analysis`

Dependencies: C12. Files: `showcases/flexray/buffer_analysis.py`, `showcases/flexray/tests/test_buffer_analysis.py`.

**Public Python API & CLI:** `analyze_buffer_run(manifest_path, events_path, T0, T1) -> dict` and CLI `--prefix <dir/prefix> --t0 <dec> --t1 <dec> [--json-out <path>]`, imported by `showcases/flexray/analyze.py`.

Consume `<prefix>-buffer-events.tsv` and `<prefix>-manifest.json` in exact file order, replaying strictly events with `time <= T1` (never peeking past `T1`). Validate `manifest["completed"] == True`, `T0 <= T1`, `traceStart <= T0`, `finishTime >= T1`, non-empty `manifest["sources"]["buffer"]`, and nondecreasing TSV timestamps (raising `ValueError` on any violation). Key versions by `(runId, controller, slotId, channel, cycleRepetition, cycleOffset, version)`.
- Track per-buffer current valid version, per-version open snapshot count, and whether any snapshot resolved with `frameSent == 1`.
- Terminal classification occurs when a version is no longer current AND has zero open snapshots:
  - If any snapshot reached `frameSent == 1`: **sent** (including `singleShotConsumed`; consumption without a prior `frameSent == 1` is a trace-consistency `ValueError`).
  - Else classify by its removal cause: **`supersededWithoutSent`** (replaced by a newer `bufferUpdated`), **`invalidatedWithoutSent`**, or **`clearedByLifecycleWithoutSent`**.
- **Reporting window**: closed `[T0, T1]` for terminal event timestamps (consistent with `time <= T1` replay; e.g., at `T1 = 60 µs` v1 is pending, at `T1 = 80 µs` v1 is resolved sent). Versions still current or with open snapshots at `T1` are reported separately as **pending**. Report `writeRejected` event counts within `[T0, T1]` separately by reason.

Run `python3 -m unittest discover -s showcases/flexray/tests -p 'test_buffer_analysis.py'`.

## C13 — `flexray: add: directed wire utilization analysis`

Dependencies: C9. Files: extend `src/inet/applications/flexray/measurement/FlexRayEventRecorder.{h,cc,ned}`; add `showcases/flexray/wire_analysis.py`, `showcases/flexray/tests/test_wire_analysis.py`. Zero production `FlexRayPhy` changes.

**Public Python API & CLI:** `analyze_wire_run(manifest_path, events_path, T0, T1) -> dict` and CLI `--prefix <dir/prefix> --t0 <dec> --t1 <dec> [--json-out <path>]`, imported by `showcases/flexray/analyze.py`.

Measure inbound wire activity observed at one operational receiving `FlexRayPhy`, separately per channel A/B, subscribing to existing `wireReceptionStarted` and `wireReceptionUpdated`.
- **Included activity**: all `wireReceptionStarted` arrivals at the operational PHY (frames and driven-low symbols, regardless of `driverEnabled` or local transmission, because it measures inbound wire occupancy; `isFrame` column `0`/`1` is preserved in `wire-events.tsv` for optional diagnostics).
- **Operational availability & manifest validation**: `FlexRayEventRecorder` requires `hasStatus = true` on any node with a listed wire PHY, verifies `phy->isUp()` at `INITSTAGE_LAST` and `finish()`, and subscribes to `NodeStatus::nodeStatusChangedSignal` on `findContainingNode(phy)->getSubmodule("status")` to record any non-`UP` transition into `manifest.json["wireOperationalInterruptions"][phyFullPath]`. `wire_analysis.py` validates `manifest["completed"] == True`, `T0 < T1`, `traceStart <= T0`, `finishTime >= T1`, non-empty `manifest["sources"]["wire"]`, nondecreasing TSV timestamps, and raises `ValueError` if any interruption is recorded for that PHY within `[0, T1]` or if the PHY is missing from `manifest.json`.
- **Interval union**: start `s`, duration `d` → end `e = s + d`; shortening update at `u` with remaining `r` (`0 <= r`, `s <= u <= e`, `u + r <= e`; reject extensions and unknown IDs) sets `e = u + r`. Merge intervals into non-overlapping union, clip to half-open `[T0, T1)`, divide total duration by `T1 - T0`.

Reference: `[1, 4)`, `[3, 5)`, `[8, 12)` on `[0, 10)` ms → union `[1, 5) ∪ [8, 10)` = `60%`. Add `tests/protocol/flexray/FlexRayWireObservation.test` (`FlexRay`-only, static slot 2 25.4 µs RX `[49.125, 74.525) µs` + shortened `[149.125, 159.125) µs` on `[0, 200) µs` = `17.7%`, plus overlap) and `tests/module/FlexRayWireRecording_1.test` (`FlexRayExamples`-enabled recorder test, including a node-stop interruption check verifying `wireOperationalInterruptions` rejects utilization). Run `python3 -m unittest discover -s showcases/flexray/tests -p 'test_wire_analysis.py'`.

# 9. Redundancy

## C14 — `flexray: add: latest-value redundant reception`

Dependencies: C8, C9. Files: `src/inet/applications/flexray/{FlexRayApplicationEvent.h,FlexRayDemoApp.h,FlexRayDemoApp.cc,FlexRayDemoApp.ned}` and `src/inet/applications/flexray/measurement/FlexRayEventRecorder.cc`.

Add optional attribute `receptionPolicy` to `<reception><stream>`: `"independent"` (default) or `"latestValue"` (reject unknown values; multiple mappings for the same logical `id` must agree on `receptionPolicy`).

- Share one `std::optional<uint32_t> highestSequence` per logical `streamId` across its A/B mappings at each receiver, **persisting across stop/start** in the same run (matching sender sequence persistence).
- Malformed frames (`rejected` in C8) do NOT inspect or modify `highestSequence`.
- On format-valid identified frame (after emitting `received`):
  - If `!highestSequence` or `seq > *highestSequence`: update `highestSequence = seq` and emit `accepted`.
  - Else if `seq == *highestSequence`: emit `equalSequenceSuppressed`.
  - Else (`seq < *highestSequence`): emit `obsoleteSuppressed`.
- Simultaneous arrivals at equal `simtime_t` follow OMNeT++'s deterministic sequential event delivery order (first processed is `accepted`, second is `equalSequenceSuppressed`; no buffering or fixed channel preference).

**Tests:** `tests/module/FlexRayLatestValueReception_1.test` (A-first, B-first, simultaneous, single-channel missing via disabled star branch or single-channel source, equal 42, unseen 43 after 44, independent streams sharing frame ID on different channels, FlexRay cycle `63 → 0` wrap while 32-bit sequence continues monotonically, receiver restart persistence, `"independent"` default). Selector: `^FlexRay(LatestValueReception|ApplicationEvents|ApplicationMessageIdentity)_1\.test$`.

# 10. Oscillator experiments

## C15 — `flexray: add: scripted oscillator drift verification`

Dependencies: P0. Test-only integration fixture; no protocol or clock source changes. Files: `tests/networks/flexray/FlexRayPassiveTestNetwork.ned` (add conditional `bool hasScenarioManager = default(false);` and `scenarioManager: ScenarioManager if hasScenarioManager;`), `tests/protocol/flexray/FlexRayScriptedDrift.test`.

Uses existing `ConstantDriftOscillator` / `DriftingOscillatorBase::processCommand()`: `<set-oscillator module="node[0].clock.oscillator" drift-rate="100"/>` and existing `OscillatorBase` `@statistic[driftRateChanged]`.

Deterministic isolated fixture: `FlexRayPassiveTestNetwork` (`hasScenarioManager = true`), nominal 25 ns oscillator, no TX entries, target epoch `10 µs` with synchronization disabled, seed 0, fs. Step `+100 ppm` at `2.010 ms`, restore `0 ppm` at `12.010 ms`. Assert monotonic local clock around steps (`step − 25 ns`, `step`, `step + 25 ns`), next cycle boundary at `2.010 ms + 3 ms / 1.0001 ≈ 5.009700030 ms` (verified against independent piecewise rate integral within `<= 1` nominal microtick + rounding), subsequent boundaries under `0/+100/0 ppm`, zero TX/RX events, observed `driftRateChanged`, and unchanged control run. Selector: `^FlexRayScriptedDrift\.test$`.

## C15a — `flexray: add: scripted oscillator drift showcase`

Dependencies: C15, `G6` calibration. Files:
- `src/inet/linklayer/flexray/FlexRayController.ned`: add opt-in `@statistic` declarations (`record=vector?`) for existing signals `offsetCorrection`, `offsetCorrectionStatus`, `rateCorrection`, `rateCorrectionStatus` (zero impact on unrelated simulations).
- `showcases/flexray/FlexRayShowcase.ned`: add conditional `bool hasScenarioManager = default(false);` and `scenarioManager: ScenarioManager if hasScenarioManager;` (preserving existing `OscillatorDrift` and `NominalClocks` configs unchanged).
- `showcases/flexray/synchronization/{omnetpp.ini,oscillator-faults.xml,doc/index.rst}` and `showcases/flexray/analyze.py`.

**Configuration & `analyze.py` compatibility:**
- Keep existing `OscillatorDrift` and `NominalClocks` untouched in `showcases/flexray/synchronization/omnetpp.ini` and `CONFIGURATIONS["synchronization"]`.
- Add new configs extending `NominalClocks` (all nodes 0 ppm initially, `hasScenarioManager = true`, opt-in vector recording for `offsetCorrection*`, `rateCorrection*`, `driftRateChanged`): `NominalReference` (inert script), `FrequencyStep` (`node[0].clock.oscillator` stepped to `+100 ppm` in a verified NIT after 100 ms), and `TemporaryFrequencyStep` (`+100 ppm` then restored to `0 ppm` in a later NIT `>= 10 ms` afterward).
- Add a separate study key `"synchronization-steps"` in `showcases/flexray/analyze.py` so existing `analyze.py synchronization` remains backward-compatible.
- **`G6` quiescence check**: `NominalReference`, `FrequencyStep`, and `TemporaryFrequencyStep` inherit `starOnA = false` (passive bus on channel A, instantiating `tap[0]`) from `NominalClocks`. Scope OMNeT++ eventlog recording in the calibration run with `record-eventlog = true`, `eventlog-recording-intervals` spanning `±1 ms` around each drift step, `**.module-eventlog-recording = false`, `*.node[0].flexray.phyA.module-eventlog-recording = true`, and `*.tap[0].module-eventlog-recording = true` (capturing both local TX and inbound wire arrivals at `node[0].flexray.phyA`). Verify via a Python helper in `analyze.py` (or a test-only PHY signal check if `.elog` omits any wire duration) that no local TX or inbound encoded interval spans either drift step.

# 11. Research showcases

Common parameters: real startup, 10 Mbit/s TT-D, 5 ms cycle, 85 static slots × 35 µs, 219 dynamic minislots × 9 µs, static action point 4 µs, 16-byte static payload, `gCycleCountMax=63`, `simtime-resolution=fs`, 240 ms run, seed 0.

## C16 — `flexray: add: dependability showcase`

Dependencies: C2, C3, C4, C5, C10, C11, C14, `G7a` calibration. Files:
- `src/inet/linklayer/flexray/FlexRayController.ned`: add opt-in `@statistic[syncMeasured](record=vector?);` (`C16` records only `controllerState`, `cycleStarted`, and `syncMeasured` on controllers, so it has no dependency on `C15a`'s `offsetCorrection*`/`rateCorrection*` statistics).
- `showcases/flexray/dependability/{FlexRayDependabilityShowcase.ned,omnetpp.ini,cluster.xml,faults.xml,experiment.json,doc/index.rst}`, `showcases/flexray/analyze.py`, `showcases/flexray/index.rst`.

**Topology (`FlexRayDependabilityShowcase.ned` — standalone network, not extending `FlexRayCluster`):**
- 3 dual-channel `FlexRayNode`s (`node[0]` key slot 1, `node[1]` key slot 2, `node[2]` receive-only ordinary target), symmetric dual active stars (`starA`, `starB`, both `initiallyAsleep = false`, 100 ns forwarding, 75 ns branches).
- `FlexRayFaultLink` (`faultLinkA`, `faultLinkB`, initially enabled) inserted on `node[2]`'s A and B branches preserving total 75 ns branch delay (`0 ns + 75 ns`), with explicit port orientation `port[0]` facing `starA`/`starB` (branch index `2`) and `port[1]` facing `node[2].channelA`/`channelB`. All inter-ECU paths = 250 ns nominal → `pDelayCompensationA/B = 10` on every node (residuals verified in `G7a`).
- Includes `ScenarioManager` and `FlexRayEventRecorder` (subscribing `applicationSources` to `node[0].host` and `node[2].host`, and `rejectionSources` to `node[2].flexray.controller` so `frameRejections["...node[2].flexray.controller"]["frame CRC"]` is recorded directly in `manifest.json` even under `--cmdenv-express-mode=true`).
- All nodes `initiallyAwake = true`, no wakeup requests, coldstart `runAt` 3/70 µs, target 80 µs, `pdListenTimeout` 4000/20000 microticks. Identified redundant slot 3 traffic (16 B, period 5 ms, deadline 5 ms, `latestValue` on `node[2]`). Target `pAllowPassiveToActive=1`, cluster passive=1, fatal=4, halting=true.

| Config | Controlled stimulus and required observation |
|---|---|
| `Reference` | No fault; all nodes active, continuous accepted messages |
| `ChannelAFault` | `faultLinkA` disabled for 4 complete cycles; B maintains delivery (report continued availability & inter-update gap, not recovery) |
| `RecoverableTargetIsolation` | `faultLinkA` and `faultLinkB` disabled for 2 complete double cycles (`k` to `k+4`); restore before key slot in even cycle `k+4`; target degrades to `NORMAL_PASSIVE` then recovers to `NORMAL_ACTIVE` |
| `FatalTargetIsolation` | Both fault links disabled for 5 complete double cycles (`k` to `k+10`), then restored at even cycle `k+10` (matching `faultWindows`); target reaches `HALT` before restore and remains in `HALT` with no automatic recovery even after connectivity returns |
| `CorruptedRedundantCopy` | Arm `faultLinkA` (`ingressPort="0"`, star→`node[2]`, `bitIndex="64"`) between key slot 2 and slot 3; verify `faultLinkA` `frameCorrupted` vector (`bitIndex=64`), `manifest.json` `frameRejections["...node[2].flexray.controller"]["frame CRC"] == 1`, zero `received`/`accepted` on A for that sequence in `application-events.tsv`, and `received`/`accepted` on B for that exact `(streamId, sequence)` |
| `StarBranchIsolation` | Disable and restore `starB` `branch="2"` (connected to `node[2]` via `faultLinkB`) in verified star-wide quiescent intervals (`branchStateChanged` vector recorded); A maintains delivery |

`G7a` freezes reference even cycle `k` (`>= 100 ms`), exact fault/restore timestamps in `experiment.json` (`configs.<name>`), and verifies surviving sources and residuals. Recovery metrics (computed in `showcases/flexray/analyze.py` using `experiment.json` fault/restore timestamps): controller recovery = `first NORMAL_ACTIVE after restore - restore` (only if target became passive; right-censored/not-recovered if never recovered); application recovery = `first accepted after restore - restore` only if an actual delivery gap occurred.

## C17 — `flexray: add: workload performance showcase`

Dependencies: C4, C10, C11, C12a, C13, C14, `G7b` calibration. Files:
- `src/inet/linklayer/flexray/FlexRayController.ned`: add opt-in `@statistic[staticSlotStarted](record=vector?);` (enabled only for the selected sender in phase configs).
- `showcases/flexray/workloads/{FlexRayWorkloadShowcase.ned,omnetpp.ini,cluster.xml,experiment.json,doc/index.rst}`, `showcases/flexray/analyze.py`, `showcases/flexray/index.rst`.

**Topology (`FlexRayWorkloadShowcase.ned`):**
- Same symmetric 3-ECU dual active-star base as `C16` (`node[0]` coldstart key slot 1 + primary traffic sender, `node[1]` coldstart key slot 2 + dynamic slot 86/87 helper, `node[2]` receiver with `hasStatus = true` for `C13` PHY availability monitoring; `starA` and `starB` awake, 75 ns branches, 100 ns forwarding, `pDelayCompensationA/B = 10`, nominal 0 ppm oscillators, `initiallyAwake = true`, `runAt` 3/70/80 µs, `pdListenTimeout` 4000/20000 microticks).
- `FlexRayFaultLink` (`faultLinkA`, initially enabled, `0 ns + 75 ns` split, `port[0]` facing `starA` branch `2`, `port[1]` facing `node[2].channelA`), plus `ScenarioManager` and `FlexRayEventRecorder` (subscribing to `applicationEvent`, `bufferEvent`, and `node[2].flexray.phyA/phyB` wire signals as required per study).
- Study key `"workloads"` in `showcases/flexray/analyze.py` (distinct from existing `"scheduling"` study even where config names overlap).
- Observation window `[T0, T1)`: `T0` at a complete observed even cycle `>= 100 ms`, `T1 = T0 + 50 ms` (10 full cycles).

| Configs | Fixed conditions and controlled change | Required comparison |
|---|---|---|
| `PhaseBefore`, `PhaseAfter` | `node[0]` → `node[2]` on A, static slot 3 (CRC `0x5D2`), 16 B, 5 ms period, deadline 5 ms. RUN-relative phase chosen from `G7b` reference run so releases fall `assembly − 1 µs` vs `assembly + 2 µs`. Record `staticSlotStarted` (filtered to `vecvalue == 3` in `analyze.py`) and `cycleStarted` on `node[0]`. | Report measured `release - assembly` per release (fail if any release crosses assembly), selected buffer version (`C12`), latency (`C10`), and AoI (`C11`). |
| `EarlierSlotEmpty`, `EarlierSlotOccupied` | Channel A dynamic slots 86 (`node[1]`, CRC `0x4D5`) and 87 (`node[0]`, CRC `0x520`), repetition 1, offset 0, `payloadWords=8` (16 B), continuous, `pLatestTx=188`. Slot 86 empty vs populated before dynamic action point. | Observe slot 87 TX start, delivery time, latency, and valid decode without cutoff. |
| `FastContinuous`, `FastSingleShot` | `node[0]` → `node[2]` slot 3 A, 16 B, 1 ms period vs 5 ms slot opportunity, identical releases. | Superseded-unsent counts (`C12a`), sent milestones, latency, and AoI. |
| `SparseContinuous`, `SparseSingleShot` | Same as fast with 10 ms period (one release strictly before every other eligible slot). | In the intervening slot, `SparseSingleShot` shows `bufferCleared(singleShotConsumed)` after the prior slot, no `snapshotSelected` in `buffer-events.tsv`, an ongoing 25.4 µs `isFrame=1` slot-3 frame in `wire-events.tsv` (static null frame on the wire), and no `received`/`accepted` event in `application-events.tsv`; `SparseContinuous` shows a second `snapshotSelected` + `received` + `equalSequenceSuppressed` for the repeated sequence (`FlexRayStaticSingleShot.test` remains the direct `!flexray.nonNull` header assertion). |
| `AOnly`, `RedundantAB`, `AOnlyFault`, `RedundantABFault` | Same dual-star topology, clocks, key slots, useful bytes (8 B), stream ID 1, 5 ms period, `latestValue` on `node[2]`. Vary only slot-3 application mapping and ordinary B transmit assignment (omit ordinary B slot-3 assignment in A-only so B sends no null frame). `faultLinkA` omits `node[2]` A for 4 complete cycles in fault variants. | Raw A/B counts, logical delivery ratio, equal/obsolete suppression, latency, goodput (`C10`), AoI (`C11`), and directed inbound wire utilization per PHY (`C13`). Note: `phyB` retains nonzero (~1.02%) sync-frame baseline utilization in `AOnly` from key slots 1 and 2, increasing to ~1.52% in `RedundantAB`. |

# 12. Verification and documentation

## Focused runners

Rebuild matching debug library after compiled/generated inputs change:

```bash
make -j$(nproc) MODE=debug
opp_run_protocol_tests --load . -p inet -m debug --no-build \
    -w '^tests/protocol/flexray$' -f '<commit-selector>'
opp_run_module_tests --load . -p inet -m debug --no-build -f '<commit-selector>'
opp_run_unit_tests --load . -p inet -m debug --no-build -f '<commit-selector>'
```

Protocol reviewer documents under `tests/protocol/flexray/` (same commit as behavior, following `TR-PLAN-PROTOCOL`): `C1` `passive-clock-measurement.md`, `C2a` `normal-correction-result.md`, `C2` `normal-passive-recovery.md`, `C3` `active-star-runtime-isolation.md`, `C4` `digital-link-omission.md`, `C5` `digital-bit-corruption.md`.

## Integration gates & documentation ownership

Follow `doc/project/guide/run-the-gates.md`: verify `FlexRay` enabled, disabled, and minimal-dependencies (`FlexRay`-only without `FlexRayExamples`) in both debug and release modes; check architecture, naming, source seals, and affected fingerprints (`C1`/`C2a` may deliberately alter passive-mode fingerprints — obtain approval under `TR-BASELINE-DELIBERATE` before regenerating; all other commits disabled/uninstantiated must preserve existing behavior).

Update `doc/project/design/flexray-{model-architecture,anatomy}.md`, `doc/project/evidence/protocol/flexray/{features,checks,verification}.md`, and `doc/project/evidence/model/flexray/{notes,results}.md` only where facts change. Update `doc/project/evidence/protocol/flexray/standards.md` only if maintainer approves retargeting its `inet-standards` links to `standards/`.

# 13. Subsequent roadmap (not executable commits)

| Feature | Priority / prerequisite |
|---|---|
| Abrupt star interruption | High; resolve scheduled update ordering and effective end tracking first |
| Static bus guardian | High; define independent timing, authorized windows, and protected command boundary |
| PCAP export | High; decoded receive frames first, link type 210, exact pseudo-header; respect seal |
| Schedule visualization | High; configured opportunities distinct from realized timings |
| FIBEX schedule import | High; selected schema and mapping to existing configuration |
| Automotive gateways | Very high; approved combined CAN/FlexRay base, fixed-size CAN→FlexRay first |
| Preferred channel / agreement policies | Medium; specify fallback and mismatch contracts |
| Detailed resource accounting | Medium; explicit static/dynamic denominators |
| `RandomDriftOscillator` support | Medium; compatibility and PHY timing design |
| Within-frame drift | Lower; establish physical fidelity requirement |

Protocol completeness deferred to separate standards-grounded plans: `DEFAULT_CONFIG`, `FREEZE`, deferred host commands, key-slot-only, MTS, driver sleep, manual/automatic WUDOP, frame-based wakeup, cascaded stars, TT-L/TT-E, 2.5/5 Mbit/s, ISO 10681-2 transport.

# 14. Approval gates, verification checks and completion

| ID | Classification | Status & Evidence | Affected work |
|---|---|---|---|
| G1 | Normative design blocker | **RESOLVED** — Local `standards/flexray-protocol-3.0.1.pdf` (SHA-256 `416c9396...`) Figs 8-6 (p. 202), 8-13 (p. 211), 8-14 (p. 212), 8-17 (pp. 216–217), 8-18 (pp. 218–219), and Clauses 2.3.6–2.3.7, 7.2.4.x inspected graphically. Per-cycle `beginCycle`, `measure` Boolean overflow + pair-scoped `localId` guard, `SYNC`/`NOSYNC` `size==1` rules, and even-only `startupIdentities.clear()` frozen in `C1`. | C1/C2a/C2 |
| G2 | Normative design blocker | **RESOLVED** — Local PS10 Figs 2-15 (p. 62), 2-16 (p. 64), 2-17 (p. 66), 2-18 (p. 68), and 8-18 (p. 218) inspected graphically. `C2a` confirmed as normative fix (`EXCEEDS_BOUNDS` does not increment `vClockCorrectionFailed`). Exact `NORMAL_PASSIVE` bounds reset (`vAllowPassiveToActive := 0` even on even cycles with `halting=false`), `fatal - 1` saturation, and `pAllowPassiveToActive - 1` threshold frozen in `C2a`/`C2`. | C2a/C2 |
| G3 | Architecture/design blocker | **RESOLVED** — Disposable OMNeT++ `6.5.0` / INET `4.7.0` debug runs proved native `set-channel-param disabled=true` crashes the kernel on `OmissionPlusShorten` and `RestoreDuringOmittedPlusShorten` (`transmissionId not found`). Selected `FlexRayFaultLink` (2-port `WireJunction` specialization) for `C4`/`C5`. | C4/C5/C16/C17 |
| G4 | Routine fixture verification | `FlexRayMultiStreamTraffic_1.test` passed on the integrated debug build. | C6 |
| G5 | Routine build/feature verification | Passed debug and release builds and smoke runs with FlexRay enabled, disabled and enabled with only its declared dependencies. The recorder ran in the enabled profile and was excluded in the minimal profile. | C9/C12/C13 |
| G6 | Experimental calibration | All three scripted-drift runs and their analyzer passed. The wire traces confirmed local TX/RX quiescence on `node[0].flexray.phyA` at 107.034 ms and 127.034 ms. | C15a |
| G7a | Experimental calibration | C16 records even cycle 20 at 100.138 ms, zero synchronization residuals and the script timing. All six configurations and the analyzer passed on the integrated debug build. | C16 |
| G7b | Experimental calibration | C17 records slot 3 assembly at 100.208 ms and the window from 100.138 ms to 150.138 ms. The integrated debug build passed all 12 workload runs and the analyzer, including the release phases on either side of assembly. | C17 |

## Revision 10 disposition

- **Contract & commit-boundary polish**: Required emitting `snapshotResolved` strictly before `bufferCleared(singleShotConsumed)` in `C12` `commitTransmission()` (matching `C12a`'s consistency invariant); split `FlexRayApplicationEvent::Kind` cleanly between `C9` (4 kinds) and `C14` (2 suppression kinds); clarified `C16` controller vector scope (`controllerState`, `cycleStarted`, `syncMeasured` — independent of `C15a`); replaced `C17` `SparseSingleShot`'s unrecorded `nonNull` claim with the exact recorded `buffer`/`wire`/`application` TSV chain; specified `k+10` link restore in `C16` `FatalTargetIsolation`; aligned the network name across `C10`'s `experiment.json` example.
- The integrated checkout registers the application and buffer event payload classes with OMNeT++ and uses those types in the NED signal declarations. The event data and recorded expectations are unchanged.
- The [integration verification](../../doc/project/evidence/protocol/flexray/verification.md#extension-verification-on-inet-automotive) records 80 passing tests, 21 debug showcase runs and their analyzers, the release workload repeat, and the feature matrix. The shared wired control matched `tplx` in both modes with FlexRay enabled and disabled. This toolchain rejected its other two stored fingerprint ingredients, and the store contains no FlexRay scenario entries.
