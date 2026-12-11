# Synthetic underwater tracks

The [showcase](../../showcases/underwatermobility/README.md) uses this
3×3 synthetic grid and prepared BonnMotion traces. In `data/manifest.json`,
the first pixel centre is (50,50) m, the spacing is 100 m and rows run south.
The extent is [0,300) m on both axes. Values in `depth.csv` are metres below
the surface, while trajectory z is the negative of depth. The chart is a
visualization of those same cells, not a substitute for numeric validation.

From the repository root, regenerate the three tracks and chart as follows:

```sh
scripts=examples/mobility/maritime/scripts
data=examples/underwatermobility/data
python3 "$scripts/generate_drift_track.py" --currents "$data/currents.csv" \
  --metadata "$data/track-metadata.json" --initial 50 50 20 \
  --output "$data/drift.csv" --runtime-scale-exponent -9 \
  --bathymetry-manifest "$data/manifest.json" --bathymetry-csv "$data/depth.csv" --clearance 1
for name in track vertical drift; do
  python3 "$scripts/prepare_underwater_track.py" --input "$data/$name.csv" \
    --metadata "$data/track-metadata.json" --output "$data/$name.trace" \
    --runtime-scale-exponent -9 --bathymetry-manifest "$data/manifest.json" \
    --bathymetry-csv "$data/depth.csv" --clearance 1
done
python3 examples/underwatermobility/render_chart.py
```

Chart generation requires numpy and matplotlib; the normal simulation and
track preparation do not. To render a cross-section along the survey track:

```sh
python3 "$scripts/plot_underwater_transect.py" --manifest "$data/manifest.json" \
  --depth-csv "$data/depth.csv" --start 50 50 --end 250 150 \
  --track "$data/track.csv" --output /tmp/underwater-transect.png
```

The fixed sensor's depth must be checked as well; it is 100 m in the 120 m
cell. Bathymetric constraints are checked offline before the trace is loaded,
and the preflight cannot prevent a separately edited trace from violating them.
The survey waypoints are prepared values, not recorded observations.
