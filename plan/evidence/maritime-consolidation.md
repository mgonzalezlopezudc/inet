# Maritime consolidation execution evidence

## S1.1 — Inventory

Completed 2026-12-20. The inventory and approved roadmap were committed at `4c4f9e8a30`. The inventory preserves the maturity dashboard's three-column format. All links resolve, nine driver tests passed and the SimPy-dependent test was skipped. Native dry-run selection returned 31 unit, 82 module and 234 protocol tests after sourcing the available opp_repl environment. The initial attempt failed because the native wrappers were absent from PATH.

## S1.2 — Reference capture

Reference revision `4c4f9e8a3007815775d4176ed607b41f9d0be3f2`, with documentation-only differences from `df9830d8d9`. The detached reference worktree is `/tmp/maritime-s1.mRinf5/reference`. Evidence is in `/tmp/maritime-s1.mRinf5/release` on this host. The scripts `capture.sh`, `controls.sh` and `check.sh` in the parent directory record the invocation sequence.

The original checkout's incremental `make -C src MODE=release -j5` confirmed an up-to-date library. The identical release library was copied to the reference checkout with the same feature state. SHA-256 is `9c7df292b6047f431d3e8ae575b9e81ca459e0d654cb61942f4bf8dd56bb4517`. Build output is retained beside the capture scripts. This qualifies the existing incremental build and does not constitute a clean rebuild.

`release/environment.json` contains the reference revision and tree, library and feature hashes, Python dependencies, tracked input hashes and relative paths to the study campaigns.

All 265 study simulations reached their configured time limit and returned success. The independent manifest audit matched configuration, run number and seed metadata to the expanded run plans with no duplicates or missing results.

| Study | Release runs |
|---|---:|
| Fusion | 36 |
| Adaptive ranging | 36 |
| Waypoint guidance | 36 |
| Anchor selection | 63 |
| Cooperative tasks and avoidance | 15 |
| Observations | 9 |
| Formation and docking | 14 |
| Energy and shared dock | 14 |
| Fleet tasks and formation | 16 |
| Adaptive reliable docking | 26 |
| Total | 265 |

During the additional recorder controls, the unchanged campaign runner raised `shutil.Error` while copying a dangling documentation-media symlink in the clean worktree. The original failure and query plans are retained under `release/recorders` and `capture.log`. Both recorder controls were then executed directly in the disposable checkout with their original INIs. Source-relative CSVs were copied to the associated result directories. This is a concrete compatibility defect for S2.1 to address.

All ten original checker invocations passed. The two fleet checks ran in one invocation. Tutorial, integration, contacts, benchmark and scale completed 46 direct simulations with their checks passing. The two recorder controls completed separately, for 313 successful simulations in total. The failed recorder campaign is excluded from that count.

The fusion and fleet checker outputs matched byte for byte when rerun against copied campaign directories. The release library was qualified by incremental build, and the reference covers release only. The reference bundle contains 1,616 checksummed artifacts (240,252,085 bytes before the checksum index). Preserve the bundle until parent/candidate comparisons have completed. The path is temporary host storage.

## S2.1 — Campaign and smoke isolation

The shared executor stages simulation inputs while excluding documentation and the known generated observatory CSVs. Included INIs retain their directory layout. Auxiliary files written in the scenario directory are retained under `exports`, and those written elsewhere in the staged tree under `sibling-exports`. Staging errors have an explicit failed-run record and log. The existing query, result and smoke status formats remain compatible.

The two recorder configurations ran concurrently through the campaign and smoke entry points. All four executions succeeded. Their observation CSVs matched the pinned release references byte for byte, and the recorded scalar and vector rows matched after removing run and configuration metadata. The two existing local observation CSVs retained their original hashes. The results are in `candidate-recorders` and `candidate-smoke` beside the release bundle.

Two added Python tests cover a dangling documentation link, nested includes, stale recorder exclusion, sibling export collection, a nonzero exit, a missing include and partial output on timeout. Eleven infrastructure tests passed and the optional SimPy check was skipped. Broad study equivalence remains part of S2.6.

## S2.2 — Direct runner isolation

