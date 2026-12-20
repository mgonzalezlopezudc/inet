# Maritime regression suite

The [research extension](research.md) adds precision-based stopping, full factorial sensitivity, an independent acoustic delay check, matched-input external comparisons, dataset provenance, a selectable scenario catalogue, profiling and the searchable model maturity dashboard.

Run the tutorial and multi-hop delivery checks from the INET root after building the release library and loading both OMNeT++ and INET.

```sh
source "$HOME/omnetpp/setenv" -q
source ./setenv -q
python3 tests/maritime/maritime.py tutorial integration
```

The runner prints the new output directory. Set `--output /path/to/new-directory` to keep a named run. Every direct simulation has its own directory with the actual command, Cmdenv log, input scalars and vectors, and CSV-R export. `environment.json` records the revision, local change list, requested mode and SHA-256 digest of the INET shared library. `runs.json` records each completed direct run. The scripts invoked by `extensions` and `python` keep their own logs and file conventions.

## Learning path

| Study | Required model features and inputs | Expected evidence |
|---|---|---|
| [Acoustic tutorial](../../tutorials/maritime/doc/index.rst) | AcousticNetworking for Step1. The full tutorial needs the enabled optical, power, gateway, bundle and OSG models. | Three Step1 deliveries, mean delay approximately 0.2055 s, then all 12 tutorial configurations and controls checked by the driver. |
| [Position fusion](../../showcases/underwaterranging/FUSION.md) and [waypoint navigation](../../showcases/underwaterranging/WAYPOINT-NAVIGATION.md) | SyntheticAcousticRangingExchange and RuntimeRoutingShowcase with acoustic dependencies, NumPy, supplied route and anchor geometry. | 171 runs across four checked studies. Compare pose error, uncertainty, requests and mission outcomes. |
| [Fleet autonomy](../../showcases/maritimecooperation/FLEET-AUTONOMY.md) and [adaptive docking](../../showcases/maritimecooperation/ADAPTIVE-RELIABLE-DOCK.md) | CooperativeUnderwaterNetworking with acoustic, ranging and power dependencies. Supplied scenario inputs. | 94 runs across six checkers. Task decisions, leader recovery, docking leases and energy balance. |

Build the selected release or debug library after enabling the [features](../../.oppfeatures). Run the tutorial, navigation and cooperation commands independently or in a single invocation with an output directory. The study INIs and standalone checker commands are linked in the study reports. The [metric definitions](research.md) explain aggregate results and limitations. Missing NED types generally indicate missing features or a mismatched library; verify the feature state and mode before repeating a failed initialization. Configuration errors appear in each simulation log, and membership or checker failures in the campaign or checker logs. A missing study or failed check leaves its suite summary incomplete.

Use Python 3.11 or later and the Linux shared-library build with the maritime, routing, VDES, bundles, optical, and OSG features. Use `--mode debug` for direct debug simulations and native tests. Build the matching library before each run and keep it unchanged throughout the suite. Some existing Python tests explicitly use the release or debug library regardless of this flag.

## Select checks

