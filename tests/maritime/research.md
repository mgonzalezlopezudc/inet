# Maritime research validation

The research runner extends the [maritime regression suite](README.md) with reproducible parameter studies and an evidence inventory. The following commands run from the INET root after building the selected library. The observed environment used OMNeT++ 6.5.0 and Python 3.14.4 on Linux x86-64.

```sh
source "$HOME/omnetpp/setenv" -q
source ./setenv -q
work=$(mktemp -d)
python3 tests/maritime/research.py catalogue > "$work/catalogue.json"
python3 tests/maritime/research.py sensitivity "$work/sensitivity"
python3 tests/maritime/maritime.py benchmark --sizes 4 8 --pairs 200 \
    --minimum-pairs 20 --precision 0.3 --output "$work/precision"
python3 tests/maritime/research.py smoke "$work/smoke" \
    --match '^(showcases/acoustic/omnetpp.ini:FixedNoise|showcases/janus/omnetpp.ini:WakeExchange)$'
```

### Select and run scenarios

The catalogue identifies INI files and the configurations declared within them, including locally declared General sections with a network. It omits sections explicitly marked abstract. This is a static inventory, so the active OMNeT++ configuration loader remains authoritative for includes, network resolution, feature state, and parameter inheritance. `smoke` selects by regular expression over `relative-ini-path:configuration`. Each selected case executes run 0 at seed 0, with a one-second simulation horizon and a 120-second wall clock limit by default. Change these with `--horizon` and `--timeout`. With `--full`, the simulator uses the configured horizon. A failed initialization, execution or timeout fails the command and remains visible in `smoke.json` with its corresponding log.

The existing suite provides packet-level behavioral checks of tutorial, integrations and extensions. The catalogue runner broadens the selectable execution coverage. A successful smoke run establishes that the case initializes and runs over the selected horizon.

Use `--match . --first-per-ini` to select one representative configuration per discovered INI. The selector prefers the first named configuration over General when both match. This avoids incomplete common sections that expect named overrides. Review failures and timeouts in their logs. Some scenarios need staged inputs or enabled model features. Remove the representative option to execute every matching declaration. The scheduled observation recorder enforces a complete offered workload during finalization, so select that showcase separately with `--full`.

### Interpret navigation, energy and delivery metrics

Each reported value has a defined observation window and population. Use the
study checker to reconstruct or validate the observations before aggregating
them. Keep the configured simulation horizon even when the mission finishes
earlier. Changing it changes which exchanges or deliveries can be observed.

| Metric | Measurement and unit | Window and denominator |
|---|---|---|
| 3D position RMSE | Square root of the mean squared Euclidean distance between recorded fusion position and simulated truth, in metres. The three estimate and truth coordinates must share a frame and matching sample timestamps. | One value per run, over the recorded estimate samples. In the 40 s fusion and anchor studies the continuously operating filter records 161 samples at 0.25 s spacing. The outage summary selects timestamps in [12 s, 24 s). An estimator interruption leaves an explicit gap. Reject missing or misaligned samples when the expected schedule calls for them. |
| Requests before completion | Count recorded endpoint `requestAnchor` events. | Count requests with timestamps at or before the final waypoint acceptance. For incomplete missions use the configured horizon and label the mission incomplete. |
| Range outcomes | Count published sensor `rangeValid` observations equal to 1 (valid) or 0 (failed). | For a sequential ranging workload, report requests, published valid and failed outcomes and requests without an outcome at the horizon. An unresolved exchange can still be pending or may have been canceled. The count alone cannot identify its cause. |
| False waypoint acceptance | Count controller acceptance events whose independently evaluated true position exceeds the configured tolerance (1.1 m in the waypoint study, with its checker numerical tolerance). | The fraction uses accepted waypoints as denominator. Zero acceptances give an undefined fraction. Report both counts and the number of incomplete missions. A pooled event fraction differs from an average of per-run fractions. |
| Mission completion | Time of the last required waypoint acceptance, or the docking survey completion transition, in simulation seconds. | Completion time is undefined for incomplete runs. Completion rate counts every attempted run, including incomplete ones. A completion-time mean over completed missions needs its completed-run denominator. |
| Energy consumption | Integrate the piecewise-constant modeled power demand in watts over simulation seconds to obtain joules. The docking checker reconstructs hotel/propulsion demand and compares it with recorded radio and storage power. | Integrate over the full run including waits, interruptions and idle intervals. Report consumed and generated energy separately, and check the residual storage capacity with its saturation bounds. Initial minus final capacity measures net depletion, which can differ from gross demand when charging occurs. |
| Unique delivery | Count valid first shore arrivals by source ID and sequence; extra byte-identical copies are duplicates and conflicting copies are invalid. | For delivery fraction divide by generated observations, including refused or expired records. Use the sink observation and trace totals, not gateway handoffs, bundle submission or receipt confirmation. Zero generated observations give an undefined fraction. |
| Age at receipt | At first valid arrival subtract the original observation creation timestamp from the shore arrival time, in seconds. | Average only unique received observations, and report how many were received and generated. Preserve the observation's embedded creation time across all forward bearers. A missing receipt has no observed age. |

