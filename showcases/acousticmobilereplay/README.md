# Mobile acoustic channel replay

Two survey nodes travel east at 1 m/s on parallel tracks, 150 m apart and 10 m below the local surface. The surveyor sends a synthetic 16-byte UDP observation at 1, 6 and 11 s. Both configurations use the same positions, radios, source workload and 10 ms frame duration.

The Imported configuration binds the two version 2 tracks and replays the declared effective gain at departure. The Analytical configuration uses BonnMotion playback of those same tracks, direct propagation at 1500 m/s and the analytical acoustic loss model. The checked dataset uses a local east/south/up frame with a surface elevation of zero. Its fixture generator records the synthetic source and hashes the prepared playback bytes.

## Predict the first arrival

Subtract the two positions at the same time. Both nodes move east by the same amount, so the separation stays at 150 m. At 1,500 m/s the leading edge of the first frame should arrive at 1.100 s. Add the 10 ms frame duration to predict its trailing edge at 1.110 s. Use the same edge at each end when measuring propagation.

The [illustrated lesson](doc/index.rst) contrasts this control with a receiver moving away. Check whether each change in delay coincides with a new channel snapshot.

## Run the paired comparison

```sh
mkdir -p results
inet -u Cmdenv -c Imported omnetpp.ini
inet -u Cmdenv -c Analytical omnetpp.ini
python3 check_replay.py results
```

The verifier joins transmission and reception logs by packet name, checks the UDP sink count, and compares the recorded per-frame minimum SNIR with the independent gain and noise budget. The imported profile uses a gain of 0.00004. The analytical reference applies the configured spreading and Thorp absorption to 150 m at 11.52 kHz. Both use a 1 µW transmitter and 1 pW in-band noise.

| Model | UDP records delivered | Propagation delay | Independent power gain | Minimum and mean SNIR, linear | Offered departures above threshold |
|---|---:|---:|---:|---:|---:|
| Imported | 3/3 | 0.100 s | 0.0000400000 | 40.0 | 3/3 |
| Analytical | 3/3 | 0.100 s | 0.0005165264 | 516.5264 | 3/3 |

SNIR is constant during each isolated flat-band frame, so its frame mean equals its minimum. The reported availability covers the three offered departures. The gain difference is intentional because the imported value is synthetic. A single native debug invocation took 0.91 s for Imported and 0.95 s for Analytical, including startup and NED loading.

From the repository root, reproduce the committed input bytes in a fresh directory.

```sh
fixture_parent="$(mktemp -d)"
python3 examples/acousticchannels/scripts/generate_mobile_channel_fixture.py "$fixture_parent/dataset"
diff -r "$fixture_parent/dataset" showcases/acousticmobilereplay/dataset
```

## Generated BELLHOP comparison

![The analytical and generated channels predict nearly identical delays but different power gains.](doc/figures/gain.svg)

With the mobile replay showcase and channel importer enabled, run these
commands in this directory. The checked fixtures require no solver at run
time. Use a matching release build or substitute `--debug`.

```sh
runs="$(mktemp -d)"
for config in AnalyticFixedReplay GeneratedFixedReplay AnalyticMovingReplay GeneratedMovingReplay; do
    mkdir "$runs/$config"
    inet --release -u Cmdenv -f generated.ini -c "$config" -r 0 --result-dir="$runs/$config" || exit 1
done
python3 ../acousticchannels/plot_comparison.py --generated "$runs" --output "$runs/plots"
```

The [comparison reader](../acousticchannels/README.md) needs Matplotlib
and NumPy. Keep one run per directory, including the scalar, vector and
communication log files. The receiver is 150 m away in the fixed controls.
In the moving controls it travels from x = 150 to 155 to 160 m at 0, 5
and 12 s. Both nodes stay 10 m below the surface. The analytical medium
evaluates distance at departure. Generated replay holds the latest snapshot
at or before departure. All three offers fall on snapshot ticks.

The fixed and moving fixtures require 6 and 30 directed solver jobs
respectively, plus 28 numerical controls per generation. At 150 m the
generated delay is 100.000001 ms and the effective gain is 8.81125e-5.
The direct analytical model gives 100 ms and 5.16526e-4. The generated
model sums the two ray powers incoherently and uses the first arrival.
The [generator](../../examples/acousticchannels/README.md) gives the
qualified profile and reproduction commands.