| Suite | Coverage and dependencies |
|---|---|
| `tutorial` | All five [tutorial steps](../../tutorials/maritime/doc/index.rst) and seven variations. Checks the acoustic propagation delay, sensitivity cutoff, queue expiry, energy, optical extinction, delivery window, original timestamps and destination expiry. |
| `integration` | [Classroom labs](../../tutorials/maritime/doc/labs.rst), contention, mobile ranging, scheduled mule offload, satellite acquisition and allocated satellite delivery to the BPv7 sink. Includes missed-contact and expiry controls. |
| `extensions` | Live depth-based routing during anchor outage and clock mismatch. Runs the JANUS wake, shared-channel ranging and access, cooperative collection, unified gateway, AIS coexistence and observatory checks with the selected mode. |
| `missions` | Synthetic modem calibration qualification and holdout tests, paired clock calibration, JANUS decoder battery cases, delivery feedback, native online acoustic access and gateway learning, and the eight paired [maritime missions](../../showcases/maritimecapstone/missions/README.md). No field recordings or pre-generated mission captures are needed. |
| `contacts` | Fourteen controlled runs of the observatory. Compare one 12 s ground contact with two 6 s contacts under a common opening delay of 0, 1, 2, 4, 6, 8 or 12 s. Closing times stay fixed. `contacts.json` records the resulting windows, transmissions, unique receipts and first sensor receipt. |
| `python` | Discovers `test*.py` in the maritime example and showcase directories plus this folder. Runs each folder separately so similarly named modules stay isolated. Requires the OMNeT++ Python dependencies, SciPy and [pyais 3.3.1](../../examples/mobility/maritime/README.md). The optional `sgp4` package enables a [reference epoch check](../../showcases/vdes/constellation/test_generate_leo_pass.py). Live NMEA tests have a separate selector. Review each log for optional dependencies and skipped cases. |
| `live` | [Live NMEA loopback](../../examples/aisnmea/test_nmea_live.py) requires a debug build, local UDP sockets and permission to trace child processes with `strace`. Set `AIS_NMEA_MULTIPART=1` for the additional long case. |
| `select` | Preview the native unit, module and protocol selections with `opp_repl`. Empty selections fail. A dry run counts selected files only. |
| `native` | Execute those selections one category at a time. The unit and module selectors include maritime families and supporting mobility and propagation tests. The protocol selector includes acoustic, acousticfama, ais, dtn, janus, maritime, ranging, underwaterrouting and vdes. Requires the compatible `opp_repl` scripts on PATH. |
| `benchmark` | Paired acoustic medium access comparisons at several sensor counts. Requires SciPy and GNU `/usr/bin/time`. |
| `scale` | AIS vessel fleet and VDE-SAT constellation scaling. Requires GNU `/usr/bin/time`. |

Run the original aggregate selection with `python3 tests/maritime/maritime.py all`. Request navigation and cooperation explicitly. Run only one native suite invocation per checkout. The native runners use their usual generated test directories and can compile test programs and support libraries. The driver passes `--no-build` for INET itself. The JSON reports distinguish expected failures from passes, and unexpected outcomes or unexpected omissions fail the command.

Run the newer mission and feedback experiments independently with `python3 tests/maritime/maritime.py missions --mode release`. The output directory contains one log per component and the saved delivery, online-access and paired-mission results. The battery and online-gateway checkers manage their own temporary results and assert native outcomes before returning.

Run the four navigation studies with `python3 tests/maritime/maritime.py navigation --mode release --jobs 5`. It expands each INI, validates campaign membership and seed metadata, then invokes its existing behavioral checker. The driver saves campaign plans, results, provenance and checker logs under the output directory, with a `studies.json` summary. The selection is opt-in. The original `all` suite retains its existing workload. Python assertions must be enabled.

Run the six cooperative vehicle studies with `python3 tests/maritime/maritime.py cooperation --mode release --jobs 5`. Fleet verification requires both task and formation campaigns, and adaptive docking includes the rounding cases with the checker's `--complete` option. Both suites can be requested together.

Compare saved integrated suite outputs with the offline command:

```sh
python3 tests/maritime/maritime.py compare --kind modes /path/to/release /path/to/debug
```

The comparison requires the matching build and input metadata, verifies complete planned membership and replays the behavioral checkers. It compares recorded scalar/statistic rows and decimal vector timestamps and values, plus relative request/transmission order in the navigation checkers. For a pinned release reference use `--kind parent`. For the targeted standalone adaptive ranging, fleet and adaptive docking campaigns use `--kind standalone`, with a bundle-level `environment.json` containing a `study_paths` mapping from study names to relative campaign directories. The current checker dependencies and the original validation inputs must be available. The comparison does not require an active INET simulation environment.

The visualization checks compare named scalar values, histogram means, and every recorded vector's ordered time and value samples at CSV-R precision 17. The pairs are Step4/Step5, MobileLocalizedVbf/MobileLocalized3d, ConstellationHandover/Constellation3d and ConstellationObservation/ConstellationObservation3d. The network prefix is removed before comparison. These checks cover measured trajectories in Cmdenv. They cannot establish rendering correctness in Qtenv or equality of unrecorded events.

