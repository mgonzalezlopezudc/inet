# Synthetic static range measurements

The generator writes precomputed observations from one static laboratory fixture. A replay consumer receives typed distances, validity flags, reference IDs and integer simulation timestamps grouped by tick. The fixed truth position is private to the generator.

```sh
python3 examples/syntheticacousticranging/generate_range_fixture.py /tmp/static-lab-exact.csv
python3 examples/syntheticacousticranging/generate_range_fixture.py /tmp/static-lab-biased.csv --seed 7
python3 examples/syntheticacousticranging/compare_range_fixtures.py /tmp/static-lab-exact.csv /tmp/static-lab-biased.csv
python3 -B -m unittest discover -s examples/syntheticacousticranging -v
```

Each generation command creates a new file. Supplying a seed adds a positive error between 0.01 and 0.03 m. Replay is deterministic and draws no random values.

Use the frame ID `static-lab` and reference IDs `origin`, `east`, `south` and `up` with `load_trace`, then pass its immutable output to `replay_ticks`. Each replay iteration yields a timestamp in nanoseconds and all observations at that timestamp. See the [fixture geometry and validation contract](../../doc/project/evidence/model/acoustic/ranging-measurement-design.md).

Pass the same validated observations to `estimate_static_position.replay_estimates` to evaluate the four-reference fixture. Supply an inclusive horizon and a positive age limit in nanoseconds. The estimator reports status, the newest usable observation time and, for a valid result, the estimated position. It reports the RMS fit residual when available. Run with an age limit of 10 ns and horizon of 16 ns to see the estimate age out after the last input.

The comparison command uses that age limit and horizon. Its CSV reports one row per evaluation, including the distance error evaluated against the fixture position after estimation. The exact trace gives zero error and residual at 0 and 5 ns. With seed 7 the two biased estimates remain valid and show nonzero error and residual. Both traces become insufficient at 16 ns and leave the residual and error fields blank.

## Position error across seeds

The figure compares the exact control with 32 synthetic traces generated
using seeds 0 through 31 and the same four tank references. Each seeded
trace supplies one estimate at 0 ns and one at 5 ns. Each curve therefore
uses 32 estimates at a single tick. The two curves share the same seeds.
Range errors are uniformly distributed between 10 and 30 mm by
construction.

![Cumulative position error and fit residual distributions at 0 and 5 ns, with the exact control at zero](range-error-distribution.png)

The median position errors were 15.907 mm at 0 ns and 16.629 mm at 5 ns.
The corresponding median RMS fit residuals were 23.102 mm and
22.086 mm. All 64 noisy estimates were valid. At 16 ns every trace,
including the exact control, returned insufficient observations.
These results describe the synthetic bias model and lab geometry.

With Matplotlib installed, run the plot script from the repository root.

```sh
python3 -B examples/syntheticacousticranging/plot_range_seed_sweep.py /tmp/range-error-distribution.png
```

## Replay in OMNeT++

With the `SyntheticAcousticRanging` feature enabled, run
`inet -u Cmdenv` from this directory. The supplied XML replays the
exact fixture and records two observation groups. To replay a new trace,
validate and convert it with the exporter, then select the generated XML.

```sh
run_dir=$(mktemp -d)
python3 generate_range_fixture.py "$run_dir/biased.csv" --seed 7
python3 export_range_replay.py "$run_dir/biased.csv" "$run_dir/biased.xml"
inet -u Cmdenv --result-dir="$run_dir" \
    "--*.replay.trace=xmldoc(\"$run_dir/biased.xml\")"
```

`SyntheticRangeReplay` emits one `observationGroup` signal at each
recorded nanosecond tick. A listener receives a
`SyntheticRangeObservationGroup` with the frame, timestamp and all
present observations ordered by reference ID. An observation with
`valid=false` explicitly marks an unavailable reference. A missing
reference has no entry in that group. The module validates every group
before scheduling replay and exposes neither solver truth nor a radio.
The position estimator and age analysis are the offline commands above.
