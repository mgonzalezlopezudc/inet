# Uncertainty-adaptive acoustic ranging

> **Using a downloaded copy?** This file belongs in `showcases/underwaterranging/`.
> Relative links and figures resolve there in the INET checkout. From the INET root,
> run `python3 tests/maritime/maritime.py navigation --mode release --jobs 4`.
> In the printed output directory, open `adaptive-fusion/checker.log` for the
> measurements from `check_adaptive_fusion.py` on `adaptive-fusion.ini`.

An autonomous underwater vehicle can reduce acoustic ranging traffic when
its navigation estimate is sufficiently precise. If the estimate becomes
uncertain, the vehicle resumes frequent acquisitions to improve its position.
This study compares the strategy with fixed-rate sequential ranging using the
same four anchors, moving vehicle, noise settings and estimator from the
[sensor fusion study](FUSION.md).
The [waypoint navigation study](WAYPOINT-NAVIGATION.md) evaluates this
adaptive ranging policy during a commanded survey mission.
The [anchor selection study](ANCHOR-SELECTION.md) combines adaptive timing
with covariance-based anchor selection and failed-anchor deferral.

## Scheduling mechanism

```mermaid
flowchart LR
    A["⚓ Four acoustic anchors"] <-->|Two-way ranging packets| R["Ranging endpoint"]
    R -->|Time-stamped range| F["🧭 Position fusion"]
    S["Displacement and depth sensors"] --> F
    F -->|"Position uncertainty (m)"| R
    R --> T["Next anchor acquisition timer"]
    T --> R
```

The uncertainty signal is the square root of the trace of the estimated
three-dimensional position covariance. For example, independent position
standard deviations of 0.3 m in each axis yield approximately 0.52 m of
root-trace uncertainty. It is an aggregate model-derived uncertainty in
metres.

```mermaid
stateDiagram-v2
    [*] --> Fast
    Fast --> Relaxed: Fresh uncertainty ≤ 0.55 m
    Relaxed --> Fast: Uncertainty ≥ 0.85 m
    Relaxed --> Fast: Feedback invalid or expired
    Fast --> Fast: No feedback or high uncertainty
    Relaxed --> Relaxed: Fresh uncertainty between thresholds
```

Two thresholds create hysteresis. The endpoint starts in fast acquisition,
with a 10 ms gap between the completion of one anchor exchange and the
next request. When uncertainty falls to the low threshold, it selects a
2 s gap. When uncertainty rises above the high threshold or no valid
feedback has arrived for 0.75 s, it returns to the 10 ms gap. The relaxed
mode can be interrupted before its timer expires. The earliest permitted
new request is the previous completion time plus the fast gap. A decrease
in uncertainty affects the next scheduling decision, keeping any previously
scheduled request in place.

The controller retains sequential round-robin anchor order, one pending
exchange and existing request timeouts. The acoustic exchange takes
approximately 0.63 s in this scenario, so the two configured gaps do not
directly represent the packet generation periods.
The adaptive option requires a sequential initiator and a same-node
uncertainty source. Paired clock calibration requires a fixed acquisition
gap.

## Experiment design

Compare fixed fast, fixed relaxed and adaptive scheduling for three
conditions:

- Continuous acoustic availability.
- All four anchors stopped from 12 to 24 s.
- A 12 m measurement outlier on anchor a from 12 to 24 s.

An additional outage case lowers the upper threshold to 0.8 m to exercise
an uncertainty-driven return to fast mode while a relaxed acquisition is
scheduled. Two additional adaptive cases stop and restart the fusion module
or the ranging endpoint. They exercise feedback expiry, startup and request
timer cancellation. Each of the 12 configurations runs for 40 s across three
seed sets.
The sensor noise is generated with independent motion/depth and ranging
streams. Measurements are drawn when ranges arrive, so different acquisition
times also change the assignment of acoustic noise samples to observations.

The thresholds and intervals are synthetic study settings, selected to
demonstrate the scheduling trade-off. The experiment evaluates position
error, covariance evolution and the count of requests actually submitted
to the radio.

## Implementation log

1. Added an opt-in same-node feedback subscription to the sequential
   ranging endpoint and a covariance-derived uncertainty signal to the
   existing filter.
2. Added hysteresis, feedback expiry and a timer update that can accelerate
   an already scheduled relaxed acquisition. Startup defaults to fast
   ranging and shutdown cancels both ranging and feedback timers.
3. Added matched configurations in `adaptive-fusion.ini`, reusing the
   original sensor fusion scenario.
4. Added the 0.8 m upper-threshold control after the initial runs showed
   that the 0.85 m threshold was crossed during an outstanding exchange
   in the outage case. The new control crosses the threshold during
   a relaxed inter-request gap.

## Measured results

The table gives the mean over the three seeds. RMSE is calculated
over the 161 position samples in each 40 s run.

