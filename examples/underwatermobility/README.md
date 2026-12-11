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
## Generate a waypoint survey

The [survey generator](../mobility/maritime/scripts/generate_survey_track.py)
accepts local waypoints as `x_m,y_m,depth_m,dwell_s` CSV rows. To replay a
20 m eastward leg, a three-second dwell and a 10 m southward leg in the
synthetic environment, run these commands from this example directory.

```sh
survey_dir="$(mktemp -d)"
cat > "$survey_dir/waypoints.csv" <<'CSV'
x_m,y_m,depth_m,dwell_s
0,0,10,0
20,0,10,3
20,10,10,0
CSV
python3 ../mobility/maritime/scripts/generate_survey_track.py \
    --waypoints "$survey_dir/waypoints.csv" --metadata data/track-metadata.json \
    --bathymetry-manifest data/manifest.json --bathymetry-csv data/depth.csv \
    --clearance 1 --speed-mps 2 --runtime-scale-exponent -9 \
    --output "$survey_dir/survey.trace"
```

Set `BonnMotionMobility.traceFile` to the generated path and use 3D playback
with node ID 0. For a dive or a surface leg, change depth between waypoints.
Use `--repeats` to repeat the pattern, including transit back to the first
waypoint. Every leg must satisfy the configured clearance. The tool reports
the local frame and effective speed of each segment.

## Prescribe motion through a current

The existing drift generator accepts the current components `vx_mps,vy_mps,vz_mps` after `time_s`. To prescribe through-water motion, append all three columns `water_vx_mps,water_vy_mps,water_vz_mps`. Each row supplies the two vectors for the interval up to the next row. The generator adds the vectors and integrates the resulting ground velocity. A positive vertical velocity decreases depth.

```csv
time_s,vx_mps,vy_mps,vz_mps,water_vx_mps,water_vy_mps,water_vz_mps
0,0,0.5,0,1,0,0
4,0,0,0,0,0,0
```

Starting at `--initial 0 0 10`, this reaches local position (4, 2, −10) m at 4 s. Use the existing `generate_drift_track.py --currents` command with the extended CSV and pass its validated coordinate CSV to `prepare_underwater_track.py` for BonnMotion playback.