`Suite.run` now resolves explicit INIs and the benchmark NED path before entering the private working directory. It records both the original and actual working directory. The generated satellite INI remains in the output directory and retains its explicit position in the INI argument list.

The candidate release command reproduced tutorial, integration, contacts, benchmark and scale (46 controls) under `candidate-controls`. Every run matched the parent configuration, seed, simulation horizon and event count. All scalar and vector rows matched after excluding run/configuration metadata and normalizing the output directory in recorded outputFile parameters. All 15 auxiliary CSVs matched after normalizing the AIS capture's generated run identifier. The original source-relative CSV hashes remain unchanged. Eleven infrastructure tests passed and one optional test was skipped.

The extension and mission scripts continue to own their own launch paths. Source inspection located explicit result directories in the JANUS, AIS, gateway, cooperative collection, adaptive routing, acoustic access, observatory and paired-mission scripts. They use their own subprocess invocations and, in some cases, generated INIs. Their execution is outside the shared direct-runner isolation claim.

## S2.3 — Campaign evidence and pairing

Campaigns now record build provenance, tracked scenario input digests, effective vector metadata, enumeration and execution timings, staging and export costs, and an end-to-end summary. The existing plan and result files retain their original fields. The generic catalogue may include runs with recording disabled. Study validation separately requires unambiguous vector metadata, one result per planned run, and the expected study seed and mode.

The three-repetition Fused release probe completed and passed membership and metadata validation. Infrastructure tests exercised incomplete and duplicate membership, failed results, reused directories, wrong build modes, ambiguous vector files, incompatible workloads and input hashes. Thirteen tests passed and the optional SimPy check was skipped. The comparison functions are intended for the synthetic studies listed in the roadmap, whose repetition and seed-set numbers agree. The driver integrations and full comparison evidence follow in S2.4–S2.6.

## S2.4 — Navigation suite

The opt-in navigation command uses the four existing campaigns and checkers. It validates complete run membership before each behavioral check and records partial suite status. The original aggregate selection remains unchanged. Fusion requires all 36 configuration/repetition pairs, and the other navigation checkers reject duplicates before indexing. The regression comparisons retain exact decimal timestamps, recorded values and the relative request/transmission order at shared timestamps. The one-tick and reversed-order fixtures fail, while shifted event numbers preserving order pass.

The infrastructure tests passed with fourteen successes and one optional skip. The integrated release fusion campaign completed 36 runs and its checker passed. The full navigation release rehearsal is retained at `/tmp/maritime-s2-nav-release`; final mode-matched comparison is scheduled in S2.6.

## S2.5 — Cooperation suite

The opt-in cooperation command ran all 94 release cases and all six behavioral checkers passed in `/tmp/maritime-s2-coop-release`. The fleet group requires both campaign directories. The adaptive docking group combines both INIs and requests complete membership. Removing the rounding cases from a copied reference manifest caused the existing docking checker to reject it with the three missing configuration names. The driver-level fixture also rejects an absent fleet group or rounding group. Fifteen infrastructure tests passed and one optional test was skipped.

## S2.6 — Integrated study comparison

The candidate integrated and standalone campaigns use model revision `984535a4ed` with the existing release/debug binaries. The comparison-only driver is an offline entry point. It checks case keys, build modes and hashes, actual seeds, effective workloads, scenario input digests and the replay route. All recorded scalar/statistic rows and ordered vector timestamps and values are compared. Navigation additionally checks relative event order for acoustic requests and transmission starts. Other cross-vector causal ordering and unrecorded commands remain outside the equivalence claim.

The full integrated release suite passed 265 runs and ten behavioral checks, and the standalone release subset completed 78 runs. Parent comparison passed all 265 matched runs and 33,506 vector series. Standalone comparison passed 78 matched runs and 10,916 vector series. A copied 36-run standalone campaign passed metadata and input checks after relocation. The altered route digest was rejected. All 1,616 original reference artifact digests were verified.

An initial cross-mode comparison started while the debug suite was still running. It rejected the missing observations study after completing the navigation and first cooperation comparisons. The comparison command now checks required study completion before replaying any checker. A second negative invocation immediately reported the four still-missing debug cooperation studies.

