# Acoustic ALOHA and CSMA comparison

Two collocated sensors send 72-byte UDP payloads to a receiver 150 m away.
The acoustic bitrate is 1 kbps and the direct-path propagation speed is
1500 m/s. Both profiles use the same host geometry, transmit power, noise,
offered intervals and initial application start times. ALOHA uses the
23-byte AckingMac header. CSMA uses the existing 17-byte CsmaCaMac header
and 4-byte computed FCS. Their radio preamble and header are identical.
The sources send periodically until 90 s, and the simulation runs to 120 s
to allow the queues to drain. Two dedicated RNG streams select their initial
send times. The default RNG is available for CSMA access decisions.

Run all 60 configurations in this directory with both acoustic networking
and Power features enabled.

```sh
inet --debug -u Cmdenv -f omnetpp.ini -c Aloha -r 0..29
inet --debug -u Cmdenv -f omnetpp.ini -c Csma -r 0..29
python3 analyze.py results --output analysis
```

The analysis script requires matplotlib and scipy. It checks matching source
start times and offered packet counts for every seed and interval. It writes
`summary.csv` and `comparison.png`. There are ten repetitions for each
profile and interval. Error bars are two-sided 95% Student-t intervals across
replications. Packet delivery is delivered divided by generated packets.
Offered load uses the 90 s sending period. Goodput uses the full 120 s
observation and drain interval. Delay percentiles are computed per run before
averaging across replications. Access wait measures application generation to
MAC departure, including queueing and CSMA backoff. Queue wait is also
recorded separately in the CSV. Electrical energy integrates each host's
power vector over 120 s and is divided by the total delivered payload bytes.
Zero-delivery runs have undefined delay and energy per delivered byte, so
the CSV records the number of defined replications for every metric.

The [comparison plot](doc/comparison.png) and [summary data](doc/summary.csv)
contain the six groups shown below.

The power values are synthetic. Radio byte serialization is disabled in this
comparison so that application creation-time tags remain available to the
delay statistic. The CSMA MAC still computes its FCS, and IPv4 and UDP use
computed checksums. The example uses deterministic periodic traffic after
the initial draw. A particular pair of phases can therefore overlap on every
period, and these results describe this workload and geometry.

One debug run with OMNeT++ 6.5.0 at revision
`f3c7037508d3de6118de629f0e7204e58796ce07` plus the current acoustic
networking changes produced the following means. The `±` value is the 95%
interval half-width. Delay and energy columns show their number of defined
runs in parentheses.

| Profile | Interval | Offered bit/s | Delivery ratio | Goodput bit/s | Delay p95 s | Access wait s | Queue drops | J / delivered byte |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| ALOHA | 10 s | 115.2 | 0.300 ± 0.346 | 25.9 ± 29.9 | 1.28 ± 0.00 (3) | 0.00 ± 0.00 | 0.0 ± 0.0 | 0.046 ± 0.000 (3) |
| CSMA | 10 s | 115.2 | 1.000 ± 0.000 | 86.4 ± 0.0 | 2.20 ± 0.36 (10) | 0.45 ± 0.17 | 0.0 ± 0.0 | 0.046 ± 0.000 (10) |
| ALOHA | 5 s | 230.4 | 0.300 ± 0.346 | 51.8 ± 59.7 | 1.28 ± 0.00 (3) | 0.00 ± 0.00 | 0.0 ± 0.0 | 0.032 ± 0.000 (3) |
| CSMA | 5 s | 230.4 | 1.000 ± 0.000 | 172.8 ± 0.0 | 1.98 ± 0.32 (10) | 0.35 ± 0.15 | 0.0 ± 0.0 | 0.032 ± 0.000 (10) |
| ALOHA | 2 s | 569.6 | 0.004 ± 0.004 | 1.9 ± 1.8 | 1.28 ± 0.00 (4) | 0.00 ± 0.00 | 0.0 ± 0.0 | 2.068 ± 0.086 (4) |
| CSMA | 2 s | 569.6 | 0.682 ± 0.042 | 291.4 ± 17.7 | 10.13 ± 2.36 (10) | 3.43 ± 0.75 | 0.1 ± 0.2 | 0.033 ± 0.002 (10) |

The lower-load ALOHA confidence intervals are wide because seven repetitions
delivered no packets. The 2 s offered load varied slightly with the random
start time. Simulation outputs for this run were retained at
`/tmp/acousticnetwork-comparison-final`.
