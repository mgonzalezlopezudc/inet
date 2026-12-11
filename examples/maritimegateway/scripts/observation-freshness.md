# Observation freshness and deadlines

Add a `MarineObservationRecorder` submodule to the scenario network. Set
`sourceModules` to the space-separated module paths for the source cohort
and `sinkModule` to the module path for the final `MarineObservationSink`.
Resolve the paths relative to the recorder. Use a distinct `outputFile`
for each run and set the simulation time limit beyond the observation horizon
so the recorder includes all events at that horizon.

```sh
python3 examples/maritimegateway/scripts/observation_freshness.py \
    freshness.csv --start 0 --horizon 8 --deadline 1
```

Times are in seconds. The report represents exact noninteger results as rational
strings and unavailable values as JSON null. Coverage is the fraction of the
window for which information age is defined. The area has units of seconds
squared. Timely receipts include equality at the deadline, and the matured
denominator excludes records whose deadlines extend beyond the horizon.

The recorder preserves callback order and serializes the packet during each
source or sink callback. At finish it reads the application counters that back
the `generated` and `received` scalars. The analyzer reconciles these totals
against all packet callbacks before filtering by source. It then joins the
first accepted sink records to source identities and verifies their original
bytes for deadline accounting.

An incomplete sink capture makes age unavailable. A missing source event or
failed identity join makes the deadline ratio unavailable, while a complete
sink capture still supports age. Unresolved matured records in an incomplete
deadline cohort are reported as unknown. The captured cohort can include
records generated before the measurement window, whose delivery can initialize
age at the start of the window. An opt-in dual-interface source also records a
`refused` generation when neither interface is eligible. That identity enters
the deadline cohort with no local submission.

The module fixture `MarineObservationFreshness_1.test` uses production
observation applications with controlled UDP indications. Its records are
generated at 1, 2 and 3 s. The first and third arrive at 2 and 4 s, the second is
dropped, and a duplicate of the first arrives at 5 s. With a one-second
deadline and an eight-second horizon, expect two timely receipts, one missing
record, age area 16 s² and coverage 3/4. The Python tests include truncated
traces, a wrong source identity at an unchanged count and exact warm-up and
deadline boundaries.

## Numeric workload comparison

The `NumericEverySample` and `NumericThreshold` configurations in
`examples/maritimegateway/numeric-workload.ini` share the six-reading trace,
acoustic and wired links, seed and buffered gateway. Each run produces a
separate observation capture in its working directory. Compare record
counts, freshness and deadline results using the same measurement window.
The source and gateway scalar results give the suppression counts and queue
residuals.

Run from `examples/maritimegateway`. The quoted recorder assignment is
an OMNeT++ string expression and keeps the captures with the result files.

```sh
result_dir=$(mktemp -d)
for config in NumericEverySample NumericThreshold; do
    inet --debug -u Cmdenv -f numeric-workload.ini -c "$config" -r 0 \
        --result-dir="$result_dir" \
        "--*.recorder.outputFile=\"$result_dir/$config.csv\"" || exit 1
    python3 scripts/observation_freshness.py "$result_dir/$config.csv" \
        --start 0 --horizon 14 --deadline 4 || exit 1
    python3 scripts/observation_reconstruction.py "$result_dir/$config.csv" \
        numeric-workload.csv --origin 42 || exit 1
done
```

Run reconstruction against the corresponding capture and input trace.

```sh
python3 examples/maritimegateway/scripts/observation_reconstruction.py \
    NumericThreshold-observations.csv examples/maritimegateway/numeric-workload.csv --origin 42
```

Reconstruction uses the freshest available reading at each trace tick,
including receipts at that tick. Coverage is the fraction of sample ticks
with a defined reading and MAE is the mean absolute error over those ticks.
The scalar accounting and both scripts use the measured receipt times.

The seed-0 debug run at a 14 s observation horizon and a 4 s deadline gave
the following results. Both runs had zero queued records at the end.

| Workload | Generated / unique / timely records | Offered reading payload | Mean age | Age coverage | Reconstruction coverage | MAE |
|---|---:|---:|---:|---:|---:|---:|
| Every sample | 6 / 6 / 6 | 108 B | 3.269 s | 85.49% | 4/6 | 0.775 °C |
| Threshold | 3 / 3 / 3 | 54 B | 3.604 s | 85.49% | 4/6 | 0.875 °C |

The separate configurations in `numeric-workload-power.ini` add electrical
consumers to the sensor and buoy acoustic radios. Integrating their individual
`powerConsumption:vector` values as piecewise constant power over [0,14] s
gives 8.392 J in every-sample mode and 5.596 J in threshold mode. The three
additional 0.932 s frames account for 2.5164 J at the transmitting radio and
0.2796 J at the receiving radio under the configured state powers.
