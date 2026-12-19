# Estimate responder clock rate from two ranging exchanges

The initiator can estimate each anchor's clock rate during a live ranging
round. It sends two private ranging requests to the same anchor, specifying
different turnaround intervals. The responder reports the elapsed interval
in its own clock. The initiator measures the round trips with its own clock.

```mermaid
sequenceDiagram
    participant I as Initiator
    participant A as Anchor
    I->>A: Request short turnaround
    A->>I: Reply with measured short interval
    I->>A: Request long turnaround
    A->>I: Reply with measured long interval
    Note over I: Rate = change in anchor interval / change in round trip
    I->>I: Use rate to compute the second range
```

For example, if the remote turnaround increases by 0.1414 remote seconds
and the local round trip increases by 0.14 reference seconds, the estimated
remote rate is 1.01. The calculation uses elapsed times carried by the
exchange. It does not read the responder's configured oscillator rate.

The range must stay approximately constant during the pair. Both propagation
paths and local clock rate are assumed stable. Motion, multipath, timestamp
quantization and asynchronous processing can bias the difference. A small
difference between requested turnarounds amplifies timing error. The
initiator clock rate remains an input. An invalid rate produces a failed
observation. A timeout abandons the current pair and advances to the next
anchor.

Set `calibrateResponderRate = true` on a sequential initiator and
`allowRequestedTurnaround = true` on each cooperating responder. The
two default turnaround requests are 60 ms and 200 ms. The responder accepts
the requested delay only when enabled. Existing requests keep their zero
turnaround field and existing configurations keep their configured rates.
This is a private extension of the synthetic 22-byte laboratory frame.

From this directory with INET and OMNeT++ loaded, run:

```sh
python3 check_calibration.py /tmp/calibration-release
python3 check_calibration.py /tmp/calibration-debug --mode debug
```

The checked scenarios preserve four offered observations and hold records
until a depth estimate is available. The estimator maximum observation age
is 15 s in both controls to allow the extra exchanges.
The additional nonparticipating-anchor control verifies that rejected
requests time out without producing any calibration estimate.

| Anchor clock and assumption | Calibration | Shore receipts | Estimated rate |
|---|---|---:|---:|
| Rate 1.0, configured as 1.01 | Off | 0 / 4 | Configured 1.01 |
| Rate 1.0, configured as 1.01 | On | 2 / 4 | 1.0 |
| Rate 1.01, configured as 1.0 | Off | 0 / 4 | Configured 1.0 |
| Rate 1.01, configured as 1.0 | On | 2 / 4 | 1.01 |

These are deterministic seed-zero runs in both release and debug builds.
The estimated rates are within 0.000001 of the expected rate. Both
calibrated runs produced six estimates by 10 s. Extra exchanges delay the
first fix and only two observations reached shore during the horizon.
This comparison does not establish performance under clock variation or
vehicle movement.

The drifting anchors use a 101 ns nominal tick. At 1% faster drift, their
current 100 ns tick is exactly representable at the configured 1 ns
simulation resolution. With 1 ns nominal ticks, the current oscillator
rounding triggered a debug assertion at finalization in this experiment.
