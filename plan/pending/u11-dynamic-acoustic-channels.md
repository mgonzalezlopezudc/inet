# U11 — Dynamic acoustic channel replay

> **Kind:** plan · **Status:** proposed · **Seal:** none · **Owns:** — · **Stands on:** [reviewed repository](https://github.com/mgonzalezlopezudc/inet/tree/6c188f9476b2d5c58122224dd3d6d5d175d6ba30) and existing U1–U6 programme

**Revision:** 21 · 2026-12-11. **Approval:** The maintainer requested implementation of Revision 21. See the [implementation progress](maritime-u7-u16.md#implementation-progress) for qualification and verification status. **Audience:** implementation agents and maintainers. **Human summary:** [summary](../summaries/u11-dynamic-acoustic-channels-summary.md).

## 1. Objective and current behavior

Extend fixed-endpoint acoustic channel replay to validated mobile trajectory datasets and qualified packet-level time variation for oceanographic scenarios.

**Observed repository anchors** (reviewed remote tree and evidence, not newly run tests):

- [src/inet/physicallayer/wireless/acousticimport/AcousticChannelData.h](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/src/inet/physicallayer/wireless/acousticimport/AcousticChannelData.h)
- [doc/project/evidence/model/acoustic/imported-channel-runtime.md](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/doc/project/evidence/model/acoustic/imported-channel-runtime.md)
- [doc/project/evidence/model/acoustic/channel-dataset-v1.md](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/doc/project/evidence/model/acoustic/channel-dataset-v1.md)
- [doc/project/evidence/model/acoustic/measured-channel-diagnostic.md](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/doc/project/evidence/model/acoustic/measured-channel-diagnostic.md)
- [doc/project/evidence/model/acoustic/environment-results.md](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/doc/project/evidence/model/acoustic/environment-results.md)

**Dependencies:** U3 fixed replay, U5 prepared mobility; U7 only for calibrated extension.

**Scope and non-goals:** Core: offline trajectory-associated channel dataset v2, immutable time-indexed effective delay/gain replay and position consistency. Optional: bounded temporal interpolation and empirical multipath/Doppler-conditioned PER after separate evidence. Do not simulate coherent multipath or full waveform in INET, and do not infer absolute channel gain from normalized measured responses. Civilian environmental monitoring and survey trajectories.

## 2. Source and compliance contract

[Bellhop Acoustics Toolbox](https://github.com/oalib-acoustics/Acoustics-Toolbox) (existing qualified revision in U3); [Watermark channel benchmark](https://www.ffi.no/en/research/projects/watermark) (candidate, existing U3 diagnostic evidence controls scope); [WOSS](https://woss.dei.unipd.it/) optional offline external tool. No standard requires a particular packet-level acoustic channel abstraction; preserve U3 conventions and independently qualify physical claims.

Normative obligations and research-policy choices must be identified separately in the C0 report. Where an original source, exact variant, external reference data, wire grammar, or actual component integration remains unqualified, the dependent production step is blocked; do not fill gaps by guessing. Source links are starting points, not proof of conformance.

## 3. Design and ownership

- Existing `AcousticChannelData::Dataset` owns directed links and fixed endpoints; lookup takes transmission and receiver mobility. Keep v1 reader and stationary policy exactly. v2 stores a single declared local coordinate frame, tick scale, endpoint trajectory identifiers and digests, supported departure interval, band, max delay and max packet duration, directed samples with time, effective delay and linear power gain. Position/trace association must identify both endpoints, not nearest ambiguous module names. Offline tool joins prepared U5 tracks and independently computed source data; reject missing link snapshots, reversed/duplicate times, missing bands, NaN and negative gain. Time samples and interpolated positions use explicit rounding; no runtime network dependency.
- C0 trace `ImportedAcousticPropagation`, `ImportedAcousticPathLoss`, dimensional model and retention/cache. Runtime binds each endpoint to one supported replay mobility; validate trajectory samples against actual supported interpolation including segment interior or compare at every departure with explicit tolerance. Do not claim arbitrary dynamic mobility support: reject unqualified mobility type/configuration. Select one immutable snapshot per directed departure; pass through existing approved propagation/path loss APIs, no global registry. Preserve the selected sample until the medium purges the transmission and its associated receptions from the interference cache. A later reception lookup must remain valid after sender-side packet handoff. Effective delay shifts both arrival endpoints equally; preserve airtime and do not impose artificial FIFO arrival order. Snapshot time identifies departure geometry. Keep the bound radio set fixed from initialization through replay and cache teardown, as in v1. Runtime radio deletion and rebinding are outside this profile. Guard all time-domain and cache additions and disable distance pruning as in v1. Keep finite in-band noise and explicit zero gain.
- v2 core uses zero-order hold with explicit maximum age and no extrapolation; Measure the transmitter and receiver displacement from their reference snapshot positions to their departure positions in C0's replay fixture. `positionToleranceM` checks actual mobility against the declared trajectory at departure. The maximum-age setting bounds sample age in time. Record observed displacement alongside both tolerances, since neither establishes attenuation accuracy for intervening motion. Optional temporal interpolation linear in nonnegative power and effective delay, only between qualified neighboring samples, no extrapolation; quantize delay to SimTime once with specified tie rule. Recheck arrival reordering, bound maximum delay and avoid interpolation across discontinuity/shadow boundaries unless justified. Record sample quality and maximum valid spacing. Do not change ten-cell frequency averaging unless separate spectral error study requires it.
- For multipath/doppler, store diagnostic features only after definition (RMS delay spread, Doppler statistic and estimation window). Do not convert delay spread into arbitrary loss or change packet duration. U7 calibration must match these dimensions before using them to decide PER; separate receiver/profile version and validation series. Coherent waveform replay, exact Doppler shift and spatial interpolation outside known trajectories are out of scope. Use Bellhop/WOSS offline with license-qualified scripts and explicit environment inputs; no mandatory external runtime dependencies.

### V2 replay schema and temporal contract

C1 uses the [v1 manifest](../../examples/acousticchannels/data/synthetic-direct-path/manifest.json) as the base for a separate v2 schema. Set the integer `schemaVersion` to 2 and retain v1 field names, types and conventions except as specified here. Require U5-normalized local Cartesian coordinates, retain `coordinateFrame.frameId` and record transform provenance in `sources`. Require `simulationTimeScaleExponent=-9` in the manifest and the simulation for this profile. Use `validTimeS` for the half-open departure interval, `frequencyRangeHz` and `referenceFrequencyHz` for the band and reference, and `maxDelayS` for the delay cap. Add required `maxPacketDurationSeconds` and `maxSnapshotAgeSeconds` as positive exact decimal strings representable at the declared scale. Replace each `{id,positionM}` in `endpoints` with `{id,relativeTrackPath,sha256}` for the matching prepared U5 BonnMotion output. The path names a single-line 3D `.trace` file containing time/x/y/z quadruples; the digest covers the exact bytes that the runtime reads. Use `is3D=true`, `nodeId=0` and the bound trace path. Its explicit knots bracket the whole departure interval in the common frame. Require a final knot at or after the interval end, including an explicit repeated position for a stationary endpoint. BonnMotion parses timestamps through binary64 before converting them to `SimTime`. Qualify that every exact decimal knot produces the same tick through that production path and reject any altered or collapsed tick before v2 playback starts. Include this check in the offline validator. Both validators require one complete nonempty line of finite time/x/y/z quadruples, starting at tick zero with strictly increasing times and no trailing tokens. Apply the [U5 speed and tick preflight](../../examples/mobility/maritime/scripts/prepare_underwater_track.py#L126) including the maximum-speed bound. Validate every bound trace before the first [BonnMotion local initialization](../../src/inet/mobility/single/BonnMotionMobility.cc#L42) that reads it. `INITSTAGE_LOCAL` already opens the file through the simulation cache and computes maximum speed. A check at `INITSTAGE_SINGLE_MOBILITY` is too late. C0 must demonstrate a pre-read ordering independent of module declaration order. First probe an opt-in v2 mobility subclass whose local initialization validates the bounded manifest and tracks before calling the inherited initializer. Use the same variable-expanded filenames as playback, require immutable inputs for the run and forbid an earlier unvalidated cache reader for those files. If the ordering cannot be guaranteed, block C2a and revise the binding design. Keep generic BonnMotion and v1 behavior unchanged. C1 validates the normalized artifact rather than hashing the input CSV. C2a tests a wrong track line and swapped endpoint files even when their first positions match. Keep `links.csv` and its v1 header `tx_id,rx_id,time_s,frequency_hz,power_gain,delay_s,delay_spread_s`, ordering, exact delays and spreads, band coverage, [0,1] gain domain and zero-gain rules. Verify `linksSha256` and track digests offline and at runtime before enabling v2 replay. Reject unknown or duplicate manifest members in both readers. Each ordered pair of distinct bound radios requires a link because the medium computes arrivals before receiver filtering. Require one snapshot group at start per directed link, strictly increasing times and no extrapolation; every departure in interval must satisfy t-snapshotTime <= maxSnapshotAge. At load, for each consecutive sample check (nextTime - one tick) - currentTime <= maxSnapshotAge, and end-one tick minus lastTime <= maxSnapshotAge; require first sample exactly start and all samples in [start,end). Reject interior gaps, e.g. 0,8,10 with age bound 5 in [0,12). Document this schema in the separate mobile-channel design so v1 and v2 have explicit contracts. Reject unknown major, mixed frames, missing directed links, broken digest, excessive row count or file bytes before unbounded allocation; default configurable 64 MiB total input bytes, 1,000,000 frequency rows, 128 endpoints and 16,384 directed links; reject before allocating beyond caps; measure memory per row on a 100/1,000/10,000 group synthetic sweep; no lazy storage framework in core.

Reference geometry uses TX and RX **departure-time positions** from declared trajectories; offline solver computes effective delay and gain with that frozen geometry. Runtime binds each endpoint to the supported BonnMotion configuration. The propagation path checks both positions once per directed arrival at transmission registration, using the transmitter position captured by the transmission and the receiver position at departure. Compare both against independently evaluated U5 track positions within tolerance. C0 proves that this call runs at the actual departure and that the mobility reads have no GUI side effects. No arbitrary motion or receiver-at-arrival claim. Propagation shifts both ends by same delay; attenuation uses the same snapshot. A repeat lookup for hold-last may use the original departure time and bound identities only. For interpolation retain the computed value through interference purge. Never select by reception time. Preserve U3 pre-filter band/domain checks, cache horizon, disabled distance pruning, ten-cell averaging and explicit zero gain. No silent fallback to analytic channel outside domain. Optional interpolation only within adjacent explicitly qualified sample intervals, linear power/delay with nearest tick ties-to-even and bounds; no interpolation across declared discontinuity; core hold until next sample. Delay spread/Doppler remain diagnostic unless independent calibration matches and new receiver policy approved.

Fixture: snapshots at 0,5,10 s, delays .10,.12,.08 s, gains .0001,.00004,.00008 at reference frequency, domain [0,12), max age 5 s. In separate single-packet runs, departures at 4.999999999 and 5 s select the first and second snapshots respectively. The packet crossing 5 s retains the first snapshot throughout reception. In one real-radio run use departures at 9.98 and 10 s with .01 s airtime, so the first frame ends at 9.99 s before the second starts. The corresponding arrival intervals are [10.10,10.11) and [10.08,10.09) s. Verify reversed receive order and identity with a 10 ms gap between arrivals. C0 qualifies the zero-turnaround fixture and actual airtime. At 12 reject before filtering. With interpolation enabled only on [5,10], t=7.5 gives .10 s delay and .00006 power gain; v1 unchanged. Wrong track digest, wrong mobility, shifted position, missing reverse link, horizon overflow, zero gain and out-of-band each independently tested. Separate C2a reader/binding module tests from C2 actual propagation/reception. Core threshold only. **U7/U11 integration gate**: `AcousticPerMedium` owns committed reception decisions, imported medium owns dimensional replay. Probe whether existing PER medium can compose imported propagation/path loss/analog model without changing decision owner; verify one committed outcome at the eligible reception-end boundary, use a late interferer and verify immutable snapshot identity. A successful synthetic composition qualifies mechanics only. The existing U7 empirical profile requires `stationary-awgn`. A moving replay with varying gain/delay does not establish that calibration domain. A motion-conditioned empirical PER extension needs its own accepted schema and matched evidence. Keep C2 threshold replay independent. Watermark absolute power and timing remain blocked.

### Schema, lookup lifetime and production contract

In v2, `endpoints` entries use the v1 ID grammar and require unique IDs, a normalized relative track path with no absolute path or parent traversal, and a 64-character lowercase-hex SHA-256. The `delay_spread_s` field follows v1, including a blank value for an all-zero snapshot. Frequency rows grouped by directed pair and exact sample time; reject duplicates, reversed order, missing declared pair and data outside departure domain; no inferred reciprocal links. Optional C3 interpolation adds the `interpolationIntervals` manifest array of `{txId,rxId,leftTimeSeconds,rightTimeSeconds}` referencing consecutive existing snapshots, no duplicates, same frequency grid. Require both interval endpoints to have positive gain at the reference frequency. An all-zero snapshot carries only a scheduling placeholder delay, so refuse an interpolation interval that uses it. Keep manifest `timeSelection` at `hold-last` as the fallback. Require separate C3 runtime opt-in, qualify each listed interval independently. Use the original snapshot at an exact knot. Inside an enabled interval interpolate linear power and delay once per directed departure. Round the absolute interpolated delay in ticks to nearest, ties to even, using checked arithmetic that preserves exact half-tick comparisons. Leave delay spread unspecified for interpolated interior values. Stored knot or hold-last diagnostics retain their original meaning. With the opt-in disabled or outside listed intervals use hold-last. C1/C2 readers refuse the C3-only field until C3 adds its validation. For core hold, `AcousticChannelData::lookup` reference is stable in immutable dataset. For C3 interpolation this reference cannot refer to a temporary: propose a value snapshot owned by per-reception analog/arrival context, or a cache keyed by transmission identity plus bound RX identity with lifetime through reception and interference purge. C0/C3 must trace actual caller and cache removal; choose a concrete existing owner before approval; no new general cache until need proven. Propagation and attenuation consume exactly same snapshot, including selected delay and copied gain; never sample mobility twice at different simulation times. `ImportedAcousticPropagation::computeArrival` owns the departure geometry, duration and nominal band checks before filtering. The later path-loss and analog-model queries consume the retained snapshot or, for hold-last only, look up the same immutable dataset value using the bound endpoint identities and the original departure time. They never compare live mobility positions. Keep bound identities valid through the existing reception and interference purge lifetime. Test a receiver that moves beyond the position tolerance relative to its departure position before the first lazy reception-power query. The original departure geometry must pass validation, and late power must match the departure snapshot. Separately inject a wrong position at departure and verify refusal there. C4 diagnostic investigation only until a separate production signal change is approved.

The input-file cap is not a resident-memory bound: record parsed element counts and measured peak RSS in scalability evidence, not a claimed 64 MiB total allocation. Enforce actual transmission duration <= the dataset maximum D before constructing arrival or cache timestamps. At initialization require the radio medium's effective maximum transmission duration Dcache>=D. Compute latest arrival end as exclusive departure end minus one tick plus D plus max delay. Require that end to be below the rectangular dimensional time limit. Separately check that latest arrival end plus Dcache is representable, because RadioMedium adds Dcache when scheduling interference-cache retention. Use checked arithmetic and the effective medium value rather than assuming it equals D. Optional C3 must qualify a single immutable snapshot owner and lifetime before approval; C2 remains zero-order hold with stable references, no interpolation allocation.

### Intended scenario

An environmental survey vehicle passes a moored sensor. A prepared channel trace records gain and effective delay at several departure times. The packet simulator selects the applicable trace sample rather than pretending that a changing channel is a fixed-distance free-space link.

```mermaid
flowchart LR
  T[Prepared civilian survey tracks] --> P[Offline channel solver]
  E[Bathymetry and sound speed inputs] --> P
  P --> V[Validated v2 dataset]
  V --> S[Departure snapshot selection]
  S --> A[Arrival timing]
  S --> G[Power gain]
  A --> R[Packet receiver]
  G --> R
```

## Execution contract

Apply the [programme execution and integration contract](maritime-u7-u16.md#execution-and-integration-contract) to every commit, including approval, ownership, independent verification, feature isolation and repository rules. Package-specific gates below take precedence over generic examples. Proposed file paths and selectors must be confirmed at the actual checkout; no implementation approval is implied.

## 4. Commit series and verification

### U11-C0 — `plan: qualify moving endpoint channel replay contract`

**Depends on:** none. **Change / ownership:** Write `doc/project/evidence/model/acoustic/mobile-channel-design.md` with v2 schema, coordinate/time rules, offline geometry and actual receiver/cache path; review v1 invariants and test horizon.

**Verification and expected result:** Probe moving U5 tracks with known analytic distance and delay; independently establish valid departure and arrival endpoints and exact cache retention bounds.

**Review artifact and scope:** Investigation only.

### U11-C1 — `acoustic: prepare and validate mobile channel datasets`

**Depends on:** C0 schema approval. **Change / ownership:** Add versioned offline converter/validator under `examples/acousticchannels/scripts/`; fixture with two directed moving endpoints, declared trajectories and hashes. Preserve v1 scripts.

**Verification and expected result:** Python unit tests for exact times, digest mismatch, missing link/band, invalid sample, trajectory interior, deterministic output; failed conversion leaves existing output intact.

**Review artifact and scope:** Offline numerical/data validation.

For [0,12) s and maximum age 5 s, accept snapshots at 0/5/10 s and reject 0/8/10 s for an interior gap. To test equality at 1 ns resolution move only the middle snapshot to 5.000000001 s. At exactly 5 s hold the first snapshot at age 5 s and accept the dataset. Move the middle snapshot one more tick to 5.000000002 s and reject the dataset because the departure at 5.000000001 s is uncovered. Test the final gap independently with snapshots 0/5/10 s and exclusive end 15.000000001 s (accept) then 15.000000002 s (reject). Extend both tracks through 16 s and keep cache limits sufficient in those controls. Validate row and byte caps before allocating, reversed band edges, reference frequency outside the band, delay at the declared cap and one tick above it, gain above 1, links and track digest mismatches, track coverage, explicit directed pairs, mismatched runtime tick scale and the individually valid decimal knots `16777216.000000000` and `16777216.000000001` s, which collapse through binary64 and must be rejected. Refuse a schemaVersion=2 manifest carrying v1 `positionM` entries, and any v2-only field under schemaVersion=1. Same controls in C2a C++ loader; v1 regression.

### U11-C2a — `acoustic: load and bind versioned mobile replay dataset`

**Depends on:** C1 and C0 production-path approval. **Change / ownership:** Extend loader and endpoint binding with v2 only; test `tests/unit/AcousticMobileDataset_1.test` and `tests/module/AcousticMobileBinding_1.test` with strict schema, limits, track digests, exact positions and v1 regressions. Use separately rehashed traces with a missing final coordinate, a trailing word and a nonzero first tick. Assert a v2 validation error before the inherited file read in both mobility-first and medium-first declaration orders. Keep the valid control and the ordinary v1 run. No changed radio behavior. Keep runtime v2 opt-in disabled until C2. Reviewer evidence explains lookup and ownership.

### U11-C2 — `acoustic: replay validated trajectory-associated channel samples`

**Depends on:** C2a. **Change / ownership:** Enable production v2 lookup, propagation, attenuation and cache retention using C2a loader and binding; reuse existing arrival/gain snapshot contracts. Keep v1 stationary enforcement.

**Verification and expected result:** `tests/module/ImportedAcousticMobile_1.test`: two departures choose two samples, departure endpoint mismatch rejected, asymmetric link, reversed arrival order, zero gain, wrong band, final departure/cache cleanup; actual TX duration exactly at declared maximum accepted, one tick above rejected before arrival/cache calculation. Configure the medium maximum above the dataset maximum in this control so the v2 duration check is exercised independently. For a departure domain ending at 12 s, D=.02 s, delay cap .12 s and Dcache=.03 s at 1 ns resolution, assert latest arrival end 12.139999999 s and latest retention bound 12.169999999 s. Also refuse a medium maximum one tick below D and a configuration with a representable arrival end whose retention addition overflows. Check ImportedAcousticSpectrum/Overlap/Horizon fixtures.

**Review artifact and scope:** Module test; if protocol semantics change, revise before implementation.

Use the separate 4.999999999/5 s boundary runs and the 9.98/10 s two-packet production fixture specified above; verify exact arrivals, unchanged whole-packet snapshot, gain at receive, zero gain, cache cleanup and actual threshold delivery. For the late-query control use the 5 s departure and 120 ms delay with a receiver moving at 2 m/s and 1 mm position tolerance. Force the first power query at arrival after at least 0.24 m of movement. Check the original gain and successful position validation at departure. Keep optional PER composition out of this commit.

### U11-C3 — `acoustic: interpolate qualified neighboring channel snapshots`

**Depends on:** C2; approved interpolation contract. **Change / ownership:** Add opt-in interpolation only when offline quality contract permits; copy interpolated immutable sample for both propagation and gain.

**Verification and expected result:** `ImportedAcousticTimeInterpolation_1.test`: exact knots, midpoint delay/gain, no extrapolation, discontinuity refusal, rounding, last tick, overlap and refusal of an interval spanning an all-zero snapshot. Assert that an unlisted all-zero snapshot still produces zero gain under hold-last.

**Review artifact and scope:** Numerical/module verification, no protocol change.

**Executed:** Opt-in interpolation uses one departure-bound snapshot
for delay and gain. The runtime and dataset fixtures cover time and
cache boundaries. [Interpolation evidence](../../doc/project/evidence/model/acoustic/mobile-channel-design.md#optional-time-interpolation).

Test delayed reception queries across the snapshot boundary while both bound radios remain registered. Assert exact interpolation at 7.5 s gives .10 s/.00006, one calculation per directed departure, and cache reclamation at the supported lifetime boundary. Use midpoint delay controls 100/101 ticks → 100, 101/102 → 102 and 101/100 → 100, with original values at exact knots. Verify v1/v2 hold controls. Block until actual owner and cleanup probe approved.

### U11-C4 — `acoustic: qualify multipath and motion reception diagnostics`

**Depends on:** C2; U7 optional. **Change / ownership:** Offline study of independently measured features (no production signal changes in this investigation); only propose calibrated multivariate PER in separate reviewed series when actual reference data exists.

**Verification and expected result:** Synthetic known two-tap delay spread and qualified Doppler metric controls; confirm diagnostics do not affect decisions or RNG.

**Review artifact and scope:** Validation and observational checks only.

The optional `AcousticChannelImportPer` feature provides a reusable v2
replay medium for paired acoustic PER radios. The synthetic fixture
verifies hold-last and interpolated departure gain and delay, interference,
eligibility and cached receiver outcomes. Empirical motion-conditioned
PER still requires matching reception and channel measurements.
[Configuration and verification](../../doc/project/evidence/model/acoustic/mobile-channel-design.md#synthetic-imported-per-composition).

### U11-C5 — `acoustic: demonstrate moving environmental survey channel replay`

**Depends on:** C2; C3/C4 optional. **Change / ownership:** Add showcase with one prepared civilian survey track and analytic vs imported comparison; include frame provenance and field-data limitations.

**Verification and expected result:** Independent per-departure delay/gain reference; packet PDR, mean/min SNIR, link availability and runtime; feature isolation and v1 regression.

**Review artifact and scope:** No protocol change; user documentation and results.

## 5. Acceptance and closeout

Two moving trajectory-associated endpoints use the correct directed departure snapshot and preserve valid arrival timing; invalid bindings rejected. Existing fixed-endpoint replay is unaffected. No measured replay label without absolute power/timing evidence.

**Coverage limits / blockers:** Trajectory replay uses prepared tracks and qualified snapshot intervals. Empirical reception remains gated because normalized Watermark impulse responses lack absolute loss and delay.

Before approval, review each commit against the design review map and PLR-GROUNDED/SCOPE/DESIGN/VERIFICATION. C0 results must be incorporated into this plan, not held only in chat. Mark core/optional gates completed, blocked or deferred; link actual test and source evidence. Do not declare the entire package complete merely because one scenario runs.
