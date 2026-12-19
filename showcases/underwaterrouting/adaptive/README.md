# Live DBR during anchor loss and clock mismatch

The separate [adaptive networking study](NETWORK-STUDY.md) explores in-run
access decisions, relay selection and clock estimation with synthetic event
inputs. Its results are analytical and independent of the INET configurations
described below.

The [clock calibration experiment](CLOCK-CALIBRATION.md) uses two actual
ranging exchanges per anchor to estimate a responder clock-rate mismatch.
It includes matched controls for an incorrect configured rate and a
drifting responder oscillator.

This experiment reuses the runtime ranging and DBR topology in
[`underwaterranging`](../../underwaterranging/README.md). That topology stops
one anchor and later restarts it, producing intermittent fixes. `Baseline`
and `Hold` differ only in whether the relay retains up to eight observations
while it has no fix. `ClockBias` and `ClockBiasHold` repeat that comparison
with each responder clock rate assumed to be 1.01 by the initiator while the
configured clocks retain their nominal rates. The 1% mismatch is a synthetic
sensitivity choice, not a measured deployment value.

Run all four configurations with the same INET build and seed. The underlying
recorder writes ranging, estimate, and packet events to CSV. Results depend on
the simulated survey offset, topology, and observation times; they do not
measure a calibrated estimator uncertainty or establish deployment performance.

For example, after enabling the `RuntimeRoutingShowcase` feature and building
INET, run from this directory:

```sh
result_dir=$(mktemp -d)
for config in Baseline Hold ClockBias ClockBiasHold; do
    inet -u Cmdenv -c "$config" -r 0 --result-dir="$result_dir" || exit 1
done
```

A release-mode run using OMNeT++ 6.5.0, seed 0, and the 10 s horizon gave:

| Configuration | Offered | Relay forwards | Sink deliveries | Still held at 10 s |
| --- | ---: | ---: | ---: | ---: |
| Baseline | 4 | 2 | 2 | 0 |
| Hold | 4 | 4 | 4 | 0 |
| ClockBias | 4 | 0 | 0 | 0 |
| ClockBiasHold | 4 | 0 | 0 | 4 |

The two observations missed by Baseline arrived without an estimate; Hold
forwarded them after a subsequent fix. Under the clock mismatch no usable
fix appeared during this horizon: estimator events reported insufficient
observations or residuals exceeding the configured threshold. Holding alone
could not forward those observations. The four retained records had not
reached their 30 s lifetimes when the run ended. These counts describe one deterministic synthetic run,
not an estimate of reliability under deployment conditions.
