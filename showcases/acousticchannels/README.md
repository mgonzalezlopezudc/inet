# Imported and analytical acoustic channels

Both configurations send three 204-bit observations from a stationary
sensor to a buoy 150 m above it. The analytical medium applies spreading,
Thorp attenuation and constant-speed delay. The imported medium reads a
synthetic table with separate delay and gain snapshots.

![Recorded delays and power loss at the three departures](doc/comparison.png)

The analytical control measured 100 ms and 32.869 dB for each departure.
The first two imported departures measured 100 ms and 40.458 dB. The
third measured 120 ms and 43.468 dB after the 10 s snapshot change.
All six observations reached their sinks. These are deterministic points
from one run per configuration. Variation in the imported result comes
from the prescribed table, whose values are illustrative.

## Reproduce the comparison

Run `AnalyticReplay` and `ImportedReplay` from this directory with the
importer example feature enabled. Each uses repetition 0 and seed set 0.
With OMNeT++ and the INET debug library available, use these commands
from the showcase directory.

```sh
repo="$(realpath ../..)"
for config in AnalyticReplay ImportedReplay; do
    opp_run_dbg -u Cmdenv -l "$repo/src/INET" \
        -n "$repo/src:$repo/examples:$repo/showcases" \
        -c "$config" -r 0 --check-signals=true
done
python plot_comparison.py results doc
```

The Python script uses the OMNeT++ result API and Matplotlib. It joins
three transmission starts to three reception starts in each run, in order,
and converts received linear SNIR to power loss using a 1 µW transmitter,
1 pW flat in-band noise and no overlapping transmissions. The
[source data for the figure](doc/comparison.csv) give the recorded delay
and derived loss for every observation.
