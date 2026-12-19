# Imported and analytical acoustic channels

The [refraction experiment](RAYS.md) compares straight and curved
direct paths through a linear sound-speed profile over 1 km.
The [reflection comparison](REFLECTION.md) measures the additional delay
and power loss when a surface or bottom bounce replaces the direct path.
[Scheduled listening](LISTENING.md) compares wake-up times, interrupted
receptions and receiver energy on direct and reflected links.
The [spatial noise comparison](NOISE.md) measures signal quality at two
equal-range receivers as a local source changes position and power.
The [adaptive modem experiment](ADAPTIVE.md) compares two fixed power
and rate settings with a policy driven by the previous reception.
The [packet feedback experiment](FEEDBACK.md) measures the additional
airtime and radiated energy when those measurements travel over a
reverse acoustic radio link.
The [parity experiment](CODING.md) shows how the timing of a noise
burst determines whether one extra block can save a packet.
The [magnetic induction comparison](INDUCTION.md) reuses the stationary
radio topology to test a separate short-range physical link.
The [multipath comparison](MULTIPATH.md) combines direct, surface and
bottom rays, including interference between an echo tail and the next frame.

## Stationary replay comparison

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

## Compare generated channels

Run the [fixed and moving controls](../acousticmobilereplay/README.md)
and use their common results directory as RUN_DIRECTORY.

```sh
python3 testcomparison.py
python3 plot_comparison.py --generated RUN_DIRECTORY --output NEW_DIRECTORY
```

The CSV joins application offers to radio transmissions by sequence, radio
arrivals by transmission ID and deliveries by sequence. An arrival alone
does not establish delivery. A missing delivery at 12 s counts as lost and
an age over 1 s counts as late. Power gain comes from the isolated receiver's
linear minimum SNIR times the noise-to-transmit power ratio. Overlapping
signals would invalidate that calculation. The chart compares propagation
delay and power loss. RMS spread comes from the departure snapshot and
does not extend the received signal.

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
