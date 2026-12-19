# Consolidating the vehicle experiments

All twelve studies now use the same campaign runner. The first migration
covered architecture, deadline scheduling and local sensing. The second
added the remaining nine studies and checked the effect of visualization
on the domain controller. Study-specific models, seeds, measurement checks
and reference files remain in place.

## Inventory before migration

The platform's ignored results occupied 8.5 GiB locally. The largest trees
were onset (1.7 GiB), risk and localbusy (1.1 GiB each). The checkout had
2.6 GiB free. These are measurements of one checkout. No historical run
was removed. Keep raw logs, vectors, scalars and SUMO output together.
A summary alone cannot reproduce the timing and contact checks.

| Script | Main cases | Additional cases | Reference table |
|---|---:|---:|---|
| check.py | 50 | | measurements.csv |
| phase_sweep.py | 1800 | 12 no-warning controls | phase.csv |
| braking.py | 288 | | braking.csv |
| clearance.py | 144 | 36 extended | clearance.csv |
| resilience.py | 336 | | resilience.csv |
| adaptive.py | 640 | | adaptive.csv |
| risk.py | 640 | | risk.csv |
| capability.py | 384 | | capability.csv |
| deadline.py | 512 | 128 calibration checks | deadline.csv |
| queueing.py | 512 | | queueing.csv |
| onset.py | 768 | 192 local | onset.csv |
| localbusy.py | 640 | | localbusy.csv |

Counts describe planned simulations. A paired comparison or a summary
can combine many runs. The architecture table includes the ten step-size
controls. The local congestion table includes an aligned control for
each of 64 episodes.

```mermaid
flowchart LR
    A[Architecture cases] --> B[Debug runs]
    R[risk.csv] --> C[Calibration]
    C --> D[Deadline policies]
    C --> E[Local sensing arms]
    D --> F[Release runs]
    E --> F
    B --> G[Raw evidence and run hashes]
    F --> G
    G --> H[Study checks]
    H --> I[Tables and figures]
```

## Running and comparing studies

Use the [platform build instructions](README.md) with the OMNeT++ and
INET environments loaded. The current campaign implementation targets
Linux, Python 3.11 or later, and shared library builds. It uses directory
locks and `ldd` to identify the linked OMNeT++ and embedded SUMO libraries.
Build debug for architecture and release for the other eleven studies.
Use Matplotlib for figures. Run these commands from this directory.

```sh
python3 experiments.py inventory results
python3 experiments.py architecture --results results/architecture --jobs 4 --plot results/architecture/timing.png
python3 experiments.py compare architecture results/architecture
python3 experiments.py deadline --results results/deadline --jobs 4
python3 experiments.py deadline --audit --results results/deadline-audit --jobs 4
python3 experiments.py localbusy --results results/localbusy --jobs 4
python3 experiments.py compare deadline results/deadline
python3 experiments.py compare deadline-audit results/deadline-audit
python3 experiments.py compare localbusy results/localbusy
```

The other study names are `phase`, `braking`, `clearance`, `resilience`,
`adaptive`, `risk`, `capability`, `queueing` and `onset`. For example,
these commands run the five policies for each of 128 risk episodes,
check all three tables, then repeat analysis only.

```sh
python3 experiments.py risk --results results/risk-new --jobs 4
python3 experiments.py compare risk results/risk-new
python3 experiments.py risk --results results/risk-new --reuse
```

Capability reads the tracked `risk.csv` for its matched controls.
Deadline, queueing, onset and local sensing calibrate from that same
file. Running risk in a fresh directory leaves these inputs untouched.

Choose a fresh directory per campaign. The [launcher](experiments.py)
forwards study options to the original scripts. Direct calls such as
`python3 check.py --results results/architecture` still work. Keep the
deadline audit in its own directory. The inventory reports logical file
sizes, skips symbolic links and shows available space. Actual allocated
space varies with the filesystem. Allow room for repaired runs and their
originals. Inventory never deletes or compresses files.

The comparison command checks every derived CSV listed for that study
against the corresponding file in this directory, byte for byte. It
maps the benchmark's `summary.csv` to `measurements.csv`. It exits with
an error for missing files, differences or a reference compared to itself.
Figures depend on rendering libraries and are checked separately.
Comparison alone does not establish that the raw data passed validation.

## How recovery works