The tutorial uses its published rounding precision for mean delay and battery energy. For the optical exercise, an on-axis receiver with 0.01 m² aperture at 10 m in a 20° half-angle beam from a 1 W emitter reaches 10 µW at an extinction coefficient of about 0.3273 m⁻¹. The suite tries 0.32 and 0.34 m⁻¹. The second setting loses the two optical observations and retains the acoustic one.

## Choose regression coverage

| Change | Local command from the INET root |
|---|---|
| Maritime runner or metric interpretation | `python3 -m unittest discover -s tests/maritime` |
| Acoustic tutorial | `python3 tests/maritime/maritime.py tutorial --mode release` |
| Ranging, fusion, anchor selection or guidance | `python3 tests/maritime/maritime.py navigation --mode release --jobs 4` |
| Vehicle cooperation, fleet or docking | `python3 tests/maritime/maritime.py cooperation --mode release --jobs 4` |
| Cross-domain or scheduled study verification | `python3 tests/maritime/maritime.py navigation cooperation --mode release --jobs 4` |

For model changes, also select applicable native tests and existing domain checks from the suite table. Serialize native invocations per checkout. A cross-mode study comparison requires separately built release and debug libraries and saved outputs from both modes. Keep Python assertions enabled. NumPy is required by the navigation checkers, SciPy by the paired statistical analysis, and SimPy is optional for the separate external-model comparison. A missing required package fails the relevant command; review the checker log. The optional SimPy case reports an explicit skip.

The [consolidation evidence](../../plan/evidence/maritime-consolidation.md) records local measurements. With four workers, the qualified 265-case release workload took approximately 201 s across campaign and checker phases and produced 103 MB of artifacts. The clean-checkout rehearsal completed the same study phases in approximately 164 s. The Linux build workflow prepares and caches binaries, and the unit, module and protocol workflows run their native test selections. The ten study checkers have an additional opt-in [hosted pilot workflow](../../.github/workflows/maritime-regression-pilot.yml). It runs the combined release selector on the dedicated `maritime-regression-pilot` branch, with a ten-minute study execution budget after the feature-enabled build and evidence upload. Both hosted pilots passed. The corrected job took 11 min 16 s, including 120 s for the study command. See the [pilot evidence](../../plan/evidence/maritime-ci-pilot.md) for the observed runner costs, artifact comparisons and remaining adoption decisions.

## Compare workloads and resource use

```sh
python3 tests/maritime/maritime.py benchmark scale --sizes 4 8 16 --pairs 5
```

The population sizes and seed counts are experiment choices. Each acoustic case uses [SensorFleet](SensorFleet.ned) and [the same traffic settings](omnetpp.ini). A sensor sends ten 48-byte datagrams at 5 s intervals with a random starting phase in [1, 5) s. Each application has a separate random stream. The simulation runs 60 s including a delivery drain. The two configurations alternate order for seeds 0 through `pairs - 1`. Every pair must have exactly the same per-source application departure times and payload sizes.

For each size, `paired.json` reports the two fractions of offered datagrams received by the buoy, by seed. The estimated effect is the mean within-seed difference CSMA minus ALOHA. Its pointwise 95% Student interval treats pairs as independent repetitions. With few seeds, bounded or strongly skewed outcomes can give poor interval coverage. Increase repetitions for research estimates. Timing differences between runs are host observations and have no inferred confidence interval.

The AIS scale test uses the compact moving-vessel grid with shore observation for 100 s. The satellite test generates circular trajectories and selected windows for 240 s with two vessels. It requires an acquisition on the first vessel. Satellites outside the selected pass can still contribute simulation work. These are separate workloads, so compare sizes within a family.

For all three populations the runner records simulation duration, final event number, elapsed wall time and peak resident memory in KiB. Timing covers process startup, NED loading, simulation and result writing. It excludes pass generation and CSV export. Keep the environment and background load stable for runtime comparisons. The suite does not replace existing fingerprint, statistical or chart baselines.