Navigation measurements are computed by the [fusion checker](../../showcases/underwaterranging/check_fusion.py),
[adaptive ranging checker](../../showcases/underwaterranging/check_adaptive_fusion.py),
[waypoint checker](../../showcases/underwaterranging/check_waypoint_navigation.py)
and [anchor checker](../../showcases/underwaterranging/check_anchor_selection.py).
The [energy checker](../../showcases/maritimecooperation/check_energy_shared_dock.py)
integrates the recorded and reconstructed power steps. The [observatory reader](../../showcases/maritimecapstone/observatory.py)
joins wire identity and first shore receipt to independently recorded sink
delays. The [gateway receipt checker](../../showcases/maritimegatewayvde/unified/check_receipts.py)
also verifies the confirmation deadline and receipt-related counters.

For further analysis, `mission_outcomes` in [research.py](research.py)
aggregates the existing waypoint summaries (accepted, outsideTolerance and
missionTime). `range_outcomes` summarizes the request count and published
binary validity observations. These helpers retain unresolved and incomplete
outcomes. For statistical comparisons, first reduce each run to the metric of
interest, then use `paired_differences` with the two seed-to-metric mappings.
It rejects unmatched keys and missing/nonfinite values. Pass those differences
to the existing `interval` function in [maritime.py](maritime.py) for the
fixed-size Student interval. Neither packets nor samples within a run supply
additional independent repetitions. A zero-variance set yields a degenerate
sample-based interval; it does not establish zero variability under other
scenarios.

The following examples were reproduced from the consolidation's recorded
release results at seed 0.

| Configuration | Independently checked or calculated result |
|---|---|
| Guarded waypoint | Four acceptances, zero outside tolerance, completion 27.0 s, 43 requests through completion, estimated-position RMSE 0.368799 m over 60 s. Over the full run 94 requests yielded 93 valid observations, zero failed publications and one request without an outcome. |
| EnergyMission | Survey completion 32.855089315 s; modeled gross consumption 61.375978 J including 2.313720 J radio consumption; generated 48 J; residual 16.624022 J at 40 s. |
| ReturnTight | One unique delivery, zero timely confirmations, one ignored late receipt. Creation at 63 s and delivery at 64.00000701 s give an observation age of 1.00000701 s. The subsequent UDP confirmation deadline is a separate metric. |

### Stop paired experiments at specified precision

Each ALOHA/CSMA pair uses identical per-sensor offers. The benchmark alternates simulator order by seed. The paired response is the CSMA delivery fraction minus its ALOHA counterpart. Each seed contributes one difference in [-1, 1].

The fixed-size benchmark uses the existing Student interval. When `--precision` is supplied, the runner uses Hoeffding's inequality with a union bound over all possible sample sizes from the minimum through the maximum and all requested sensor counts. If there are $L$ planned looks across those groups, the untruncated half-width is

$$h_n = \sqrt{\frac{2\ln(2L/0.05)}{n}}.$$

This conservative simultaneous interval permits stopping at any planned look when its half-width is within the requested tolerance. The coverage argument assumes independently sampled seed-level pairs and a fixed experiment design. The interval is intersected with [-1, 1]. The stopping rule uses its untruncated half-width. Large sample sizes may be necessary. The JSON reports whether the target was reached. It also retains individual pair values for inspection.

An illustrative coarse target of 1, minimum 10 and maximum 20, at four sensors stopped at 13 pairs. The half-width was 0.968. A three-pair maximum with the same target exhausted its budget at a half-width of 1.709. These experiments verify both control paths, and their precision targets are deliberately too coarse for meaningful performance conclusions.

### Full factorial sensitivity and an independent physical check

The sensitivity study runs the actual tutorial Step1 network across 12 combinations. This is a stationary single sensor at depth 15 m, with a buoy at the surface. The source offers three 48-byte application datagrams. Horizontal distance takes values 20, 1,000 and 3,000 m, constant sound speed 1,450 and 1,550 m/s, and receiver threshold −130 and −80 dBm. These are synthetic inputs chosen to exercise the receiver cutoff.

All six low-threshold controls delivered all three packets. At −80 dBm, both speed choices delivered all packets at 20 and 1,000 m, and none at 3,000 m. For the six full-delivery low-threshold controls, the independent geometric travel delay is $\sqrt{d^2+15^2}/c$. Subtracting it from measured application delay leaves a fixed packet overhead of approximately 0.1888 s, with a spread of 0.48 ns. This checks propagation delay changes while canceling constant packet serialization overhead.