The [shared runner](../../../python/inet/automotive/campaign.py) writes
`manifest.json` before starting workers. It records the initial Git revision
and dirty flag, command, simulation inputs and SHA-256 digests, build mode,
Python version, run definitions, seeds and calibration where applicable.
Each attempt records its worker count, elapsed time, scheduled and reused
counts and state. A validated campaign also records output digests.
Git metadata describes the checkout. Input hashes govern resume eligibility,
so changing even comments in a hashed script can require a new directory.
The manifest does not preserve the source of uncommitted edits.

Architecture, phase, braking and clearance use seed set 0.
Warning studies use 13000 plus the episode
number, shared by all arms of an episode. SUMO uses seed 42. A worker
writes `.campaign/<run>.json` atomically after the simulation returns and
all required files are nonempty. This receipt records the duration and
file hashes. Architecture requires the log, scalar and vector files.
Warning runs also require their generated configuration, routes, motion
and contacts. Preserve original vector indexes (`.vci`) alongside vectors.
Architecture and phase campaigns now hash them because regenerating an
index can omit empty series. Older managed architecture receipts lack
these hashes. Analysis-only reuse checks their original evidence and prints
a notice about unverified indexes.

```mermaid
flowchart TD
    M[Resume with matching inputs] --> Q{Receipt and raw hashes match?}
    Q -->|Yes| K[Keep completed run]
    Q -->|No| B[Move remnants to a unique backup]
    B --> S[Simulate missing run and write receipt]
    K --> V[Validate complete study]
    S --> V
    V -->|Pass| O[Record output hashes]
    V -->|Fail| F[Keep evidence and record error]
```

For example, if the log for `6000-early-local` is missing after all
other local congestion runs finished, repeat the original command with
`--resume`. The runner moves the remaining trial directory and receipt
under a unique directory in `.campaign/`, runs that arm again and repeats
the full study checks. Keep the manifest and hidden directory with the raw
files when moving a campaign. A hard stop can leave the state marked
`running`. Once workers have stopped, receipts determine what can be reused.

Use `--reuse` for analysis only. It checks the planned trials, calibration
and raw hashes for managed campaigns. It allows analysis without the
original simulator build. Older directories without campaign metadata
retain their original scientific checks on reuse. Only phase supported
recovery before manifests. Its legacy recovery procedure is described
below. Both modes rewrite derived products.
Neither mode changes checked-in references unless explicitly given those
paths as outputs.

## Verification log

1. Counted the reference rows and measured existing storage before
   migration. The historical deadline, audit and local congestion trees
   occupied approximately 867 MiB, 217 MiB and 1.1 GiB respectively.
2. Used separate output directories linked to the historical trial
   directories. Reanalysis covered 512 deadline runs, 128 audit runs
   and 640 local congestion runs. All eight CSVs and both PNGs matched
   the tracked references byte for byte.
3. Simulated all four policies of deadline episode 3000 and all ten arms
   of local congestion episode 6000. Moved one log aside per temporary
   campaign. Recovery reran one case in each and retained three and nine
   respectively. Subsequent analysis scheduled zero runs. The measured
   rows matched the references. These checks cover two fresh episodes.
   The remaining warning episodes used historical evidence.
4. Ran all 50 architecture cases in debug mode with four workers,
   including the ten traffic-step controls. The campaign occupied about
   190 MiB of logical storage. The direct `check.py --reuse` command
   accepted all 50 receipts and repeated the checks with zero simulations.
   Both passes generated the replay and reproduced `measurements.csv` and
   `timing.png` byte for byte. The full run started before final edits to
   runner metadata. The final script performed the analysis-only pass.
5. Ran the automotive Python tests from the repository root with
   `python3 -m unittest discover -s python/inet/automotive -p 'test_*.py'`.
   All 21 passed, including eight campaign tests covering interruption,
   corruption, changed inputs, analysis retries, calibration, locking,
   missing receipts and legacy data. Checked invalid job counts and
   conflicting modes on all three entry points. Rendered both diagrams
   and checked local links.

## Post-merge visualization check

![Domain controller Qtenv canvas showing the brake command and packet exchanges](domain-canvas.png)

The [Qtenv guide](../visualization.md) explains how to inspect the panel
shown above. The comparison below checks the simulation evidence independently
of the screenshot.