The full debug suite subsequently completed all 265 runs and ten behavioral checks. The final cross-mode comparison passed all 265 matches and 33,506 recorded vector series. All three final comparison commands returned zero, including the parent checksum check and the revised build and input validation. The two existing local observation CSVs retained their original hashes. The 16 infrastructure tests passed with one optional SimPy check skipped (17 executed or selected Python cases in total).

| Comparison | Matched runs | Recorded vector series | Result |
|---|---:|---:|---|
| Parent release and integrated release | 265 | 33,506 | Pass |
| Standalone release subset and integrated release | 78 | 10,916 | Pass |
| Integrated release and integrated debug | 265 | 33,506 | Pass |

The required matrix contains 873 simulation results: 265 original release references, 530 integrated runs and 78 targeted standalone runs. The earlier opt-in release rehearsals (265 runs) and the three-run membership probe are additional executions. Repeated offline checker invocations do not add simulations.

The integrated artifacts are in `/tmp/maritime-s2-full-release` and `/tmp/maritime-s2-full-debug`; the standalone bundle is in `/tmp/maritime-s2-standalone`. Final comparison logs are `/tmp/maritime-s2-compare-{parent,modes,standalone}-final.log`. Both integrated modes used four workers per campaign. Summed campaign elapsed times were 101.04 s for release and 378.67 s for debug, and summed sequential checker times were 99.82 s and 92.64 s. The suites ran concurrently, so these are observed qualification costs under shared host load. S5.1 will measure serial versus bounded parallel execution separately.

## S3 — Architecture and refactoring decisions

The [ownership report](maritime-architecture.md) traces the seven platform areas through configured components, handlers, state owners and observables. It uses saved S2.6 traces for feedback expiry, ranging and controller restart, docking crash and station recovery, and fleet leader loss/rejoin. An additional release receipt campaign passed all 11 cases, including exact deadline and one-tick controls, with its independent checker.

Two behavior-preserving candidates justify a bounded [model refactoring follow-up](../pending/maritime-model-refactoring.md). The first shares the runtime depth/position adapters' subscription lifecycle while preserving metric-specific conversions and expiry. The second shares cooperative binary64 stream encoding while preserving existing packet formats and validation. The other six candidate areas retain their present ownership. The follow-up contains the required parent qualification and proposed commit sequence. No model sources or expectations changed during S3. All 73 links in the two documents resolve and 16 infrastructure tests passed with one optional skip.

## S4.1 — Learning path

The showcase portal, tutorial and runner guide now connect the acoustic tutorial to the checked navigation and cooperation studies. The repository documentation build `doc/src/build --only showcases,tutorials` succeeded using its local doc-builder container. An initial heading-length warning in the new text was corrected. The final build rendered 347 pages, with 17 warnings from existing references to manuals omitted from the selected build. Neither edited page emitted a warning. The generated portal and tutorial sections and their reciprocal relative HTML links were inspected. Both links resolve in the rendered site. Logs are retained in `/tmp/maritime-s4-s5.jkttY2/documentation{,-final}.log`.

A detached clean checkout at `b3ae6eb2fe` used the qualified release library and feature state to execute `tutorial navigation cooperation --mode release --jobs 4`. All 12 tutorial controls, 265 study runs and ten study checkers passed. The checkout has no tracked or untracked changes. The command log and complete output are under `/tmp/maritime-s4-s5.jkttY2/clean-routes*`.

## S4.2 — Metric interpretation

The [research guide](../../tests/maritime/research.md) defines the measured population, units, observation windows and missing-data treatment. Deterministic fixtures exercise incomplete missions, zero acceptances, unresolved requests, duplicate receipts, missing position samples, unmatched seeds, a known paired difference and zero variance. Twenty infrastructure tests passed and the optional SimPy check was skipped. Existing release results were replayed for Guarded waypoint (seed 0), EnergyMission and ReturnTight. The guide records the reproduced numerical results, including the distinction between unique delivery and timely confirmation.

## S5.1 — Regression cost

