# Consolidating the vehicle experiments

The first milestone keeps the existing models, seeds and measurement checks.
It covers the architecture benchmark and two studies that share warning
calibration but use different experimental designs.

## Inventory before migration

The platform's ignored results occupied 8.5 GiB locally. The largest trees
were onset (1.7 GiB), risk and localbusy (1.1 GiB each). The checkout had
2.6 GiB free. These are measurements of one checkout. No historical run
was removed. Keep raw logs, vectors, scalars and SUMO output together.
A summary alone cannot reproduce the timing and contact checks.

| Script | Main cases | Additional cases | Reference table |
|---|---:|---:|---|
| check.py | 50 | | measurements.csv |
| phase_sweep.py | 1800 | | phase.csv |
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

## Running and comparing the three studies

Use the [platform build instructions](README.md) with the OMNeT++ and
INET environments loaded. The current campaign implementation targets
Linux, Python 3.11 or later, and shared library builds. It uses directory
locks and `ldd` to identify the linked OMNeT++ and embedded SUMO libraries.
Build debug for architecture and release for both warning studies.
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

Architecture uses seed set 0. Warning studies use 13000 plus the episode
number, shared by all arms of an episode. SUMO uses seed 42. A worker
writes `.campaign/<run>.json` atomically after the simulation returns and
all required files are nonempty. This receipt records the duration and
file hashes. Architecture requires the log, scalar and vector files.
Warning runs also require their generated configuration, routes, motion
and contacts. Vector indexes can be regenerated.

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
retain their original scientific checks and receive no retrospective
provenance. They cannot be resumed. Both modes rewrite derived products.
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

The shared runner now covers three of twelve studies. A useful next
migration is the risk study because it produces the training data used
by both warning studies. Preserve the current `risk.csv` as the comparison
reference until a separate run reproduces it.
