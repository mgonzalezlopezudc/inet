# Fixed-endpoint imported acoustic channel

This optional comparison reuses the [charted gateway](../maritimegateway/README.md)
with fixed underwater sensors and a buoy. `PairedDirect` extends the core
`DirectPathUdp` case and disables dragging of stationary nodes;
`ImportedChannel` extends it with the imported medium. Thus traffic, record
IDs, endpoint positions, receiver settings and seeds match. Neither case
uses the moving-track configuration.

The dataset is **synthetic**, not measured or calibrated. All six directed
links use power gain 0.0003 at both 9440 and 13600 Hz, linearly interpolated
in power. Delay is the Euclidean separation divided by 1500 m/s, rounded to
the nearest nanosecond; delay spread is zero. Its reference distance is 1 m,
and the gain excludes antenna effects. Endpoint coordinates are in the
synthetic east/south/up scene, with surface z=0. The domain covers departures
from 0 to 35 s and the full nominal 9440–13600 Hz signal band. No measurement
uncertainty can be inferred from these arbitrary values; they do not represent
environmental multipath or predictive fidelity. See `data/synthetic/source.txt`
and the machine-checked `manifest.json`; regenerate with
`python3 generate_synthetic.py` and validate with the U3 dataset validator.

The dataset files have SHA-256 values:

| File | SHA-256 |
|---|---|
| `manifest.json` | `1cf8c7cd155898c5afac75039ec7070237e96fc598bfd942fddd4c49d23f5f2b` |
| `links.csv` | `ea6bc4804876f6d88b7f4518fa6c668184545422be74b780328b4954614df107` |
| `source.txt` | `5093fdd7b88c6d69619feeeba47724c620dbf6cfaaded93bb0cf1ba6808ec671` |

In debug Cmdenv, five paired seeds, 0 through 4, with a 35 s run and the same
observation/drain window gave the following in every run:

| Case | Generated / unique delivered | Mean acoustic hop | Mean end-to-end | Payload goodput |
|---|---:|---:|---:|---:|
| PairedDirect | 8 / 8 | 0.971219046 s | 0.971226136 s | 20.1143 bit/s |
| ImportedChannel | 8 / 8 | 0.971219046 s | 0.971226136 s | 20.1143 bit/s |

Both cases had zero corrupt acoustic receptions, no records left queued and no
accounting drops. The results are identical across these deterministic seeds;
they do not quantify uncertainty or establish performance equivalence under
other traffic or channels. Here the imported and direct delays match by
construction. The imported gain differs from the direct-path gain of about
0.0005573 at 11520 Hz and the 142.829 m sensor-to-buoy range, but both exceed
the receiver threshold in this case. A one-metre endpoint position mismatch
was rejected during importer initialization. [U3 runtime evidence](../../doc/project/evidence/model/acoustic/imported-channel-runtime.md)
documents the independent dataset, binding and medium controls.

![Paired delivery and delay](doc/comparison.png)

From this directory, with the debug INET environment loaded:

```sh
result_dir=$(mktemp -d)
for config in PairedDirect ImportedChannel; do
    opp_run_dbg -u Cmdenv -l ../../src/INET -n ../../src:../../examples:../../showcases \
      -c "$config" -r 0..4 --result-dir="$result_dir" omnetpp.ini || exit 1
done
python3 analyze_pair.py "$result_dir" --plot "$result_dir/comparison.png" > "$result_dir/metrics.csv"
```

Plotting requires matplotlib; simulation and the numeric analysis do not.
The report uses the core gateway accounting checks, including transmission,
delivery, queue and delay-vector counts. The optional feature must also be
tested with its feature on and off as part of the project integration matrix.
