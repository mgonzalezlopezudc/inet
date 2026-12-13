# U7 — Acoustic modem profiles and calibration

> **Kind:** plan · **Status:** proposed · **Seal:** none · **Owns:** — · **Stands on:** [reviewed repository](https://github.com/mgonzalezlopezudc/inet/tree/6c188f9476b2d5c58122224dd3d6d5d175d6ba30) and existing U1–U6 programme

**Revision:** 21 · 2026-12-11. **Approval:** The maintainer requested implementation of Revision 21. See the [implementation progress](maritime-u7-u16.md#implementation-progress) for qualification and verification status. **Audience:** implementation agents and maintainers. **Human summary:** [summary](../summaries/u7-acoustic-modem-calibration-summary.md).

## 1. Objective and current behavior

Enable reproducible, provenance-backed packet-level modelling of civilian oceanographic modems, with a precise boundary between documented device parameters, synthetic PER and empirically calibrated PER.

**Observed repository anchors** (reviewed remote tree and evidence, not newly run tests):

- [src/inet/physicallayer/wireless/acousticper/AcousticPerProfile.h](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/src/inet/physicallayer/wireless/acousticper/AcousticPerProfile.h)
- [src/inet/physicallayer/wireless/acousticper/AcousticPerReceiver.h](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/src/inet/physicallayer/wireless/acousticper/AcousticPerReceiver.h)
- [doc/project/evidence/model/acoustic/per-receiver.md](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/doc/project/evidence/model/acoustic/per-receiver.md)
- [doc/project/evidence/model/janus/per-results.md](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/doc/project/evidence/model/janus/per-results.md)
- [examples/acousticenergy/README.md](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/examples/acousticenergy/README.md)

**Dependencies:** U2 core; empirical U2-C4b gate remains. Independent of U8–U16.

**Scope and non-goals:** Core: offline descriptor of one publicly documented modem mode, exact aggregate packet timing and service-unit size. Runtime timing, synthetic electrical accounting and empirical PER are independent optional milestones. Optional: multiple modes, packet-length table axes, explicit turnaround and sleep/detect state. No guessed proprietary frame coding, waveform simulator, vendor endorsement or extrapolation of BER into PER without a justified error model.

## 2. Source and compliance contract

[WHOI Micromodem documentation](https://acomms.whoi.edu/micro-modem/) (candidate device documentation, not PER evidence); [WHOI Micromodem-2 paper](https://acomms.whoi.edu/wp-content/uploads/sites/20/2014/08/Micromodem2_2010.pdf) (identify hardware/firmware and mode). For JANUS use the existing U1 edition gate, not inferred commercial compatibility. U2 defines the reference-domain power convention. No universal acoustic modem packet standard is assumed.

Normative obligations and research-policy choices must be identified separately in the C0 report. Where an original source, exact variant, external reference data, wire grammar, or actual component integration remains unqualified, the dependent production step is blocked; do not fill gaps by guessing. Source links are starting points, not proof of conformance.

## 3. Design and ownership

- Preserve the existing strict `AcousticPerProfile` metadata and v1/v2 readers; introduce a versioned additional profile/table representation only when at least two measured lengths or modes require it. A mode identifies band, modulation/coding, payload and frame bits, phase times, receive statistic and calibration domain. Select the profile at TX; copy its immutable identity into the transmission. Receiver checks exact supported identity and packet domain before attempt; a mismatched packet remains ineligible, not a random failure.
- Keep table lookup and outcome ownership with `AcousticPerReceiver` / paired medium. Interpolate only inside qualified SNIR intervals in dB; for additional length axes require explicit supported grid and evidence for any interpolation. Otherwise use exact length keys. Count out-of-domain predictions; do not silently reuse a different mode. Retain one committed draw per eligible complete reception, 0/1 deterministic, no random draw from inspection or early query. Preserve `ErrorRateInd` consistency.
- C0 records source-qualified reference acoustic/electrical quantities and source level at 1 m, frequency/bandwidth, hydrophone transfer, sensitivity and noise integration. Do not equate dB re 1 µPa with dBm; use the existing equivalent-power conversion explicitly or retain a separate documented reference domain. Metadata includes source URL, license, raw SHA-256, processing script version, mode, condition, attempted and failed counts (including unsuccessful attempts), estimator statistic/window and uncertainty. Store raw datasets only if licensed. Distinguish PER conditional on attempt from total delivery probability; successful packet logs alone cannot qualify.
- Reuse existing radio energy consumer and storage model. State powers are electrical watts, not radiated acoustic watts. If turnaround cannot be represented by existing radio switching times, require a scoped radio composition probe before any new state. Optional wake detection needs an explicit detection contract, not fabricated successful packets. No default changes to existing generic/JANUS radio.

### Initial mode, calibration and production contracts

Select WHOI Micromodem-2 FSK Rate 0 as the first **documented timing reference**, not a calibrated modem emulator. The [manufacturer timing table](https://acomms.whoi.edu/micro-modem/installation-testing-troubleshooting/) lists one 32-byte frame, 4 kHz band, 3.9 s packet and 5 s signal including CI; the advertised 80 bps is not a formula for complete airtime. The [hardware configuration notes](https://acomms.whoi.edu/micro-modem/) describe the legacy measurement setup, including DSP 201005d or newer with firmware 25949 or older, coprocessor, power amplifier and multichannel analog board. Record their documented applicability before attributing a measurement to a particular device configuration. Record center frequency as scenario configuration until a matching transducer and band are sourced; no undocumented waveform or phase split. Model a 32-byte modem service unit, not 32 bytes of IP payload plus free overhead. For optional C1a use an isolated packet generator carrying exactly 256 logical service bits with a documented abstract total duration of 3.9 s (CI disabled); the 5 s signal with CI is provenance only, not a C1 implementation case. Qualify how the transmitter represents total duration without inventing phase timing; if existing radio cannot represent it, restrict first commit to offline profile and timing fixture and obtain approval for a small timing adapter. No new profile schema for a single exact length. Reject other lengths before transmission; segmentation and multi-mode adaptation are deferred, not implied.

`AcousticPerProfile` currently stores exact identity, band, payload/frame bits and timing; `AcousticPerReceiver::computeIsReceptionPossible` checks eligibility; paired `AcousticPerMedium` alone calls private `commitDecision` at the reception boundary. C2 must retain that path. Select exact profile by mode/length; immutable transmission identity, no fallback across modes. Keep existing endpoint clamping with counter; add separate in-domain/out-of-domain aggregates and label extrapolation unvalidated. The calibration denominator is the set of compatible, in-domain whole-frame receptions eligible for a decision at frame end. Include every decoded or failed frame in that set, excluding undetected, incompatible, rejected-before-attempt and canceled-before-frame-end events. Require measurement evidence that separates those classes and supplies the declared statistic for every included trial. If the source conflates them, C2 remains blocked. Acquisition and cancellation metrics remain separate from this curve. Source level, hydrophone transfer and noise must use U2's equivalent-power reference or a separately qualified conversion, not raw dB addition across acoustic and electrical domains.

Use three distinct acceptance levels: documented parameter reproduction, stochastic sampling, empirical prediction. For energy choose synthetic powers Ptx=8 W, Prx=0.5 W, Pidle=0.1 W for a 3.9 s TX, 2 s RX, 4.1 s idle ten-second fixture: 32.61 J; these are **not WHOI calibrated power**. Record hardware-specific supply and state measurements before claiming device energy. For empirical holdout, pre-register bins, independent trial sets, sample count and tolerance from measurement uncertainty before fitting; no empirical release if unavailable. Synthetic 10,000 attempts per probability use inclusive exact binomial quantiles at tail probability .01/6 per tail (Bonferroni family alpha .01 across three cases); record one RNG stream per radio and no reruns. Distinguish zero/one endpoint draws, repeated queries, malformed digest, mismatched frame length and half-duplex ineligibility. Preserve legacy v1/v2 metadata and test U2/JANUS unchanged.

**Release:** C1 documented timing only; C1b synthetic energy accounting independent of empirical power; C2 empirical blocked on matched failed-and-successful attempts; C3 optional hardware-state timing blocked on sourced transitions; C4 publishes only completed levels. C0 verifies the named existing paths and manufacturer evidence, not chooses a different modem silently.

### Timing and metadata implementation boundary

For C1 first publish a documented mode descriptor and offline duration check; do not require a change to the generic transmitter to release that descriptor. A production timing profile is an optional C1a: probe the existing `GenericRadio` transmitter duration computation and compare the actual TX begin/end for an isolated 256-bit modem service unit. For the proposed fixed total duration 3.9 s, the logical service bits are not an on-air bit count. No fabricated preamble/header subdivision. If the existing radio cannot represent this total without fake bytes, C1a must obtain approval for a narrowly scoped transmitter duration hook (look at the existing JANUS transmitter factory hook). Keep the 5 s CI mode out of this release; it would need an aggregate occupancy mode distinct from the 3.9 s mode. U10 control/data framing cannot use this single fixed-length mode without a separately qualified service mapping.

Descriptor v1: UTF-8 JSON object with `version:1`, `modeId` nonempty unique string, `serviceBits:256`, `bandwidthHz:4000`, `packetDurationSeconds:"3.9"`, `ciIncluded:false`, `sourceUrl`, `sourceRevisionOrRetrievedDate` (include exact table title/row and hardware/firmware applicability), `sourceSha256` (64 lowercase hex for actual retained source artifact), `licenceOrAccessTerms`. No center frequency, electrical powers or calibration parameters invented. Reject missing, duplicate or unknown keys, nonfinite numbers and duration not representable by chosen ticks. For the selected descriptor require serviceBits=256, bandwidthHz=4000, ciIncluded=false and duration 3.9 s. Reject a duplicate duration key even when both values agree. A measured PER binding uses unchanged v1/v2 metadata and a separate `calibration-manifest-v1` JSON object with integer `schemaVersion=1`, `profileId`, `metadataSha256`, `tableSha256`, `rawSha256`, `processingRevision`, `sourceUrl`, `licence`, `conditioning:"conditional-on-attempt"` (the existing profile label), `trialPopulation:"eligible-whole-frame-completion"`, `statistic:"min"` or `"mean"`, `window:"whole-frame"`, `channelDomain`, and `trainingBins` with records `{lowerDb,upperDb,snirDb,attempts,failures}`. Require at least two records as the existing `AcousticPerTable` does. Each finite range has lowerDb<upperDb, consecutive ranges must share a boundary, and snirDb must lie in its bin and increase strictly. The existing table interpolates between every adjacent knot, so require evidence supporting interpolation over that interval before accepting a table. Refuse an internal gap instead of silently bridging it. Use [lowerDb,upperDb) except that the final bin includes its upper edge. Require integer 0<=failures<=attempts and attempts>0. The offline checker verifies the qualified raw input, metadata and table digests. Runtime verifies the shipped metadata and table against their manifest hashes before attachment. The raw artifact and the independent holdout belong to the qualification evidence. No unsupported length extrapolation. Map manifest `window:"whole-frame"` to the existing profile's `window="whole"` and match `statistic` exactly. C2 can attach an empirical table only if the qualified experiment also matches the existing `channel="stationary-awgn"` domain. Reject a multipath, motion or other nonmatching dataset rather than relabelling it to pass the [profile reader](../../src/inet/physicallayer/wireless/acousticper/AcousticPerProfile.cc#L49). Supporting another domain requires a separately approved schema and model. Keep training and holdout provenance separate and preregister uncertainty and tolerance before empirical acceptance.

C2 initial calibration policy: direct empirical estimates only, no fitting/smoothing. Each training bin has a single declared SNIR coordinate and integer attempts/failures; PER = failures/attempts, one row per training bin in strictly increasing order. Preregister bin boundaries, knot coordinates and statistic. The offline checker regenerates the ordered `snir_db,per` rows from those coordinates and qualified counts. Require each CSV coordinate to equal the manifest `snirDb` after finite binary64 conversion and each probability to agree within absolute tolerance 1e-12. Reject missing or extra rows and mismatches even with matching digests. A separate holdout file and digest never contributes to training; preregister binwise acceptance intervals/tolerance using uncertainty and independent attempts before evaluating holdout. Test 90/100=0.9 and 10/100=0.1 in increasing-SNIR bins, single-bin refusal, a shared bin edge assigned only to the higher bin, and refusal of both overlapping and noncontiguous bins. For bins [-5,5) and [5,15] dB with knots 0 and 10 dB and probabilities 0.9 and 0.1, query `AcousticPerTable::lookup` with linear SNIR 1, sqrt(10) and 10. Expect 0.9, 0.5 and 0.1 within 1e-12, all unclamped. Change only the second CSV coordinate to 9 dB and recompute the table digest. The checker must reject this still-increasing, in-bin shift. Separately reject an altered 0.2 probability and duplicate identity or digest keys. These synthetic checks qualify the checker. Existing linear dB interpolation between qualified knots is a model approximation. Treat queries below the first knot or above the last knot as clamped and outside the validated interpolation span, even if an outer training bin extends farther. Record source table revision/date, exact row and retrieval hash in C1 evidence. If source evidence is unavailable, block only corresponding claim.

For synthetic electrical accounting choose mutually exclusive TX/RX/idle phases, no switching overhead in C1b; integrate per state over actual intervals and include switching only in C3 if measured. Communication state power not added to itself or acoustic radiated power. Tests: 3.9 s TX, 2 s RX, 4.1 s idle, 32.61 J; change only idle to 0 W ->32.2 J. Check energy integration over [0,10] with no duplicate contributions at transitions. Real hardware power remains blocked.

### Intended scenario

A marine sensor sends a synthetic 1000-bit frame at 1 kbps with a 0.1 s preamble. Airtime is 1.1 s. If TX draws 5 W (illustrative, not a WHOI figure), TX energy is 5.5 J. Compare threshold and calibrated decisions only if both use the same frame and channel domain.

```mermaid
flowchart LR
  P[Device documentation] --> M[Mode and energy profile]
  T[Independent trial data] --> Q[Qualified PER table]
  M --> TX[Acoustic transmitter]
  TX --> CH[Acoustic channel]
  CH --> RX[PER receiver]
  Q --> RX
  RX --> S[Delivery and energy statistics]
```

## Execution contract

Apply the [programme execution and integration contract](maritime-u7-u16.md#execution-and-integration-contract) to every commit, including approval, ownership, independent verification, feature isolation and repository rules. Package-specific gates below take precedence over generic examples. Proposed file paths and selectors must be confirmed at the actual checkout; no implementation approval is implied.

## 4. Commit series and verification

### U7-C0 — `plan: qualify one acoustic modem mode`

**Depends on:** none. **Change / ownership:** Inspect actual radio profile parser, energy consumer and transmitter/receiver timing; qualify the selected FSK Rate 0 timing reference and license-qualified source. Write `doc/project/evidence/model/acoustic/modem-profile-qualification.md` with field-by-field source mapping and explicit missing evidence.

**Verification and expected result:** Offline independent arithmetic: 256 logical service bits with total documented 3.9 s occupancy; 1.1 s generic synthetic control; compare to source-specified device timing separately. Reject a dataset with only decoded successes. Gate empirical C2 on qualified trial population; gate C3 on existing switching API probe.

**Review artifact and scope:** No protocol change; source qualification and numerical unit checks.

### U7-C1 — `acoustic: add documented modem timing descriptor`

**Depends on:** C0 timing-source qualification only. **Change / ownership:** Add the documented mode descriptor and offline checker described above under `examples/acousticmodems/` (proposed), independent of PHY/energy. Verify the manufacturer 32-byte/3.9 s/4 kHz figures, digest, invalid descriptor and unsupported lengths using `test_modem_profile.py`; no production protocol behavior or reviewer protocol test yet. Document the descriptor as a timing reference, not a modem emulator.

### U7-C1a — `acoustic: qualify and expose fixed modem service duration`

**Depends on:** C1 and approved production timing probe. Optional. Use existing radio if the actual TX interval matches; if not, approve the smallest transmitter hook before changing it. `tests/module/AcousticModemTiming_1.test`: one 256-bit service unit, measured TX duration exactly 3.9 s, unsupported 248/264-bit units refused before signal creation, legacy radio duration unchanged. For the proposed production timing behavior, add `tests/protocol/acoustic/AcousticModemTiming.test` and `modem-timing.md` in the same commit, recording on-air begin/end and delivery at the configured propagation delay. No PER calibration.

**Executed:** The fixed service uses a scoped aggregate-duration
transmitter and a packet-level radio that passes through exactly 256
bits. The protocol fixture checks refusal, elapsed time, the transmitted
length, the single data interval, and the unfiltered legacy radio. Both
cases pass in debug and release.
[Fixed service evidence](../../doc/project/evidence/model/acoustic/modem-profile-qualification.md#fixed-service-duration-in-the-radio).

### U7-C1b — `power: verify synthetic modem state energy accounting`

**Depends on:** C0 energy-consumer probe; independent of C1a and empirical power. Reuse existing radio energy consumer with synthetic exclusive-state configuration. `tests/module/AcousticModemEnergyProfile_1.test`: the 10 s numerical fixture above, plus zero idle power control and state boundary accounting. No protocol change; record limitations in model evidence.

### U7-C2 — `acoustic: bind calibrated error table to exact modem mode`

**Depends on:** C0 calibration approval and C1, plus either accepted C1a or independently qualified production timing matching the mode exactly. **Change / ownership:** Add offline conversion, hash-bound manifest/table, fixture and parser validation in acousticper; reuse existing table if single length, otherwise separate supported exact profiles.

**Verification and expected result:** `AcousticModemCalibration_1.test` unit: knots, interpolation, mismatched digest/profile, out-of-range. `AcousticModemPer_1.test` module: early query fails, repeated query same draw, half-duplex ineligible, zero and one outcomes. The offline population fixture has two completed eligible frames (one success, one failure), one canceled attempt and one undetected offer. Only the two completions enter PER, yielding 1/2. This tests population selection separately from the two-bin table requirement. In a synthetic v2 receiver test keep profile ID, length, band and total time fixed. Use 1 ns ticks and preamble/header/data durations of 200000000/0/900000000 ticks in the matching profile. Shift one tick from data to preamble in the transmission alone. The [eligibility check](../../src/inet/physicallayer/wireless/acousticper/AcousticPerReceiver.cc#L59) must refuse it before commitment with no RNG draw. With the original phases, an isolated eligible frame and intermediate PER, expect one committed draw. These phase values are synthetic and do not describe the WHOI mode. Reject a dataset that cannot separate those events, a manifest whose statistic differs from the profile, and a matched-hash field dataset outside the stationary AWGN domain. For stochastic sampling n=10000 at each synthetic p=.1,.5,.9, exact binomial family alpha .01; independent measured holdout with prespecified tolerance/CI.

**Review artifact and scope:** PHY validation, not device interoperability; if JANUS changes, add JanusCalibratedReception.test and reviewer janus-calibrated-reception.md.

Preserve `AcousticPerReceiver::computeIsReceptionPossible` and `AcousticPerMedium` private commit path; count 10,000 independent eligible completed attempts per probability, not offered packets; check that the failure counts fall in the inclusive ranges [913,1089], [4853,5147] and [8911,9087] for p=.1,.5,.9 respectively, and verify no extra RNG on queries. The documented aggregate airtime of C1/C1a does not supply on-air frame bits, phase segmentation, sensitivity convention or receive statistic. C2 needs independently qualified values matching the actual production profile for the selected empirical mode. If any are unavailable, release the timing descriptor separately and keep empirical application blocked.

### U7-C3 — `acoustic: model documented modem switching and sleep timing`

**Depends on:** C0 switching approval; C1. **Change / ownership:** Configure existing radio transition timing and energy states; only add a modem-local controller if proven missing. Optional mode selection at idle only with validated matching receivers.

**Verification and expected result:** `AcousticModemTurnaround_1.test`: boundary just before/at transition complete, no RX while switching, canceled transition on stop, energy trace, unsupported mode refusal.

**Review artifact and scope:** Module/energy test; if new link control frames are required, stop and revise protocol plan.

### U7-C4 — `acoustic: publish modem calibration comparison`

**Depends on:** C1; C2/C3 only if completed. **Change / ownership:** Add user guide and offline timing comparison; add `showcases/acousticmodems/` runtime sweep only after C1a or other qualified production profile; show threshold vs synthetic vs calibrated only when available, same offered load and packet domain.

**Verification and expected result:** Offline timing check for core; if runtime available, seeded attempt/delivery counts, CIs and joules per delivered payload bit only when energy model enabled; holdout separate from fitted data. Feature-only build and no changes to legacy examples.

**Review artifact and scope:** No protocol change; validation/showcase.

**Executed:** The runtime showcase ran 64 seeds per noise range with
one 256-bit service unit per run. Debug and release agreed with an
independent link-budget check for all 192 trials and produced identical
summary figures. The reduced-feature release build reproduced the same
summary. The comparison uses the synthetic threshold receiver.
[Runtime sweep](../../showcases/acousticmodems/README.md).

## 5. Acceptance and closeout

A documented timing descriptor reproduces sourced timing; actual radio timing and electrical energy are separate optional releases; empirical label appears only for matching, independently evaluated data. Incorrect profile/length never yields an accepted trial. A simulation inspection cannot affect random outcome. Existing acoustic/JANUS tests stay green.

**Coverage limits / blockers:** No empirical data is guaranteed to be obtainable. If none qualifies, ship documented timing and optionally synthetic energy only and retain the synthetic receiver label. Full waveform/demodulator fidelity is not claimed.

Before approval, review each commit against the design review map and PLR-GROUNDED/SCOPE/DESIGN/VERIFICATION. C0 results must be incorporated into this plan, not held only in chat. Mark core/optional gates completed, blocked or deferred; link actual test and source evidence. Do not declare the entire package complete merely because one scenario runs.
