# Acoustic ALOHA and Slotted FAMA

Two stationary underwater sensors send 192 B UDP observations to the same sink on separate destination ports. The sensors are on opposite sides of the sink at the same distance. The two MAC configurations share the geometry, app workload, acoustic propagation, transmit power, queue capacity, bitrate and preamble. Each pair uses the same seed set and second-sender start time.

Run both configurations from this directory after activating the matching INET and OMNeT++ environments:

```sh
result_dir=$(mktemp -d)
for config in Aloha Fama; do
    inet --debug -u Cmdenv -c "$config" -r 0..11 --result-dir="$result_dir" || exit 1
done
python3 summarize.py "$result_dir" > "$result_dir/summary.csv"
```

Each configuration runs both 2 s and 8 s offer intervals, at 150 m and 300 m. The three paired seed sets use second-sender phases of 1.35, 2 and 2.5 s, with the first sensor starting at 1 s. The workload stops before 21 s. The 240 s observation horizon includes queue draining and is the denominator for goodput. The summary verifies empty final queues and accounts for terminal MAC dispositions.

| Interval | Range | MAC | Delivery ratio | Mean delay (s) | Goodput (b/s) | Jain fairness | Control bytes | Airtime (s) | Radio energy (J) |
|---|---:|---|---:|---:|---:|---:|---:|---:|---:|
| 2 s | 150 m | ALOHA | 0.367 | 0.893 | 46.93 | 1.000 | 0 | 15.85 | 89.39 |
| 2 s | 150 m | FAMA | 0.850 | 72.054 | 108.80 | 0.999 | 3356.7 | 35.68 | 111.31 |
| 2 s | 300 m | ALOHA | 0.367 | 0.993 | 46.93 | 1.000 | 0 | 15.85 | 89.14 |
| 2 s | 300 m | FAMA | 0.833 | 68.735 | 106.67 | 0.997 | 3255.3 | 34.75 | 110.03 |
| 8 s | 150 m | ALOHA | 0.667 | 0.893 | 25.60 | 1.000 | 0 | 4.76 | 77.19 |
| 8 s | 150 m | FAMA | 1.000 | 11.869 | 38.40 | 1.000 | 861.3 | 10.47 | 83.52 |
| 8 s | 300 m | ALOHA | 0.667 | 0.993 | 25.60 | 1.000 | 0 | 4.76 | 77.20 |
| 8 s | 300 m | FAMA | 0.889 | 10.858 | 34.13 | 1.000 | 836.0 | 9.77 | 82.71 |

Values average three per-run measurements. In each ALOHA group the 1.35 s phase yields zero deliveries. Its undefined delay and fairness values are omitted from those two averages. The paired CSV retains each run and reports undefined metrics as `nan`. Airtime sums the three radios' transmit intervals, so simultaneous transmissions contribute to both transmitters. Control bytes include the simulated MAC and PHY headers. Energy integrates the configured electrical radio demand over 240 s. These results describe the synthetic workload and model settings.

The feature `AcousticReservationMacShowcases` provides this comparison. See the [run evidence](../../doc/project/evidence/model/acoustic/reservation-comparison.md).
