# U14 — Acoustic ranging and underwater localization

> **Kind:** plan · **Status:** proposed · **Seal:** none · **Owns:** — · **Stands on:** [reviewed repository](https://github.com/mgonzalezlopezudc/inet/tree/6c188f9476b2d5c58122224dd3d6d5d175d6ba30) and existing U1–U6 programme

**Revision:** 21 · 2026-12-11. **Approval:** The maintainer requested implementation of Revision 21. See the [implementation progress](maritime-u7-u16.md#implementation-progress) for qualification and verification status. **Audience:** implementation agents and maintainers. **Human summary:** [summary](../summaries/u14-acoustic-ranging-localization-summary.md).

## 1. Objective and current behavior

Provide controlled simulation models for measuring and estimating the position of civilian oceanographic sensor nodes, with explicit distinction between truth and estimates.

**Observed repository anchors** (reviewed remote tree and evidence, not newly run tests):

- [doc/project/evidence/model/acoustic/environment-coordinates.md](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/doc/project/evidence/model/acoustic/environment-coordinates.md)
- [doc/project/evidence/model/acoustic/link-budget.md](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/doc/project/evidence/model/acoustic/link-budget.md)
- [doc/project/evidence/model/acoustic/imported-channel-runtime.md](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/doc/project/evidence/model/acoustic/imported-channel-runtime.md)
- [src/inet/linklayer/acoustic/AcousticInterface.ned](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/src/inet/linklayer/acoustic/AcousticInterface.ned)

**Dependencies:** U5 coordinate convention. The optional synthetic
packet exchange uses `SyntheticAcousticRangingExchange` with a
local Clock and directly connected whole-frame GenericRadio.

**Scope and non-goals:** The core replays pre-generated synthetic range
observations for a static civilian sensor, then estimates its position
and reports status, residual and test error. The optional packet exchange
provides one synthetic range observation from a static two-node lab
link. No operational submarine detection, tracking, interception, covert
ranging, real-world localization services or tactical optimization.

## 2. Source and compliance contract

No universal interoperable acoustic ranging protocol is assumed. The core takes distances in metres from a synthetic trace. Time-of-flight geometry and clock semantics apply only to a separately qualified packet-based investigation. [WHOI acoustic communications group](https://acomms.whoi.edu/) supplies background references. JANUS ranging applications require authoritative application mapping under U1; do not invent JANUS fields or claim compatibility. All models and examples are restricted to synthetic environmental sensor networks.

Normative obligations and research-policy choices must be identified separately in the C0 report. Where an original source, exact variant, external reference data, wire grammar, or actual component integration remains unqualified, the dependent production step is blocked; do not fill gaps by guessing. Source links are starting points, not proof of conformance.

## 3. Design and ownership

- C0 qualifies the configured offline synthetic laboratory trace, timestamp contract and replay consumer. No active radio timestamp or actual ranging path in core. Keep synthetic truth private to offline generation/evaluation; downstream consumer receives result, timestamp and validity.
- Core uses pre-generated static synthetic laboratory traces in U5 frame. Propagation-derived measurements, pressure conversion and clock models are deferred. Synthetic error is produced offline with recorded seed; no runtime draws. Units metres/seconds and finite bounds.
- Localization: start with fixed known reference points and a local estimate solver for a small synthetic test volume. Specify measurement count, independent reference geometry, known/unknown depth, error model and validity condition. Use an existing numerical library only if already supported or approved; otherwise a small local numerical routine with independent residual oracle, no new generic optimization framework. Reject underdetermined/degenerate geometry and nonfinite estimates; record residual and uncertainty only if estimator assumptions justify them. Do not present covariance as truth error or guarantee. Report estimate age and independent truth error in test/analysis only. No global peer tracking or deployment-specific localization.
- C3 first qualified timing in a test-local fixture. The approved follow-up
  implements a reusable synthetic endpoint. The solver continues to use
  its pre-generated input trace.

### Synthetic measurement and result contract

Core uses static civilian laboratory fixture and **synthetic observations only**, not a deployable ranging or positioning protocol. Use a pre-generated, immutable synthetic laboratory input trace only (offline fixture generator, no live ranging or runtime noise draw). CSV header `frameId,referenceId,timeNs,valueM,valid`; UTF-8, frame and ID configured exact strings, timeNs unsigned decimal exact ticks, valueM finite nonnegative decimal metres, valid 0/1. Unique (referenceId,timeNs), strictly increasing time per reference, common declared frame; malformed trace rejected before replay. The measurement provider alone may compare synthetic truth against its configured test references; downstream estimator sees only measurement records and declared reference metadata. Do not expose ground-truth mobility or peer positions through estimator/app API. Separate evaluation records truth error after result production. No packet-derived measurement claim. C1 offline trace generator and validation; deterministic zero-noise reference and separately seeded offline synthetic error. Replay only at declared times, no runtime RNG or repeated-reading redraw. No independent draws on repeated reading, no reading from Qtenv. Use fixed small test reference set and a separately qualified existing numerical routine; before implementation C0/C2 approval must establish concrete solver/library, supported geometry and independent fixture, not invent results. Result contract: frame ID, optional observation time (latest sample in the usable input set, absent if that set is empty), status {valid, insufficient, degenerate, inconsistent, invalid input, solver failure}, optional estimated position only for valid, residual in metres if computed, uncertainty absent unless independently justified. Reject mixed frames, duplicate `(referenceId,timeNs)` keys, future timestamps in the evaluated observation set, and NaN. Rows at different timestamps update the same reference. Exclude stale or explicitly invalid records from the available set and withhold a stale estimate. Ground-truth comparison is test/analysis only. Synthetic tests include no observations, too few distinct references, repeated/degenerate geometry, inconsistent records, valid static fixture and deterministic replay; expected statuses are exact, numerical position tolerance set against independent lab fixture before production. No operational acoustic exchange, moving-target tracking, real-world ranging or deployment claims. The separately approved C3 endpoint follow-up has its own acceptance contract below.

### Result qualification boundary

The only production scope is static synthetic laboratory measurements and result reporting. C0 fixes observation age bound and numerical library/reference fixture before C2 approval; do not implement a new operational positioning algorithm or a real acoustic ranging protocol. Classification precedence: invalid input (malformed record, mixed frame, duplicate `(referenceId,timeNs)` key or future observation in the evaluated set), insufficient (fewer valid distinct configured reference observations than the qualified solver requires), degenerate (solver explicitly reports unsupported geometry or rank), solver failure (other solver error or a nonfinite candidate or residual), inconsistent (finite result with a residual above the preregistered tolerance), and valid when all checks pass. Numerical threshold and geometry validity are solver-dependent and remain an explicit C2 gate, not guessed constants. Report residual as fit quality, not uncertainty; no covariance/confidence claim. Missing, stale or invalid observations do not expose a prior estimate as current. C1 tests trace validation, replay, no redraw; C2 tests status categories with independently prepared synthetic examples, not packet timing. C3 packet timing has a separate synthetic endpoint follow-up. No link to operational mobile tracking or deployable ranging.

For the static synthetic fixture, `valid=0` means unavailable: require valueM=0 as placeholder, never consume it as a measurement. Missing, invalid-marked and stale samples are excluded; if fewer valid distinct references remain, return insufficient. Malformed record or mixed frame yields invalid input. Apply all trace rows for a simulation tick before evaluating that tick. Select the newest record at or before evaluation time for each configured reference. Reorder same-tick rows from different references in a control and assert one identical result for the completed set. A newer `valid=0` row makes that reference unavailable until a newer valid row arrives. An old valid row cannot substitute for either an unavailable or a stale newest record. C0 fixes the positive age bound A. A newest sample at t is eligible at evaluation time T if 0<=T-t<=A. Evaluate initially, after each tick with observations and at the first tick beyond each usable sample’s age limit, even with no incoming row. In offline analysis merge these evaluation times with the trace. In a module schedule only the earliest pending expiry and recompute it after updates. Use checked tick arithmetic and omit expiries beyond the evaluation horizon. Apply same-tick replacements first and publish a single result per evaluation tick. The newest observation timestamp alone cannot establish validity for the whole set. Also test a valid sample at t1, unavailable at t2 before t1 would age out, and restored at t3. For the laboratory fixture, compute residual as the RMS of the distance errors over the usable set in metres. C0 qualifies the numerical solver and a tolerance that distinguishes the fixtures before C2 approval. No real ranging or operational navigation.

### Intended scenario

A synthetic laboratory tank contains a fixed environmental sensor and reference points with known coordinates. A measurement generator provides noisy range readings; an estimator produces a position estimate and marks ambiguous geometry invalid. A researcher compares estimate error against simulated truth without passing truth to the estimator.

```mermaid
flowchart LR
  T[Simulation truth] --> M[Synthetic measurement source]
  C[Clock and noise model] --> M
  M --> E[Local estimator]
  E --> A[Estimated position and validity]
  T -. evaluation only .-> V[Error analysis]
  A --> V
```

## Execution contract

Apply the [programme execution and integration contract](maritime-u7-u16.md#execution-and-integration-contract) to every commit, including approval, ownership, independent verification, feature isolation and repository rules. Package-specific gates below take precedence over generic examples. Proposed file paths and selectors must be confirmed at the actual checkout; no implementation approval is implied.

## 4. Commit series and verification

### U14-C0 — `plan: qualify civilian synthetic ranging measurements`

**Depends on:** none. **Change / ownership:** Trace offline trace replay and coordinate convention; write `doc/project/evidence/model/acoustic/ranging-measurement-design.md` with source, data contract, validity and independent fixtures.

**Verification and expected result:** Validate synthetic trace format, timestamp and replay; qualify numerical fixture and result-status contract. Use four labelled references in metres at (0,0,0), (4,0,0), (0,4,0), and (0,0,4) and independent synthetic truth (1,1,1). The corresponding exact distances are sqrt(3), sqrt(11), sqrt(11), sqrt(11). The selected 3D fixture requires four valid references. Dropping one gives insufficient. Four collinear references give degenerate. In the inconsistent control, keep the same tetrahedron and set the observations to (1,1,sqrt(11),sqrt(11)) m. The first two references are 4 m apart, so the sum of their predicted distances is at least 4 m and the sum of their signed errors is at least 2 m. Over four observations the RMS residual is therefore at least sqrt(0.5) m. C0 must qualify a finite solver result and a tolerance below that bound for this control and above the independent numerical error of the consistent control. No actual packet path.

**Review artifact and scope:** Investigation only.

### U14-C1 — `acoustic: expose qualified synthetic range observations`

**Depends on:** C0 approval. **Change / ownership:** Add small measurement source in approved civilian sensing application path; output typed range observation with timestamp, validity and units. Any fixed depth used as a solver constraint is configured separately. Depth observations would require a separately defined input contract. Keep truth private.

**Verification and expected result:** `tests/module/SyntheticAcousticRange_1.test`: zero-noise reference trace, biased pre-generated trace, repeatable offline generator seed, invalid input and missing observation, no redraw on inspection.

**Review artifact and scope:** Module/numerical check; no new wire protocol.

**Executed:** The `SyntheticAcousticRanging` feature supplies a native replay
source for the validated static laboratory trace. It emits one typed group
per nanosecond tick. CSV validation and XML export run offline. The
[replay evidence](../../doc/project/evidence/model/acoustic/ranging-measurement-design.md#native-trace-replay)
records the tested input and feature boundaries.

### U14-C2 — `sensing: estimate static sensor position from synthetic measurements`

**Depends on:** C1. **Change / ownership:** Add local estimator or offline analysis module with known fixed reference geometry, residual and validity; no dependency on simulator truth in estimator.

**Verification and expected result:** `tests/unit/SyntheticPositionEstimate_1.test`: independent fixture with unique exact solution, noisy case with prespecified residual bound, degenerate geometry rejection, invalid or aged readings, and t1/t2/t3 invalidation and restoration of a reference that is necessary for the supported geometry. With 1 ns ticks and A=10 ns, supply one of the four required references at tick 0 and the other three at tick 5. Check the exact fixture remains valid at tick 10 by a read-only query that adds no evaluation event and changes no expiry. With no further input, expect insufficient at tick 11, observation time 5 and no position. At tick 16 the usable set is empty and the observation time absent. In a second run replace the tick-0 reading at tick 11 and require one valid result at that tick with no transient insufficient result. Separately exercise a solver error and a nonfinite candidate to verify neither publishes a position.

**Review artifact and scope:** Numerical checks; no network protocol.

### U14-C3 — `plan: qualify optional cooperative civilian ranging exchange`

**Depends on:** C0. **Change / ownership:** If necessary for research, prepare separate commit plan for project-local two-way exchange, exact wire semantics, timestamps, deadlines, loss and reviewer protocol tests. Do not implement from this investigation alone.

**Verification and expected result:** Probe local actual packet delivery and timestamp availability; define independent control cases and explicitly exclude deployment/operational claims.

**Outcome:** The FAMA fixture verifies local arrival start and end
at the radio's upper-layer gate. The native clock control demonstrates
offset cancellation and the error caused by an uncorrected rate
difference.
[Packet timestamp evidence](../../doc/project/evidence/model/acoustic/ranging-measurement-design.md#packet-timestamp-investigation).

The test-local packet exchange captures actual radio event times
on the endpoint clocks and checks the responder turnaround in the
reply. The fixed path supplies the independent timing oracle.
The controls exercise a rate difference, missing and wrong-identity
replies, and the exclusive completion deadline in both event orders.
Reusable production packet handling and observation integration
require a separate design.
[Synthetic packet timing qualification](../../doc/project/evidence/model/acoustic/ranging-measurement-design.md#synthetic-packet-timing-qualification).

The follow-up clock, delayed handoff and exchange-state trials
passed in debug and release. A separate static design now specifies
the candidate wire record, radio and clock ownership, lifecycle
tests and typed handoff. The next acceptance point is a small
native fixture for that record and real endpoint stop and crash,
including clock changes during the responder wait. Before coupling
DBR, qualify the mapped frame and carry the oldest contributing
sample or an explicit exclusive validity tick through the estimator.
[Reusable exchange research and acceptance vectors](../../doc/project/evidence/model/acoustic/ranging-measurement-design.md#reusable-exchange-research).

### U14-C3 follow-up — reusable synthetic packet exchange

The `SyntheticAcousticRangingExchange` feature adds a reusable
endpoint with a request trigger, the qualified 22-byte laboratory
record and the typed observation signal. The endpoint correlates its
actual request transmit end and reply receive start, checks the
complete reply and uses independently configured rates. Its pending
request and responder wait follow the endpoint lifecycle.

The native fixture exercises the radio path, both reply/deadline event
orders, clock steps, and stop or crash followed by restart. It checks
wire bytes independently of the endpoint encoder.
[Native acceptance cases](../../tests/module/synthetic-ranging-endpoint.md) ·
[Model and observation contract](../../doc/project/evidence/model/acoustic/ranging-measurement-design.md#synthetic-endpoint-contract).

The offline DBR handoff captures four reference observations from
independent native exchanges. The solver activates each observation
at delivery and computes freshness from request transmit end. An
unavailable observation from a failed exchange withdraws the estimate
at delivery. Native DBR checks expiry and withdrawal from the generated
depth traces. [Native ranging solver handoff](../../tests/protocol/underwaterrouting/dbr-estimate-replay.md#native-ranging-solver-handoff).

The staggered control waits for the last of four native deliveries to
publish its first estimate. It then withdraws on an origin-reference
timeout and recovers after responder restart. Native DBR rejects
offers without a valid depth, discards a pending record on withdrawal,
and forwards the post-recovery record once.

### U14-C4 — `sensing: demonstrate synthetic position error in a tank fixture`

**Depends on:** C2. **Change / ownership:** Add synthetic tank or environmental sensor showcase comparing perfect and noisy estimate inputs, without operational routing integration.

**Verification and expected result:** Report validity, error distribution and residual; compare zero-noise and nonzero-noise runs with fixed seeds; no claim of field accuracy.

**Review artifact and scope:** No protocol change; docs and analysis.

**Executed:** The offline tank comparison reports position error and
RMS fit residual at each replay tick using 32 fixed seeds and an
exact control. It verifies expiry at 16 ns. [Results and reproduction](../../doc/project/evidence/model/acoustic/ranging-measurement-design.md#seeded-tank-comparison).

## 5. Acceptance and closeout

Local synthetic measurements produce a valid estimate only in supported geometry; invalid geometry and missing measurements are explicit. Ground truth is not accessible to consuming algorithms except in labeled ideal baseline or evaluation. No real-world positioning accuracy claim.

**Coverage limits / blockers:** Static synthetic civilian sensor research.
  The optional cooperative exchange uses fixed known clock rates and
  stationary reciprocal propagation. The native estimator-to-DBR
  handoff uses offline capture and replay in the fixed laboratory geometry.

Before approval, review each commit against the design review map and PLR-GROUNDED/SCOPE/DESIGN/VERIFICATION. C0 results must be incorporated into this plan, not held only in chat. Mark core/optional gates completed, blocked or deferred; link actual test and source evidence. Do not declare the entire package complete merely because one scenario runs.
