# Five ways to share an underwater channel

Two sensors transmit 192-byte observations to a shared logger.
At the higher offered load and across six matched cases, static TDMA
delivered every observation, local carrier sensing delivered 93.3%,
and FAMA delivered 85%.

```mermaid
flowchart LR
    A["📡 Sensor A"] -->|"38 or 75 m"| C["🛟 Logger"]
    B["📡 Sensor B"] -->|"38 or 75 m"| C
    A <-.->|"76 or 150 m"| B
```

The two sensors are stationary on opposite sides of the logger.
Each generated record uses the same packet size, generation time,
transmit power, 3.2 kbps rate and 25 kHz data band across all five MACs.
The three second-sender phases (1.35, 2 and 2.5 seconds) are paired
with seeds 0, 1 and 2. Two distances and two offered intervals yield
12 runs per MAC. Transmission intervals overlap in some cases.

![Delivery, delay and energy across five access schemes](doc/contention.png)

*Figure 1. Each bar averages six runs at the indicated offer interval.
The delay axis is logarithmic.*
Delay averages per-run means over runs with deliveries. Two zero-delivery
ALOHA runs at each load have undefined delay and are omitted from
that mean. Energy includes tone contention radios where present.

| MAC | Delivery at 2 s | Delay (s) | Energy (J) | Delivery at 8 s | Delay (s) | Energy (J) |
|---|---:|---:|---:|---:|---:|---:|
| ALOHA | 36.7% | 0.830 | 89.31 | 66.7% | 0.830 | 77.18 |
| CSMA | 93.3% | 1.251 | 89.20 | 100% | 1.086 | 77.20 |
| TDMA | 100% | 1.855 | 89.44 | 100% | 1.855 | 77.23 |
| FAMA | 85.0% | 71.992 | 110.76 | 100% | 11.807 | 83.47 |
| Tone | 96.7% | 51.468 | 103.28 | 100% | 8.905 | 91.64 |

TDMA assigns alternating one-second slots with a 100 ms guard to
the two sensors. It assumes synchronized clocks and a known membership.
CSMA uses no acknowledgments and senses the local channel, so overlaps
remain possible before a distant transmission arrives. FAMA uses
request, grant, data and acknowledgment frames and a bounded queue.
Tone access uses an additional contention band. These particular
settings make control exchanges a substantial part of delay under load.

The results describe a synthetic two-sender topology with favorable
geometry for hearing a competitor. Hidden terminals, mobile nodes
and clock drift require separate experiments. The 240-second horizon
includes queue draining, so energy includes long idle periods.

## Reproduce the comparison

From the activated repository root, use fresh directories.

```sh
for mode in release debug; do
    python3 tests/maritime/campaign.py "/tmp/contention-$mode" --mode "$mode" \
        --pattern 'acousticfama/(tonecomparison|contention).ini:' --jobs 4 &&
    python3 showcases/acousticfama/summarize.py --contention "/tmp/contention-$mode" \
        > "/tmp/contention-$mode.csv" || exit 1
done
python3 showcases/acousticfama/plot_contention.py /tmp/contention-release.csv
```

The summarizer checks matched offered event times, payload lengths,
unique deliveries, complete radio airtime, queue drainage and terminal
MAC dispositions. The existing ALOHA, FAMA and tone settings are reused.
CSMA and TDMA are added by [contention.ini](contention.ini).

All 60 cases passed in release and debug, and the per-run CSV summaries
were identical. The initial debug campaign was interrupted during tone
access. A fresh 12-run tone campaign supplied the complete debug results.
Only one successful result per configuration and run number enters the
comparison.