Ran [the comparison](check_visualization.py) on the merged debug build.
Each pair used run 0, seed set 0, SUMO seed 42 and two simulated seconds
in Cmdenv's fake GUI. Both sides used the same redraw settings as the
event-chain tests. The visualized network adds the scene, exchange and
brake-command panels. The checker strips the differing network root names,
matches the selected scalar values and every vector timestamp and sample,
then compares the benchmark's timing and motion measurements.

| Pair | Matched series and scalars | Observed outcome |
|---|---:|---|
| Domain | 45 | Command applied and vehicle slowed |
| DomainOutage | 45 | Gateway dropped the command |
| DomainCutSingle | 38 | Isolated actuator received no command |

All three pairs agreed. The check covers the selected model outcomes
under these configurations. It does not evaluate rendering quality or
establish equivalence for other workloads. To repeat it, run
`python3 check_visualization.py --jobs 4` in a fresh output directory
selected with `--results`, then use `--reuse` to recheck the recordings.

## Second migration and verification

The nine additional studies accounted for 5,752 historical simulations,
including the phase controls, longer clearance trials and source traces.
Reanalysis in separate output directories reproduced their 28 tables and
12 figures byte for byte. Across all twelve studies, including the deadline
audit, the total was **37 CSV files and 15 PNG figures**. The domain
canvas screenshot is separate from the generated study plots.

The fresh checks used the merged release build. For each of the eight
studies with per-trial folders, measured the selected trials, compared
each result with the original raw recordings, then moved one log aside
in the verification copy. Each resume scheduled one trial and preserved
the other results. The subsequent analysis-only pass scheduled none.

| Study | Fresh selection | Trials | Reused after one missing log |
|---|---|---:|---:|
| Risk | Episode 2000, all policies | 5 | 4 |
| Adaptive | Episode 1000, all policies | 5 | 4 |
| Resilience | Episode 0, all arms | 7 | 6 |
| Braking | Cases 0 and 7 | 2 | 1 |
| Clearance | Case 0 and extended case 0 | 2 | 1 |
| Capability | Episode 2000, all policies | 3 | 2 |
| Queueing | Episode 4000, all arms | 4 | 3 |
| Onset | Episode 5000, twelve comparisons and three traces | 15 | 14 |

These are 43 distinct trials. The other results establish repeatability
of the analysis on historical data. A complete resimulation of all studies
on the merged build remains outside this check.

### Phase sweep recovery

```mermaid
flowchart LR
    A[1800 layout runs] --> B[90 batches of 20]
    C[12 no-warning controls] --> D[12 single-run batches]
    B --> E{Log, vectors and indexes complete?}
    D --> E
    E -->|Yes| F[Reuse 101 batches]
    E -->|No| G[Rerun one control]
    F --> H[Check all 1812 runs]
    G --> H
    H --> I[Match two tables and one plot]
```

In the first reanalysis, rebuilding missing indexes from vectors exported
only four series for the two 1 ms controls. The empty brake-command series
was missing. Restoring the original indexes yielded fourteen series and
the full comparison passed. Keep the original indexes even when no events
occur. The phase configuration disables scalar recording, so metadata-only
scalar files are preserved on repair but are optional for analysis.

For an older phase campaign containing `phase.ini`, use `--resume` only
when the original setup is known to match. The runner checks completion
counts, run IDs and file presence before importing each complete batch.
The manifest lists the imported batches under `legacy_runs_unknown_build`.
The recorded build describes the recovery environment. It cannot
authenticate the earlier simulations. Future resumes verify file hashes.

Moved the index for `NoWarning100-99` aside in a verification copy.
The runner retained 101 batches and repeated the single control at 899 ms
with a 100 ms traffic step. Both tables and the plot matched the references.
A subsequent `--reuse` accepted all 102 receipts and scheduled no simulations.
A damaged 20-run batch would repeat all 20 runs because they share a log.

Run `python3 -m unittest test_experiments` here to check the catalogue,
seed sets, directory names, matched traces and phase boundaries without
starting the simulator. The repository-level automotive Python tests also
cover legacy import and version 1 receipt verification.

All four catalogue tests and 24 automotive Python tests passed. Each of
the twelve launcher entries advertised recovery, rejected zero workers and
rejected simultaneous `--resume` and `--reuse`. The original architecture
campaign passed the version 1 analysis path. The current runner reproduced
its reference table and timing plot.