| Acoustic condition | Ranging policy | Requests | Valid ranges | 3D RMSE (m) |
|---|---|---:|---:|---:|
| Continuous | Fixed fast | 63 | 62 | 0.475 |
| Continuous | Fixed relaxed | 16 | 15 | 0.727 |
| Continuous | Adaptive | 26 | 26 | 0.656 |
| Interruption | Fixed fast | 61 | 43 | 0.700 |
| Interruption | Fixed relaxed | 16 | 11 | 0.943 |
| Interruption | Adaptive | 36 | 24 | 0.876 |
| Interruption | Adaptive, 0.8 m upper threshold | 36 | 23 | 0.847 |
| Outliers | Fixed fast | 63 | 62 | 0.655 |
| Outliers | Fixed relaxed | 16 | 15 | 0.824 |
| Outliers | Adaptive | 35 | 35 | 0.758 |

Valid ranges in this table are measurements delivered by the sensor.
The filter can subsequently reject a range through its innovation gate.
A request at the end of the run may still be awaiting a reply.

![Four panels showing position error and request times for seed 0 (A–C), and the mean trade-off between request traffic and accuracy across three seeds (D).](doc/figures/adaptive-ranging-results.svg)

**A. Continuous availability.** Adaptive acquisition reduces submitted
requests by 59% compared with fast acquisition. Mean RMSE rises by
0.181 m, while remaining 0.071 m below the fixed relaxed policy.

**B. Acoustic interruption.** During the outage, the increasing covariance
causes the controller to restore fast acquisition. It sends 41% fewer
requests over the complete run than the fixed fast policy, with
0.175 m higher RMSE. The earlier threshold retains the same mean request
count and reduces RMSE to 0.847 m in this scenario.

**C. Scheduling decisions.** In the 0.85 m threshold case with seed 0,
the vehicle switches to fast acquisition at 17.5 s, then returns to
relaxed acquisition at 26.25 s after the anchors restart at 24 s.
In the earlier-threshold control, it switches during a waiting interval
at 16.5 s, advancing the scheduled request.

**D. Request/error trade-off.** Adaptive ranging yields an intermediate
request count and mean error across all three conditions. Threshold
selection determines where the model operates on this trade-off.

### Feedback and endpoint lifecycle

When the estimator is stopped, the last feedback sample occurs at 11.75 s.
Its 0.75 s validity interval expires at 12.5 s, and the endpoint
returns to fast acquisition independently of the estimator. This
expedites a waiting relaxed request in every seed. The estimator starts
again at 24 s using its configured prior.

Stopping the endpoint cancels its pending request and both timers.
No new ranging request is submitted from 12 to 24 s. The first request
after restart occurs at 24.01 s and targets the first anchor again.
The sensor and estimator continue independently while the endpoint is
stopped.

The fixed thresholds are appropriate for this synthetic geometry and
assumed covariance model. The number of acoustic requests is a traffic
metric. Energy savings and field accuracy would require modem power-state
data and field-derived sensor and acoustic error models.

## Reproduce the study

From the INET root after building both modes:

```sh
python3 tests/maritime/campaign.py /tmp/adaptive-release \
    --pattern 'underwaterranging/adaptive-fusion.ini:' --mode release --jobs 3
python3 tests/maritime/campaign.py /tmp/adaptive-debug \
    --pattern 'underwaterranging/adaptive-fusion.ini:' --mode debug --jobs 3
python3 showcases/underwaterranging/check_adaptive_fusion.py /tmp/adaptive-release \
    --compare /tmp/adaptive-debug --figure /tmp/adaptive-ranging-results.svg
```

The independent checker reconstructs each mode transition, expiry,
completed-exchange-to-request interval and round-robin anchor identity.
For the continuously operating estimator it also independently replays
the filter from the measured observations with NumPy. The feedback-loss
case checks the sample gap, expiry and continued request schedule across
the estimator restart.

## Verification

The 36 adaptive-study runs completed successfully in each of the debug
and release builds. The independent checker agreed with the scheduler
and filter traces in both modes. The earlier-threshold and feedback-loss
cases each accelerated two scheduled acquisitions per seed.

The existing 36-run sensor fusion campaign also completed in both
modes. Every previously recorded sensor and filter vector was identical
to the earlier implementation's corresponding vector. Nine existing
live localization and forwarding configurations (runtime DBR, scheduled
observation and localized HH-VBF) passed in each mode. The six available
DBR/observation capture CSV files agreed byte for byte between modes;
the three runtime DBR captures also matched the earlier implementation.

Five existing native module test files and the sequential ranging
protocol test passed in each build mode using isolated `opp_test`
builds. Six invalid configurations were rejected during initialization:
relaxed spacing shorter than fast spacing, reversed thresholds, zero
feedback age, paired calibration with adaptive scheduling, missing
uncertainty source and a remote-node source.

The ranging exchange package passed the architecture check. The
maritime study catalogue now discovers 630 configurations.
