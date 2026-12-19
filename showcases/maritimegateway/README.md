# Charted underwater monitoring

[Shore feedback and scheduling](FEEDBACK.md) compares ten cases with
confirmed freshness, source classes, retries and contact deadlines.

Two underwater sensors send timestamped records to a surface buoy. The buoy forwards each accepted record over a separate Ethernet link to shore. The vessel provides surface context on the chart.

The [coastal observatory comparison](SurfaceObservatory.md) runs the same acoustic workload over independent wired UDP and VDE-TER surface paths.

Run `inet -u Cmdenv -f survey-collection.ini` here to collect three temperature observations over the acoustic link while the survey vehicle follows the prepared waypoint mission. The bottom sensor stays at 30 m depth and the vehicle passes 20 m above it. The fixture records unique observations and their source-to-sink delay.

| Configuration | Change from the direct-path control |
|---|---|
| `DirectPathUdp` | Fixed sensors with separated acoustic arrivals |
| `ContendedAcoustic` | The second sensor starts 200 ms after the first. The equal-power acoustic frames overlap at the buoy. |
| `BufferedSurface` | The same acoustic arrivals reach the buoy, which can use its shore link from 20 s to 34 s. |
| `ChartedMobility` | The survey sensor follows the U5 synthetic track. The second sensor remains stationary. |

![Delivered observation records and mean delay by configuration](doc/comparison.png)

The chart uses the [prepared synthetic bathymetry and track](../../examples/underwatermobility). Its upper-left corner is the origin. East increases rightward and south downward at 1 pixel per metre. The survey sensor starts 20 m below the surface and reaches 30 m depth at the second waypoint. The bathymetry constrains offline track preparation. The acoustic link uses direct-path propagation with a threshold receiver.

Run the four cases from this directory with the INET environment loaded:

```sh
result_dir=$(mktemp -d)
for config in DirectPathUdp ContendedAcoustic BufferedSurface ChartedMobility; do
    inet -u Cmdenv -c "$config" -r 0..4 --result-dir="$result_dir" || exit 1
done
python3 analyze_gateway.py "$result_dir" --plot doc/comparison.png \
    --records "$result_dir/records.csv" > "$result_dir/metrics.csv"
```

In Qtenv, `ChartedMobility` shows the survey start and the planned track as a static overlay. The position vectors record actual movement in the simulation. The [verification record](../../doc/project/evidence/model/acoustic/gateway-results.md) gives the measured hop delays, counts and configuration limits.