The paired adaptive-ranging campaign used the same release binary, feature state, input hashes, recording configuration and 36 cases on an Intel Core i7-4790 host exposing eight logical CPUs and 31 GiB RAM. Both runs passed membership and effective-workload validation. All scalar/statistic rows and 3,780 vector series matched, and the offline adaptive checker comparison passed.

| Measurement | One worker | Four workers |
|---|---:|---:|
| Campaign wall time (s) | 21.21 | 6.77 |
| Enumeration wall time (s) | 2.38 | 0.76 |
| Sum of simulation durations (s) | 17.84 | 19.60 |
| Sum of staging durations (s) | 0.14 | 0.24 |
| Sum of export durations (s) | 0.016 | 0.019 |
| Command elapsed time (s) | 21.35 | 6.88 |
| Maximum individual process RSS (KiB) | 125,040 | 124,976 |
| Artifact bytes | 10,455,543 | 10,455,809 |

The paired campaign showed a 3.13-fold reduction in wall time. This is one sequential measurement pair; the observed margin supports a four-worker limit for this workload. GNU time reports the maximum individual process RSS; aggregate concurrent memory was unavailable. The separate offline comparison consumed 37.75 s and 40,516 KiB peak RSS. Logs, outputs and resource measurements are retained in `/tmp/maritime-s4-s5.jkttY2`.

| Integrated study workload (265 runs each) | Release | Debug |
|---|---:|---:|
| Workers per campaign | 4 | 4 |
| Sum of campaign wall times (s) | 101.04 | 378.67 |
| Sum of sequential checker wall times (s) | 99.82 | 92.64 |
| Combined measured phases (s) | 200.86 | 471.31 |
| Artifact bytes | 103,338,583 | 103,350,254 |

The integrated modes ran concurrently. These phase totals exclude driver overhead; separately measured end-to-end wall time and peak memory are unavailable. The later clean-checkout release rehearsal measured 68.29 s across campaigns and 95.30 s across checkers. It also ran the tutorial controls. Four workers suit the observed local workload; hosted runner capacity remains to be measured.

## S5.2 — Automation decision and completion

The [runner guide](../../tests/maritime/README.md) maps routine, domain and scheduled checks to existing commands. The [Linux build](../../.github/workflows/build-linux.yml) prepares and caches binaries on `ubuntu-latest`; the native [unit](../../.github/workflows/unit-tests.yml), [module](../../.github/workflows/module-tests.yml) and [protocol](../../.github/workflows/protocol-tests.yml) workflows select their respective tests. Inspection found no invocation of the two new study suites. The smallest initial hosted addition is one manually dispatched release study job using `navigation cooperation --mode release --jobs 4`, following an enabled-feature build, with a ten-minute execution budget for the study command and upload of the campaign plans, results, logs and summary on failure. The actual hosted build duration, memory and runtime require a pilot. Workflow definitions and required checks remain unchanged.

The clean checkout rehearsed the tutorial and both study selectors with all 277 runs passing. After updating it to `5b886361d0`, the complete infrastructure discovery command passed 20 tests and explicitly skipped the optional external-model SimPy case. Its log is `clean-python.log` and the checkout remained clean. The required-dependency probe ran the fusion checker with Python's site packages disabled; it exited nonzero with `ModuleNotFoundError: No module named 'numpy'`. The failure log is `missing-numpy.log` in the same temporary evidence directory.

The baseline inventory is a static discovery of 663 declarations across 90 INIs. The qualification matrix consists of 873 matched simulation results, plus the 46 direct path controls, recorder controls, receipt controls and subsequent rehearsals described above. All ten study checkers passed in both release and debug at model revision `984535a4ed`; exact recorded equality was established for the comparisons in S2.6. Feature-state SHA-256 for the qualified release studies is `af53beae21b20215f3c2bebde49a9a551cf8cd28dc733fd162147f1003216ab3`. Complete feature and binary provenance is recorded in each campaign's environment file. These are synthetic simulation checks. The [empirical acoustic reception qualification](../../doc/project/evidence/model/acoustic/empirical-per-qualification.md) describes the separate physical-model evidence and limits. Model refactoring has a separate pending plan. Hosted automation and broader empirical validation remain future work.
