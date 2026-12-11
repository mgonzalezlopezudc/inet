# Charted maritime observation gateway results

> **Kind:** reference · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [U6 maritime integration plan](../../../../../plan/pending/u6-maritime-integration.md), [underwater environment results](environment-results.md)

The [charted gateway](../../../../../showcases/maritimegateway/README.md) ran four configurations for five matched seeds, 0 to 4, using OMNeT++ 6.5.0 and the integrated INET debug library. Each sensor generated four 11-byte observations. All sources finished generating by 19 s. The accounting window extends to 35 s to include drain time. All counts in the table are per run. Each row reproduced exactly across the five seeds because the modeled traffic, geometry and threshold decisions are deterministic.

| Configuration | Generated | At buoy | At shore | Peak buoy queue | Payload goodput over 35 s (bit/s) | Mean acoustic hop (s) | Mean queue wait (s) | Mean surface hop (µs) | Mean end-to-end delay (s) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| DirectPathUdp | 8 | 8 | 8 | 1 | 20.114 | 0.971219 | 0 | 7.09 | 0.971226 |
| ContendedAcoustic | 8 | 0 | 0 | 0 | 0 | — | — | — | — |
| BufferedSurface | 8 | 8 | 8 | 8 | 20.114 | 0.971219 | 12.028781 | 7.09 | 13.000007 |
| ChartedMobility | 8 | 8 | 8 | 1 | 20.114 | 0.951142 | 0 | 7.09 | 0.951149 |

In all 20 runs, the two source MACs sent eight frames. In each contention run, the buoy MAC discarded four incorrectly received frames. The other four frames did not reach the buoy application while the receiver was contending with the concurrent receptions. In the successful cases, the sink had eight unique IDs and no duplicates or conflicts. All configurations drained with zero records left queued and no application overflow, expiry or socket errors.

The [analysis script](../../../../../showcases/maritimegateway/analyze_gateway.py) checks counters independently at both sources, the buoy MAC, the buoy application and the shore sink. It pairs ordered submission and delivery vectors over the one FIFO and point-to-point Ethernet path. It subtracts the queue wait and surface transit from each end-to-end sample to recover source-to-buoy delay. The `--records` option exports individual hop, queue and end-to-end samples. Buffered end-to-end samples span 8.000007 to 18.000007 s. The five matched repetitions check determinism. The scenario has no stochastic population for confidence intervals.

The first debug runs exposed a configuration wildcard that created a second stationary mobility module inside each antenna. Narrowing the type assignment to the host mobility modules restored the intended coordinates. The final measurements use host positions and the prepared track. The stationary acoustic delay matches the 0.876 s frame duration plus propagation over `sqrt(100² + 100² + 20²)` metres at 1500 m/s.

In Qtenv, the first animated run produced extra mobility signals between model events. An instrumented replay traced them to the position watch accessed by the default mobility display text. A separate setting controls icon relocation. The final chart disables both display paths for the survey mobility and draws the static track and start marker. A seed-0 animated Qtenv run matched Cmdenv on all 389 scalar values and all six recorded vectors. The position vectors each contained 209 samples, including the three prepared waypoints. The queue length, queue wait and shore delay vectors matched all timestamps and values, including all eight observation deliveries. Both runs ended at 35 s and event 430.

Run evidence in `/tmp/inet-charted-final.PwMp3d/` contains the 20 debug scalar/vector pairs and measurements CSV. The final Qtenv run and captures are in `/tmp/inet-charted-qtenv.vcZlin/`. Use the analyzer's `--qtenv-vector` option to repeat the comparison against the saved `ChartedMobility-#0.vec`. The generated figure is in the [showcase](../../../../../showcases/maritimegateway/doc/comparison.png). The experiment uses synthetic bathymetry, a straight-line acoustic channel, deterministic address resolution and a wired shore link. It provides no field-range or empirical link prediction.
