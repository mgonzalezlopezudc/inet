# Maritime hosted regression pilot

The [consolidation cost measurements](maritime-consolidation.md#s51--regression-cost) motivated a single release job for the existing navigation and cooperation selectors. The job checks 265 simulations through ten behavioral checkers and uses four workers with a ten-minute execution budget after the build.

The [pilot workflow](../../.github/workflows/maritime-regression-pilot.yml) reuses the repository's Linux package, OMNeT++ and INET build procedures, including their feature-enabled build and cache restore. It installs NumPy in a separate Python environment. The study command runs under GNU `timeout` and `time`, and the evidence upload runs even if a study fails. The time report includes elapsed time and maximum individual process RSS. The full job has a 60-minute timeout, including dependency installation, compilation and artifact upload. These budgets are initial pilot choices and require hosted measurement.

The first hosted invocation uses a push to the dedicated `maritime-regression-pilot` branch on the fork. This permits testing the new workflow before it exists on the default branch. The workflow also declares manual dispatch. The existing required checks and aggregate test selections are unchanged.

## Verification

YAML parsing and shell syntax checks passed locally. The first local command rehearsal started before the pilot commit and passed all 265 simulations and ten checkers in 130.82 s. A second rehearsal at the exact pilot revision `a544a89f27ccc563e73ffde85ba1623f41298f2f` established consistent suite and campaign revision metadata. It used the qualified local release build and four workers, completed the same 265 simulations and ten checkers in 131.82 s, and produced 103,366,138 bytes of result artifacts. GNU time reported a maximum individual process RSS of 125,828 KiB. The result directory is `/tmp/maritime-ci-local-final.YMJANC`. Both pre-existing observation CSV digests remained unchanged.

The exact pilot revision was published to the dedicated branch, triggering [GitHub Actions run 50673980521](https://github.com/mgonzalezlopezudc/inet/actions/runs/50673980521). The complete job passed in 14 min 37 s, including 12 min 37 s for compilation and 75.90 s for the study command. The downloaded artifact contains 265 successful simulations, ten passed checkers, 103,355,410 bytes of result artifacts, and the same suite and campaign revision. All memberships and build metadata were validated with the saved study reader. GNU time reported a maximum individual process RSS of 140,548 KiB. The runner was an Intel Xeon Platinum 8573C with four logical CPUs and 15 GiB RAM. Its OMNeT++ revision was `552a3c0ab9c68d32d6817ee4b743ab62aefe0ec6`; NumPy was 2.5.5. The release binary and feature-state hashes are recorded in the downloaded campaign environments. The hosted all-feature build differs from the qualified local feature state. The hosted check establishes successful behavioral qualification in that environment.

The runner's initial `nproc` result was one despite four logical CPUs. Local reproduction confirmed GNU `nproc` respects `OMP_NUM_THREADS=1`, and the repository build scripts use `make -j $(nproc)`. The first workflow scoped the numerical thread limits to the whole job, unintentionally serializing compilation. The corrected workflow scopes both limits to the study step. The first artifact and job metadata are retained in `/tmp/maritime-ci-hosted-evidence` and `/tmp/maritime-ci-hosted-status.json`.

The separate automatic [Push check run](https://github.com/mgonzalezlopezudc/inet/actions/runs/50673980459) failed while reading required status contexts for the fork's master branch. Its diagnostic reports that no required context was found or the rules could not be read. The maritime job completed independently. Changing fork branch rules or the general push-check workflow is outside this pilot.

The exact local pilot results also passed `maritime.py compare --kind parent` against the pinned S1 release reference, including its checksum index. All 265 runs and 33,506 recorded vector series matched, all ten behavioral checkers replayed successfully, and relative navigation request/transmission order matched. This extends the focused refactoring comparisons to the entire consolidation workload. The comparison log is `compare-parent.log` in the final local result directory.

## Corrected pilot and decision

[GitHub Actions run 50675786539](https://github.com/mgonzalezlopezudc/inet/actions/runs/50675786539) passed at `f1b0d5a4edebb36f8d4016e1ee58806244a45ffa`. The second runner reported four available processors, confirming the corrected build configuration. The downloaded results passed the same membership and provenance checks. The two hosted runs used the same OMNeT++ revision, feature state, NumPy version and scenario input hashes. All 265 matched runs had identical effective workloads, event counts, recorded scalar/statistic rows and 33,506 ordered vector series. This comparison used `load_study_bundle`, `validate_workload` and `compare_observations`; its log is `/tmp/maritime-ci-hosted-comparison.log`. Cross-vector event order was checked in the separate local parent comparison.

| Observed measurement | First hosted run | Corrected hosted run |
|---|---:|---:|
| CPU model | Intel Xeon Platinum 8573C | AMD EPYC 7763 |
| Available build workers | 1 | 4 |
| Job duration (s) | 877 | 676 |
| Build step (s) | 757 | 506 |
| Study command (s) | 75.90 | 120.07 |
| Maximum individual process RSS (KiB) | 140,548 | 139,748 |
| Result artifact bytes | 103,355,410 | 103,355,753 |
| Successful simulations | 265 | 265 |
| Successful study checkers | 10 | 10 |

The runner hardware differed, so the two timing measurements establish observed job costs rather than an isolated build-parallelism speedup. Aggregate memory peak was unavailable. Both study workloads completed within the ten-minute budget and both jobs within the 60-minute budget. The second artifact and job metadata are retained in `/tmp/maritime-ci-hosted-final-evidence` and `/tmp/maritime-ci-hosted-final-status.json`. The second [Push check](https://github.com/mgonzalezlopezudc/inet/actions/runs/50675786596) failed at the same fork required-context lookup as the first.

The pilot is complete. Retain the opt-in workflow and its budgets for future maritime study verification. Its successful runs support the four-worker release selector. Scheduled execution and required status checks remain a separate adoption decision. The artifact upload succeeded on both hosted runs; a deliberate hosted failure was not injected.