| Horizontal distance | Sound speed | Mean delay at −130 dBm | Deliveries at −80 dBm |
|---:|---:|---:|---:|
| 20 m | 1,450 m/s | 0.206041379 s | 3/3 |
| 20 m | 1,550 m/s | 0.204929032 s | 3/3 |
| 1,000 m | 1,450 m/s | 0.878532754 s | 3/3 |
| 1,000 m | 1,550 m/s | 0.834033867 s | 3/3 |
| 3,000 m | 1,450 m/s | 2.257791379 s | 0/3 |
| 3,000 m | 1,550 m/s | 2.124308064 s | 0/3 |

Variance decomposition uses the entire balanced grid under an explicitly uniform distribution over the selected levels. Range accounts for 40% of the delivery-fraction variance, receiver sensitivity for 20%, and their interaction for 40%. Sound speed accounts for zero delivery variance in this grid. These are exact grid summaries at seed 0. They do not establish deployment distributions or statistical effects under random channel conditions.

The fixed two-vehicle cooperative collection experiment also supports independent motion and power checks on its result files.

```sh
python3 tests/maritime/research.py collection-controls "$previous_run/collection"
```

Use the collection results from the `extensions` suite. A constant 2 m/s trajectory with an immediate reversal at the destination predicts every recorded horizontal position from time alone. The code checks the full path, including the return to depot. Across 108 west and 147 east vehicle samples, maximum errors were 7.1 × 10⁻¹⁵ m and 5.0 × 10⁻¹⁴ m. The 3 W drive load over respective 10 and 14 s round trips predicts 30 and 42 J. Subtracting the RadioOnly and NoCharge battery levels reproduced these amounts within 6 µJ. Comparing Cooperative with NoCharge reproduced replenished energy within 2 µJ. This check is independent of the mission planner and deliberately tied to the original fixed geometry and constant-load fixture.

### Matched external simulator comparison

The sensitivity JSON contains the workload descriptor, effective recorded PHY settings with units, and one row per factor combination. An independent simulator can produce the same schema with its simulator identity, implementation provenance and outcomes. Preserve the full workload description, including the topology, protocol profile, packet offers, physical parameters, units and seed. Report the integer number received and the mean delay in seconds, or null when no packet arrived.

```sh
python3 tests/maritime/research.py compare \
    "$work/sensitivity/sensitivity.json" reference-external.json > "$work/comparison.json"
```

The comparator rejects differences in descriptors, missing and duplicate cells, impossible reception counts and invalid delays. It records per-setting delivery-count differences and mean-delay differences when both simulators receive packets. Common descriptors are a necessary check of matching inputs. Independently validate the external model's mapping to the descriptors.

The independent [SimPy event model](simpy_link.py) consumes only the common workload descriptor. It schedules three source events and subsequent packet arrivals, using a stationary direct-path model with nominal center-frequency absorption and spreading, total band power, a sensitivity and SNIR threshold, and the configured packet serialization time. The 48-byte payload, 20-byte IPv4 header, 8-byte UDP header, 23-byte ACKing MAC header and 96-bit PHY header sum to 888 bits. At 10 kbit/s plus a 0.1 s preamble, airtime is 0.1888 s. The external model calculates this independently of the observed INET delay.

```sh
python3 -c 'import json,sys; print(json.dumps(json.load(open(sys.argv[1]))["workload"]))' \
    "$work/sensitivity/sensitivity.json" > "$work/common-workload.json"
python3 tests/maritime/simpy_link.py "$work/common-workload.json" "$work/simpy.json"
python3 tests/maritime/research.py compare \
    "$work/sensitivity/sensitivity.json" "$work/simpy.json" > "$work/simpy-comparison.json"
```

In the repeated 12-case native release grid, SimPy 4.1.1 reproduced all 12 reception counts. Across the ten cases with successful receipts, the largest absolute mean-delay difference was 0.365 ns. The remaining two cases had zero deliveries in both simulators. The two simulators share the physical approximation for geometric spreading and Thorp absorption. The external model exercises different event scheduling and separately implemented equations. It omits INET's detailed dimensional radio representation, protocol interactions, interference between transmitters, motion, and multipath. Agreement establishes numerical behavior in this stationary single-link fixture.

### Reproducible datasets and evidence dashboard

```sh
python3 tests/maritime/research.py manifest "$work/sensitivity" \
    --origin "Synthetic tutorial acoustic sensitivity" --license "Project-generated results" \
    --version "1" sensitivity.json environment.json > "$work/manifest.json"
python3 tests/maritime/research.py verify "$work/sensitivity" "$work/manifest.json"
python3 tests/maritime/research.py dashboard "$work/maturity.html"
```

