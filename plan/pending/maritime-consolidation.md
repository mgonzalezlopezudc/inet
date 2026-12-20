# INET-Maritime consolidation roadmap

**Completed · Revision 6 · 2026-12-20**

Planning baseline on branch `inet-maritime` at `df9830d8d9d25b65d8ceed04f4c8dfe0b39ecd60`.

S1–S5 are complete. See the [execution and verification record](../evidence/maritime-consolidation.md). The [model refactoring follow-up](maritime-model-refactoring.md) and [hosted automation pilot](../evidence/maritime-ci-pilot.md) are also complete.

**Capture the current results before changing any runner.** Then expose the ten existing navigation and fleet studies through two explicit suites. Preserve the current `all` selection. Use the resulting evidence to decide which model refactorings and automated jobs are worth maintaining.

The roadmap covers test infrastructure, evidence, documentation and automation. Keep model parameters, random draws, protocol behavior and recorded expectations unchanged. No protocol repair or feature is proposed, so the [protocol test and reviewer document rule](../../doc/project/rule/testing.md#tr-plan-protocol) does not apply to these commits. A discovered model defect gets its own reproducer and change proposal. Check [protected paths](../../doc/project/rule/sealing.md) before editing and keep baseline replacement separate.

## What exists today

| Observation at the reviewed revision | Consequence |
|---|---|
| [Catalogue discovery](../../tests/maritime/research.py) finds 663 declarations in 90 INI files under selected showcase families and the maritime tutorial. It parses local sections and excludes local abstract configurations. | Use this count to detect inventory drift. Examples, native tests and run expansion need separate accounting. |
| [The regression driver](../../tests/maritime/maritime.py) discovers Python files named `test*.py` and explicitly invokes some showcase scripts. The ten checkers below are outside that selection. | A successful `all` today gives no assurance that these checkers ran. |
| [Campaign execution](../../tests/maritime/campaign.py) expands runs with OMNeT++, stages files and collects changed outputs. The research smoke command and direct regression simulations run in the scenario directory. | A relative recorder filename can escape the result directory. Test the [wired](../../showcases/maritimegateway/recorded-surface-observatory.ini) and [VDE](../../showcases/maritimegatewayvde/recorded-surface-observatory.ini) recorders. |
| [The inventory](maritime-inventory.md) feeds the research dashboard. It predates the new fusion, guidance and fleet studies. | Update the existing evidence trail and preserve qualifications on older claims. |

The checkout already contained a modified `AGENTS.md` and untracked `RecordedObservatoryUdp-0-observations.csv` and `RecordedObservatoryVdeTer-0-observations.csv` in their respective showcase directories. Preserve their bytes. Their presence alone does not establish which command created them.

### Reference workload

OMNeT++ produced **identical release and debug run lists** at the reviewed revision. Enumeration checks membership only. Paths are relative to [underwaterranging](../../showcases/underwaterranging/) and [maritimecooperation](../../showcases/maritimecooperation/). Each row is a checker invocation per mode.

| Suite | INI files | Configurations | Runs | Checker |
|---|---|---:|---:|---|
| Navigation | fusion.ini | 12 | 36 | check_fusion.py |
| Navigation | adaptive-fusion.ini | 12 | 36 | check_adaptive_fusion.py |
| Navigation | waypoint-navigation.ini | 12 | 36 | check_waypoint_navigation.py |
| Navigation | anchor-selection.ini | 21 | 63 | check_anchor_selection.py |
| Cooperation | omnetpp.ini | 15 | 15 | check_cooperation.py |
| Cooperation | observations.ini | 9 | 9 | check_observations.py |
| Cooperation | formation-docking.ini | 14 | 14 | check_formation_docking.py |
| Cooperation | energy-shared-dock.ini | 14 | 14 | check_energy_shared_dock.py |
| Cooperation | fleet-tasks.ini and fleet-formation.ini | 16 | 16 | check_fleet.py with both directories |
| Cooperation | adaptive-reliable-dock.ini and adaptive-rounding.ini | 26 | 26 | check_adaptive_reliable_dock.py --complete with the combined campaign |
| **Total** | **12 files** | **151** | **265** | **10 checks** |

The three configurations in `underwaterranging/omnetpp.ini` (`DbrIdeal`, `DbrReplayBias` and `DbrLive`) are outside the four fusion studies. Audit their routing coverage separately. Reproduce the count from the repository root with a built release library.

```sh
source "$HOME/omnetpp/setenv" -q
source ./setenv -q
work=$(mktemp -d)
python3 tests/maritime/campaign.py "$work/list" --list --mode release --jobs 5 \
  --pattern 'showcases/(underwaterranging/(fusion|adaptive-fusion|waypoint-navigation|anchor-selection)|maritimecooperation/[^/]+)\.ini:'
python3 -m unittest discover -s tests/maritime -v
```

## Delivery order

| Workstream | Start when | Deliverable |
|---|---|---|
| S1 · Reference evidence | First | Independent, checked results from the unchanged runners |
| S2 · Execution and regression | S1 references are stored | Isolated direct runs and two opt-in suites with comparison evidence |
| S3 · Model architecture | Inventory available | Ownership map, demonstrated duplication and bounded refactoring decisions |
| S4 · Documentation and metrics | Inventory available | Runnable guides and consistent interpretation of results |
| S5 · Cost and automation | Integrated suites verified | Measured budgets and a decision on CI coverage |

Each numbered heading below proposes one commit. **Needs** lists direct prerequisites. Compare each change with its parent and retain the original S1 evidence throughout the series. Runner paths are relative to [tests/maritime](../../tests/maritime/). Include the tests and usage changes for each new behavior in the same commit.

## S1 — Establish reference behavior

### S1.1 — Map existing maritime verification paths

**Needs** none. Extend [the inventory](maritime-inventory.md) with one row per study linking the scenario, checker, evidence and known gaps. List direct runs, generated inputs, standalone scripts and native tests separately. Identify which cases require optional features or data. Keep the existing three columns (area, evidence, scope). The dashboard unpacks every table row into those fields. Put execution details in the evidence column and gaps in scope.

**Verify** compare catalogue output with the workload table, inspect `maritime.py select` against native test paths and trace one invocation of each execution path. Record unmatched cases and overlapping coverage. Count a dry run only as selection. Use the 663 declarations as a dated observation, never a permanent pass threshold. Keep the inventory descriptive. The runner must not parse this table to decide what to execute. Render the dashboard and check the new rows. Audit each checker for missing configurations, repetitions and duplicates before trusting its success status.

### S1.2 — Capture the unchanged runner reference

**Needs** S1.1. Start a single evidence report in `plan/evidence/maritime-consolidation.md`. Pin the full SHA of the committed S1.1 inventory change before editing runners. Compare model sources, features, INIs, data, runners and checkers against the reviewed base. Resolve any behavior-affecting differences before capture. Keep that reference SHA fixed through the series.

Use a clean disposable checkout of the pinned revision. Record the OMNeT++ version, build commands, feature state and library hashes. Earlier results qualify only if their originating revision, relevant file contents, build identity, effective inputs, seeds and artifact checksums can be verified against the pin. Document any documentation-only revision difference. Recapture unverified cases at the pin.

1. Capture the full **release** workload using the existing showcase commands. Run separate campaigns per checker, with separate fleet directories and one combined adaptive docking campaign. The broad list command above is for counting only.
2. Run the ten checkers with Python assertions enabled. Independently reconcile the expected INI, configuration and run tuples with actual results. Preserve every pre-existing failure. Capture parent debug cases only for known mode differences, mode-specific paths or discrepancies discovered during S2.
3. In the disposable checkout capture full-duration wired and VDE recorder outputs, tutorial, integration and contacts results, and the small benchmark and scale controls specified in S2.2. Preserve relative exports before another run can overwrite them.
4. Save the original plans, commands, seed metadata, input hashes, logs, scalar and vector files, exports and checker outcomes outside Git. Record checksums and a retrievable artifact location. Capture the build and workload fields listed in S2.3 alongside the original outputs so the unchanged runner needs no edits. Measure bytes and elapsed time. Keep parent artifacts separate from all candidate outputs. Include a small mapping from each study to its campaign directories in the evidence bundle. Use relative paths so that the bundle can be moved. Preserve the two fleet directories as separate entries for one study.
5. Record the checker revision, hashes of its scripts and imported local helpers, Python and relevant package versions, and the original checker outcome. Include validation inputs with relative paths and hashes. For example, [check_fusion.py](../../showcases/underwaterranging/check_fusion.py) loads [fusion-route.txt](../../showcases/underwaterranging/fusion-route.txt) beside the script. Preserve that layout for replay. List known dependencies explicitly for these ten studies.

**Verify** reconcile 171 navigation and 94 cooperation release runs with ten checker invocations. Reopen the stored copy and repeat a navigation and a fleet check from it. Count targeted debug and compatibility controls separately. A missing or failing reference limits the equivalence claim for that case. Recover missing evidence from the unchanged revision.

## S2 — Consolidate execution and regression

### S2.1 — Isolate campaign and smoke outputs

**Needs** S1.2. Share only working-directory and export handling between `campaign.py` and `research.py:smoke` through `execution.py`. Preserve each caller's run selection, timeout and output format.

1. Direct results into the run directory using existing parameters. Override recorder paths only where supported and record the override.
2. Keep the original absolute INI for package and include resolution. Read static inputs in place. For remaining relative writes use a private working directory per run. Stage only inputs that require the original relative layout, including sibling files where needed.
3. Collect generated files and partial outputs before cleanup. Exclude stale recorder files. Diagnose missing inputs with the original and staged paths. Avoid a general dependency parser. Retain the existing staging fallback for unqualified scenarios until their narrower input requirements are verified.

**Verify** run both recorded observatories at full duration with sentinel CSVs already present in a disposable source tree. Run two copies of the same case concurrently. Compare each export with S1 and check sentinel hashes and source file lists, including untracked files. Test missing inputs, nested includes, timeout and nonzero exit. Do not copy an old CSV into a failed run.

### S2.2 — Preserve direct runner path semantics under isolation

**Needs** S2.1. Use the same helper in `maritime.py:Suite.run`. Fix `run_command` logging for temporary paths outside the checkout. Preserve the original logical directory and actual working directory in the command record. Resolve the implicit default INI only when there is no explicit `-f`. Preserve the order of multiple `-f` arguments, resolve relative paths before changing directory and keep externally generated INIs external. Resolve the benchmark's `-n .` against the original NED directory.

**Verify** compare tutorial, integration and contacts with S1. Run `python3 tests/maritime/maritime.py benchmark scale --sizes 4 --pairs 2` and check offered packets, vessel count and satellite handover outcomes. Exercise the generated satellite INI outside the checkout. Audit scripts invoked by `extensions` and `missions` separately. Those scripts and native test build directories retain their own execution rules.

### S2.3 — Reconcile campaign membership and execution evidence

**Needs** S2.2. Reuse `plan.json`, `runs.jsonl`, `results.json` and existing environment metadata. Add missing provenance once per campaign and a small suite summary in `maritime.py`. Preserve compatibility with standalone checkers. Record the effective launcher command, requested mode, resolved INET library path and digest, feature state, revision, input hashes, actual seeds, horizon, checker command and status. Retain partial evidence on failure.

Measure enumeration, staging, simulation, export and checker durations at the owning calls using a monotonic clock. Record end-to-end wall time independently. Keep timings out of workload matching. Test that durations are nonnegative and distinguish skipped phases from measured zeros. Reuse plain records and shared functions. No automatic retries or new storage service are needed.

| Question | Authority |
|---|---|
| Which studies were requested? | A small Python table in the driver with folder, INI files, grouping and checker arguments |
| Which configurations exist and which runs expand? | INI declarations and OMNeT++ queries |
| Which cases and outcomes are required? | Existing checker contracts, plus required input groups in the driver |
| What executed? | Run records corroborated by result metadata |
| What changed? | Comparison with the saved S1 membership and observables |

Match by **study, repository-relative INI, configuration and run number**. Add a variant ID only for deliberately different workloads sharing that tuple. Mode and attempt identify executions of the same experiment. Retain separately requested reruns as execution attempts. They contribute no extra independent sample.

Before comparing observables, validate the actual seed set, effective horizon, iteration variables and relevant study parameters. Compare data by content digest and role. An explicit `40s` override and an inherited `40s` horizon are equivalent. Keep raw arguments for diagnosis. If required metadata is missing, mark the comparison unverified.

Put build checks in the driver. Require the expected mode and matching library provenance for each side. For a cross-mode check require one debug and one release campaign from the same model revision with matching features, distinct artifacts and distinct build identities. For a same-binary check require equal library digests. For parent comparisons record the two revisions and review input or binary differences before claiming equivalence.

**Verify** add fixture tests in `testmaritime.py`. Reject failed or empty queries, duplicate or missing run keys within an attempt, ambiguous vectors, failed checkers and required omissions. Replace one seed with a duplicate. Reject self-comparison and two release campaigns for cross-mode checks, mismatched mode metadata, missing build evidence, changed datasets and incompatible seeds. Accept equivalent horizons expressed differently. Report optional skips, list-only queries and incomplete jobs separately.

### S2.4 — Add the navigation suite

**Needs** S2.3. Add an explicit `navigation` choice in `maritime.py` and document it in `README.md`. Dispatch the first four rows through the existing campaign CLI in separate directories. Preserve repetitions. Require complete results before each checker runs. Reject optimized checker execution, including inherited `PYTHONOPTIMIZE`, because these scripts use assertions.

Check two distinct failure paths. The driver reconciles expanded runs with recorded outputs. Each checker owns its required scientific cases even if a configuration disappears before expansion. In a saved release fixture, [check_fusion.py](../../showcases/underwaterranging/check_fusion.py) accepted 33 of 36 runs when all three `RangeDepth` entries were removed. Add an exact membership and duplicate check there before indexing by configuration and run. Reuse the other navigation checkers' existing contracts where sufficient.

**Verify** require the original 36-run fusion fixture to pass. Remove `RangeDepth` from both plan and results to exercise the checker independently of the driver, then remove one result only to exercise the driver. Reject both. Confirm `all` retains its existing selection. Exercise the suite on the fusion fixture now. Run the full 171 cases per mode in S2.6.

For paired navigation traces, read recorded times as decimal values and convert them to integer ticks at the recorded simulation resolution before comparing them. Require exact ticks, sample order within each vector and discrete values. Apply justified numerical tolerances only to continuous values. In a saved `FixedFast` trace, moving the last request from 39.776640693 s to 39.776640694 s passed the existing schedule and trace tolerances. Add that single-tick change as a negative comparison fixture. Preserve the separate tolerances used to reconstruct the modeled schedule.

For decisions spanning vectors at the same tick, identify which event must precede which and retain the recorded event numbers for those samples. Compare relative order only for those causal pairs. Unrelated events may shift absolute event numbers. If event numbers are missing or both samples belong to one event, separate vectors cannot establish their order. Report that limit and withhold any claim requiring the missing order.

**Negative control.** In a copy of the `FixedFast` trace, reverse the event numbers of the request and its ensuing radio transmission-state change at 0.1 s, leaving times and values intact. The order check must fail. Renumbering events while preserving their relative order must pass.

### S2.5 — Add the cooperation suite

**Needs** S2.4. Reuse that dispatcher for the six cooperation rows. Document `cooperation` in `README.md`. Require both fleet directories even though [the fleet checker](../../showcases/maritimecooperation/check_fleet.py) accepts either independently. Pass `--complete` to [the docking checker](../../showcases/maritimecooperation/check_adaptive_reliable_dock.py) with both INIs selected.

**Verify** use saved results to exercise six checker invocations. Run the full 94 cases per mode in S2.6. Omit a fleet directory, then omit the rounding cases. Require both negative controls to fail. Test missing and duplicate cases in each checker, repairing only gaps identified in S1.1. Check the original `all` selection again.

For each applicable scenario classify the observations below as directly recorded, independently reconstructed or unobserved. Compare recorded samples for presence, timing and order under S2.4, including expected suppression. Check reconstructed behavior against recorded consequences. For example, [the formation checker](../../showcases/maritimecooperation/check_formation_docking.py) derives expected targets from reports and checks sampled trajectories. This cannot prove that every internal movement command matched. List unobserved decisions as coverage gaps. Keep new production signals outside this series. Exercise one changed recorded decision and one changed continuous value in copied traces.

| Checker | Decisions and events | Measurements |
|---|---|---|
| check_cooperation.py | Task selections, holding-state transitions | Vehicle trajectories and closest separation |
| check_observations.py | Accepted reports and estimate validity transitions | Position fixes, report age and tracking separation |
| check_formation_docking.py | Reconstructed formation targets and docking state transitions | Formation error and stored energy |
| check_energy_shared_dock.py | Service order and survey completion | Wait durations and energy balance |
| check_fleet.py | Task assignments, votes and elected leaders | Heartbeat counts and task costs where recorded |
| check_adaptive_reliable_dock.py | Berth transitions, charging intervals and retries | Stored energy and charge duration |

### S2.6 — Demonstrate equivalence across execution paths

**Needs** S2.5. Append comparisons to the S1 report. Dispatch `maritime.py compare` through a dedicated argument parser before parsing the existing positional suite list or initializing INET. Read saved evidence with the checker dependencies alone. Do not query the current checkout's build to infer historical provenance. Preserve all existing suite invocations.

Use one experiment matcher, one S2.3 comparison-context validator, one study-checker dispatcher and one result summary format across all three relationships. Keep study-specific comparisons in the existing checkers. Read the study-to-directory mapping from each standalone evidence bundle and the corresponding paths from integrated suite summaries. Reject missing, duplicate or incompatible pairs. Print the relationship, matched case count, checked observations, exclusions and first difference. Return nonzero on incomplete evidence or mismatch. Keep inputs read-only.

Replay both sides with the same qualified checker version and dependencies. Verify its validation inputs against both bundles before interpreting results. Preserve original outcomes separately and report any change under the replay checker. Test a relocated bundle and an altered route file. Relocation with identical content must work. A missing or changed required input must stop the affected comparison with a diagnostic identifying the file.

Document the following proposed sequence in `README.md`. The two positional script arguments identify the saved S1 release bundle and a separately generated candidate release bundle for the targeted standalone checks. Run the integrated workload once per mode on the same candidate revision.

```sh
set -eu
reference=${1:?Supply the S1 release bundle}
standalone=${2:?Supply the candidate standalone release bundle}
work=$(mktemp -d)
for mode in release debug; do
    python3 tests/maritime/maritime.py navigation cooperation \
        --mode "$mode" --output "$work/$mode" || exit 1
done
python3 tests/maritime/maritime.py compare --kind parent "$reference" "$work/release"
python3 tests/maritime/maritime.py compare --kind standalone "$standalone" "$work/release"
python3 tests/maritime/maritime.py compare --kind modes "$work/release" "$work/debug"
```

| Comparison | Coverage and purpose |
|---|---|
| S1 release → integrated release | All 265 experiments. Detect changes in inputs, staging, recording or orchestration against the original implementation. |
| Changed standalone → integrated on the same release binary | Require the full adaptive ranging, fleet and adaptive docking groups (36 + 16 + 26 runs). Select the matching integrated subset explicitly. Report the other 187 cases as outside this comparison. Expand on discrepancies. |
| Integrated release → integrated debug | All 265 experiments. Verify build identities before invoking the four navigation comparisons and six cooperation checks. |

**Budget for 873 simulation results** at this revision. The three full sets contribute 795 (265 reference release + 265 integrated release + 265 integrated debug). The targeted standalone release selection adds 78. Report how many results were reused and how many simulations ran anew. Count compatibility controls, targeted parent debug runs, performance repetitions and reruns separately. Rechecking saved data adds no simulations.

**Verify** apply three checks to each pair after S2.3 validates the comparison context. Run the three commands on the real campaign bundles and retain their reports. In `testmaritime.py` exercise the parser with no active INET environment, missing inputs, wrong relationships and the original multi-suite syntax.

- **Behavior.** Run each study's existing checker. Passing a mission threshold establishes only that run's acceptability.
- **Decisions.** Compare recorded discrete actions, simulation ticks and within-vector order exactly. Apply the S2.4 relative-order rule to causal pairs across vectors. Two successful docking missions can still differ in berth assignment or release time.
- **Numerical results.** Compare deterministic recorded values exactly by default. Document any necessary numerical tolerance with its units and justification from representation or arithmetic. Never inherit a physical acceptance threshold as a regression tolerance.

Reuse existing `--compare` support for fields it covers. Add a focused paired test at the owning checker for missing critical comparisons. In separate copies change one event and perturb one numeric sample beyond the regression tolerance but within the mission's acceptance margin. The equivalence checks must detect both. Use targeted parent debug runs to diagnose unexplained mode differences.

**Scope of the result.** Report behavioral correctness for each independently passing checker. Claim study equivalence only for matched inputs, observable decisions and outcomes within the stated coverage. Include fusion estimates and uncertainty, acquisition mode and request timing, waypoint commands and acceptances, anchor selection and retry decisions, and the S2.5 observations as applicable. Claim recorded-result equivalence only for an explicitly enumerated selection of matching scalar and vector series. Distinguish reconstructed behavior from direct observations and list unchecked modules, fields and ordering constraints. For example, the fusion reader selects vehicle vectors and cannot establish equality of anchor-node results.

**Exit decision.** Require complete membership, passing checks, unchanged source outputs and explained differences for each claimed comparison. A matching pair of new builds alone cannot demonstrate preservation of parent behavior. Keep failures visible and continue unrelated work.

## S3 — Review model ownership and select refactorings

### S3.1 — Trace the decisions shared across maritime models

**Needs** S1.1. Add a concise ownership map to `plan/evidence/maritime-architecture.md`. Start with one representative path per row. Identify the configured producer, state owner, consumer and observable. Expand only where two implementations appear to make the same decision or a boundary is unclear.

| Domain | Decision to trace |
|---|---|
| Acoustic PHY, modems and MAC | Where do propagation, reception, modem timing and reservation decisions take effect? |
| Optical and magnetic links | Who determines physical reachability and who decides to switch bearer? |
| Routing, ranging and navigation | How do depth validity, frame, estimate age and per-anchor scores reach their consumers? |
| Mobility and cooperation | Which position reads represent physical contact, ideal controller knowledge or independent evaluation? |
| Energy and docking | Who accounts for propulsion, radio use, charging and release of a berth? |
| Gateways and bundles | Where are queue expiry, handoff, retry, final delivery and receipt distinguished? |
| AIS and VDES | Which identity, coordinate and time conversions have genuinely identical semantics? |

**Verify** link each path to effective NED/INI settings, a concrete handler and a test or explicit coverage gap. Follow a fresh and expired [position estimate](../../src/inet/applications/ranging/exchange/FusedPositionEstimate.h), a [peer decision](../../src/inet/applications/underwatercooperation/CooperativePeerApps.cc) and a [late receipt](../../showcases/maritimegatewayvde/unified/RECEIPTS.md). Distinguish observed behavior from inferred design intent.

### S3.2 — Decide which duplicated behavior warrants extraction

**Needs** S3.1. Extend the ownership map with a ranked decision for each candidate. Compare keeping the existing code with sharing the smallest common operation. Name the callers, differences in units or lifetime, expected maintenance benefit, owner and rollback boundary. Use feedback interruption, endpoint restart, docking crash and leader loss to examine pending work, cancellation and recovery. Mark unexercised lifecycle transitions unknown.

**Verify** identify the parent trace and observable test each proposed extraction will need. Require that evidence before implementing the affected change. The assessment can proceed independently of S2.6. If semantics differ, retain separate owners and explain why. For a justified extraction, prepare a bounded follow-up with the affected files, ordered commits, targeted tests and parent comparison. The follow-up owns implementation and verification. Replacing ideal position reads with estimated positions would change the experiment and belongs in separate model work.

## S4 — Make studies and measurements usable

### S4.1 — Connect the existing guides to reproducible experiments

**Needs** S1.1. Update the [showcase portal](../../showcases/maritime/index.rst), [tutorial](../../tutorials/maritime/doc/index.rst) and [runner guide](../../tests/maritime/README.md) with a path from an acoustic tutorial through navigation to a fleet mission. Link existing standalone procedures, prerequisites, expected outputs, limitations and failure diagnostics. Add suite commands with S2.4 and S2.5 when available.

**Verify** follow all three routes in a clean checkout. Build and inspect affected pages, warnings and links. Confirm a reader can locate the configuration, checker and evidence for each example without consulting a historical implementation plan.

### S4.2 — Document metrics and test their interpretation

**Needs** S1.2. Extend [research.md](../../tests/maritime/research.md) and `testresearch.py`. Reuse existing calculations. Specify source, unit, window, denominator, sampling and missing-data rules for 3D position RMSE, pre-completion requests, false arrivals, mission completion, energy use, unique delivery and age at receipt.

**Verify** use deterministic fixtures for duplicate receipts, pending exchanges, incomplete missions, missing samples and unmatched seeds. Zero arrivals imply an undefined false-arrival fraction. Incomplete missions still count toward completion rate. Reproduce one saved navigation, docking and gateway result. For paired statistics reduce samples within each run first and test a known difference and zero variance. Keep new multi-seed policy investigations optional and separate from regression qualification.

## S5 — Measure cost before choosing automation

### S5.1 — Measure the cost of the verified suites

**Needs** S2.6. Append measured costs to the S1 report using the phase timings collected in S2.3. Reuse the integrated campaign measurements. Report end-to-end wall time, worker count, peak memory where available and artifact bytes. Label unavailable measurements explicitly. Parallel task durations cannot be summed to infer wall time. Use the same host, build, recording options and workload for paired measurements.

**Verify** run one representative study serially and with bounded parallelism. Check membership and outputs before comparing times. Record worker limits and repeat if variation could change the choice. Use the measured suite costs for job sizing. Keep benchmark and scale runs as S2.2 path controls. Population sweeps belong to separate performance studies.

### S5.2 — Select the smallest useful automated checks

**Needs** S5.1. In `README.md`, map existing commands to routine changes, domain changes and scheduled verification. Compare measured time, disk use, optional dependencies and coverage with [existing Linux jobs](../../.github/workflows/build-linux.yml). Identify the smallest uncovered check that fits an actual runner budget.

**Verify** rehearse the proposed commands in a clean checkout. Test a missing required dependency and an optional skip. Preserve failing logs and serialize native jobs per checkout. Record whether existing jobs suffice, which results were verified locally and which still require hosted evidence. If a new job is justified, propose its exact selector, trigger, budget and failure evidence separately. Leave workflows, required status checks and aggregate suite membership unchanged in this series.

## Completion record

With S5.2, update the shared S1 evidence report with the tested revision, mode and feature matrix, case counts, comparison results, costs and remaining gaps. Distinguish discovered cases, executed simulations, behavior checked by a script and independent empirical validation. Keep the [acoustic reception qualification](../../doc/project/evidence/model/acoustic/empirical-per-qualification.md) visible. A passing simulation campaign cannot establish field accuracy.