For a calibrated dataset, add the frozen design or calibration record to the file
list and identify it with `--calibration design.json`. Its digest is then checked
alongside the data. A change to the design invalidates the original manifest.

The manifest records relative paths, file lengths, SHA-256 digests, version, origin and the supplied license description. A change to a listed artifact fails verification. Include all files required for the intended evidence bundle. The manifest does not determine legal rights or independently authenticate provenance. `environment.json` records the build digest, revision, working-tree state, feature-state digest, Python version and detected Python packages. The sensitivity and smoke commands verify the library digest at completion as well. Use [requirements-research.txt](requirements-research.txt) to reproduce the experiment dependencies at their observed versions in a compatible new environment. The OMNeT++ build, INET library and optional solver remain separately controlled dependencies. The lock lists the experiment libraries and their Python dependencies, excluding unrelated tools from the development environment. The dashboard renders the [current maturity inventory](../../plan/pending/maritime-inventory.md) with a text search over descriptions and limitations.

The package list was installed into a clean Python 3.14.4 virtual environment on Linux x86-64 using binary wheels. All 23 pinned packages installed at the specified versions. `pip check` reported no broken requirements and all ten research/unit tests passed inside that environment, including SimPy.

```sh
python3 -m venv "$work/python"
"$work/python/bin/python" -m pip install --only-binary=:all: -r tests/maritime/requirements-research.txt
"$work/python/bin/python" -m pip check
"$work/python/bin/python" -m unittest discover -s tests/maritime -v
```

### Scale and profile

Run the existing `scale` suite for vessel and satellite counts up to 128 and `benchmark` for sensor fleets. Each run records simulated time, final event count, wall time and peak resident memory. The host can affect elapsed time.

```sh
python3 tests/maritime/research.py profile "$work/sensitivity" > "$work/parser-profile.json"
```

This profiles CSV-R parsing separately from simulator time. I replaced per-row dictionary allocation in Results with positional CSV access and verified identical attributes and recorded values across 46 saved native exports. Seven alternating passes over the identical cached exports gave a median 1.332 s for the previous dictionary implementation and 0.850 s for the positional implementation, a 36% reduction in parsing time. Other workloads on the shared machine were active, so this is a measured helper-level estimate. It is not an end-to-end simulation speedup.

### Verification record

| Check | Result |
|---|---|
| Python tests in this directory | 10 passed in the clean pinned environment |
| Native sensitivity grid | 12 release runs passed |
| Collection mobility and energy oracle | 255 position samples and four energy comparisons passed on saved release outputs |
| Catalogue representatives | 53 release configurations passed, one-second horizon, plus the 40 s scheduled observation case (54 native INIs) |
| Mission integration suite | Per build, 43 simulations passed, five invalid configurations were rejected and nine synthetic calibration tests passed |
| Precision stopping | 13 matched pairs before early stop, three pairs for the budget-exhaustion control |
| CSV-R parser comparison | Exact metadata and values on all 46 saved exports |
| Dataset manifest | Creation and verification passed, altered data rejected in unit test |
| External comparator | SimPy reproduced all 12 native receipt counts and mean delays to within 0.365 ns |

The first broad smoke campaign tried one configuration per discovered INI (including General). Of 53 representatives, 49 passed at a one-second horizon. Acoustic modem, swarm and live propulsion General sections lacked required parameters, which their named configurations supply. ScheduledObservation NoRelay reached the imposed one-second limit and its recorder rejected the incomplete offered workload. I changed representative selection to prefer named configurations. All 52 short checks and the separate configured-horizon NoRelay check passed.

After adding the native maritime missions INI, I repeated the representative selection over all 54 discovered INIs. Each of the 53 short checks passed, including StormFixed, and the 40 s NoRelay run passed separately. Both catalogue runs used the same release library (SHA-256 `656c5e8fe748cea6bc735ce74e76a0744cec8624cb4d33d91c10cadd97d3b457`). Showcase guides that refer to scenarios in examples or separate tools remain covered by their own regression paths. The full maritime regression suite remains the complementary behavioral check. The external comparator and evidence dashboard run on ordinary Python without INET.

The `missions` suite ran five JANUS battery cases, five clock calibration cases, eight delivery feedback controls, five online access cases, four online gateway cases and 16 paired mission cases in release and debug builds. It also tested an invalid delivery report configuration, a sub-tick observation epoch and three invalid feedback settings, and ran nine synthetic modem calibration unit tests. Every check passed.

```sh
python3 tests/maritime/research.py smoke "$work/representatives" \
    --match '^(?!showcases/scheduledobservation/)' --first-per-ini --timeout 20
python3 tests/maritime/research.py smoke "$work/scheduled" \
    --match '^showcases/scheduledobservation/omnetpp.ini:NoRelay$' --full --timeout 30
python3 tests/maritime/maritime.py missions --mode release --output "$work/missions"
```
