# Underwater localization with uncertain measurements

> **Using a downloaded copy?** This file belongs in `showcases/underwaterranging/`.
> Relative links and figures resolve there in the INET checkout. From the INET root,
> run `python3 tests/maritime/maritime.py navigation --mode release --jobs 4`.
> In the printed output directory, open `fusion/checker.log` for the
> measurements from `check_fusion.py` on `fusion.ini`.

The [adaptive ranging study](ADAPTIVE-RANGING.md) uses the estimator's
position uncertainty to vary the acoustic acquisition interval.
The [waypoint navigation study](WAYPOINT-NAVIGATION.md) closes the loop
between the fused position estimate and the vehicle's mobility.
The [anchor selection study](ANCHOR-SELECTION.md) uses the covariance of the
position and range-bias estimates to prioritize acoustic measurements.

The moving vehicle estimates its three-dimensional position from acoustic
round-trip ranging, dead-reckoned displacement and pressure-derived depth.
The acoustic packets pass through the existing synthetic ranging endpoint
and acoustic radio medium. The other sensors are configurable measurement
models. The estimator receives measurements and a surveyed anchor map.

## Measurement and estimation flow

```mermaid
flowchart LR
    M["🧭 Vehicle motion"] --> S["Synthetic displacement and depth"]
    A["⚓ Surveyed anchors"] <-->|Acoustic requests and replies| R["Ranging endpoint"]
    R --> N["Range noise and bias"]
    S --> F["Extended Kalman filter"]
    N --> H["Time-stamped range buffer"]
    H --> F
    A -->|Anchor coordinates| F
    F --> E["📍 Position, covariance and bias estimates"]
    M --> T["Reference trajectory for evaluation"]
    E --> C["Error and uncertainty comparison"]
    T --> C
```

The navigation sensor samples every 0.25 s. It adds a fixed velocity bias and
independent Gaussian velocity errors to the actual displacement over each
interval. A separate depth measurement contains an additive bias and noise.
This models the output of a dead-reckoning system in Cartesian coordinates.
The model does not simulate inertial instrument attitude, acceleration or
pressure-dependent water density. Acoustic observations also receive
configurable measurement error after packet timing has been converted to range.

## Estimator

The seven-element state contains position, three velocity bias components and
a common acoustic range bias. Each displacement prediction subtracts the
estimated velocity bias multiplied by the elapsed time. The depth observation
constrains the vertical coordinate. The expected range is the Euclidean
distance to the surveyed anchor plus the estimated common range bias.

The filter propagates a covariance matrix with each prediction and performs
scalar extended Kalman updates. A normalized squared innovation (the squared
measurement residual divided by its predicted variance) gates extreme
measurements. The default threshold is 16. The Joseph covariance update
retains the contributions of both prior and measurement uncertainty.

```mermaid
flowchart LR
    P["Earlier state"] --> A["Motion + depth at t₁"]
    A --> B["Motion + depth at t₂"]
    B --> C["Current state at t₃"]
    R["Late range stamped near t₁"] --> A
    A -. "Replay stored observations" .-> B
    B -.-> C
```

The filter buffers observations until the next navigation sample. It assigns
each range to the nearest retained sample time and replays the affected state
sequence. The assumed range variance includes an additional term proportional
to the squared distance the vehicle could travel between the chosen sample
time and the range timestamp. This is a sample-quantization approximation.
Ranges outside the configured four-second history are discarded. The history
also has a maximum sample count.

The range diagnostics record the first decision on each newly arrived
observation. Replaying a historical frame can change subsequent innovation
decisions as the prior estimates change.

## Experiment

The synthetic 40 s route passes four surveyed anchors, including one below
the vehicle. Each configuration uses the same initial position estimate and
sensor settings. Three seed sets (0–2) randomize the measurements, with
separate random-number streams for motion/depth and acoustic range errors.
The availability switches select motion, depth and acoustic
measurements independently. The outage stops all four anchor endpoints for
12 s. The outlier experiment injects a 12 m offset into anchor a responses
from 12 to 24 s, with and without innovation gating.

Two clock controls set the same +2000 ppm initiator oscillator drift, using
a 1 µs nominal tick so that its effective tick exceeds the 1 ns simulation
resolution. The compensated control supplies the known clock rate of 1.002
to the ranging endpoint. The remaining configurations use nominal clocks.

| Quantity | Value |
|---|---:|
| Initial position standard deviation, per axis | 2 m |
| Velocity bias (X, Y, Z) | (0.16, −0.10, 0.07) m/s |
| Velocity noise standard deviation, per axis | 0.12 m/s |
| Depth and range noise standard deviation | 0.3 m |
| Common range bias | 0.5 m |
| Acoustic propagation speed | 1500 m/s |

These are synthetic sensitivity-study settings. The covariance represents
the filter's assumed model uncertainty.

## Implementation and verification log

1. Reused the existing timestamped acoustic range observation contract and
   introduced independent navigation sensor and filter modules.
2. Implemented the configurable estimator, delayed observation replay and
   per-sample diagnostic vectors.
3. Added matched configurations in `fusion.ini` to exercise sensor
   ablation, acoustic interruption, outlier gating and stale observations.
4. Added clock drift, compensation and common-bias controls. The initial
   debug run exposed a signal type declaration error and a clock tick
   resolution limitation, which were corrected in the signal declaration
   and clock scenarios respectively.

## Reproduce the study

From the INET root in the active OMNeT++ environment, with
`RuntimeRoutingShowcase` enabled and both modes built:

```sh
python3 tests/maritime/campaign.py /tmp/fusion-release \
    --pattern 'underwaterranging/fusion.ini:' --mode release --jobs 3
python3 tests/maritime/campaign.py /tmp/fusion-debug \
    --pattern 'underwaterranging/fusion.ini:' --mode debug --jobs 3
python3 showcases/underwaterranging/check_fusion.py /tmp/fusion-release \
    --compare /tmp/fusion-debug --figure /tmp/fusion-results.svg
```

The NumPy checker reconstructs the filter from the measured vectors. It
recalculates the full trajectory from its initial prior at each tick,
independently of the C++ history pruning optimization, and uses the
algebraically equivalent covariance-reduction equation. It checks all seven
state variables, the position covariance, innovation decisions, the known
reference trajectory and the relative outcomes of the controls.

## Measured results

The table gives the arithmetic mean across three seed sets of each run's
root-mean-square three-dimensional position error (RMSE). Each run samples
the route at 161 instants from 0 to 40 s.

| Configuration | Whole-route RMSE (m) | RMSE at 12–24 s (m) | Accepted ranges per run |
|---|---:|---:|---:|
| Motion, depth and acoustic fusion | 0.475 | 0.424 | 62 |
| Dead reckoning | 5.995 | 5.099 | 0 |
| Motion and depth | 5.386 | 4.526 | 0 |
| Acoustic ranges and depth | 1.262 | 1.259 | 62 |
| Acoustic ranges only | 1.469 | 1.512 | 62 |
| Acoustic interruption | 0.700 | 0.887 | 43 |
| Outliers, gated | 0.655 | 0.738 | 57 |
| Outliers, ungated | 6.767 | 9.704 | 62 |
| Stale ranges | 5.386 | 4.526 | 0 |
| Clock drift | 0.481 | 0.427 | 62 |
| Clock drift, compensated | 0.475 | 0.424 | 62 |
| Common range bias estimation disabled | 0.769 | 0.594 | 61 |

![Four panels comparing localization error, uncertainty during interruption, innovation gating and range bias estimation for seed 0.](doc/figures/fusion-results.svg)

**A. Sensor contributions.** Motion measurements alone accumulate the
injected velocity drift. Depth constrains the vertical component, while
acoustic measurements correct horizontal drift. The combined estimator
reduces whole-route RMSE by 92% relative to dead reckoning and 62% relative
to acoustic ranges with depth.

**B. Acoustic interruption.** During the 12 s interval without anchors,
the filter relies on displacement and depth. Its root covariance trace
(the square root of the sum of the three position variances) increases from
about 0.465 m immediately before interruption to 1.117 m just before
recovery, averaged across seeds. By the end it falls to 0.329 m.
The plotted twice-root-trace quantity illustrates uncertainty growth;
it has no assumed confidence-interval coverage.

**C. Outlier resistance.** The gate rejects an average of five acoustic
observations during the injected-offset case. At 12–24 s the gated
estimator's RMSE is 0.738 m, compared with 9.704 m when gating is disabled.

**D. Range bias identification.** The mean recovered common range bias
at 40 s is 0.492 m for an injected 0.5 m bias. Disabling bias estimation
increases whole-route RMSE to 0.769 m. In the clock controls, the raw
range RMSE against the geometric distance at the observation timestamp
falls from 0.130 m to 0.004 m after supplying the calibrated clock rate.

Every stale-range run discards 62 observations and produces the same
state trajectory as the motion-and-depth control. This checks that the
estimator does not incorporate observations after their configured age limit.

The scenario is a laboratory simulation with known anchor coordinates,
independent synthetic errors and an assumed process model. Field-derived
noise, sound-speed uncertainty, timing correlation, pressure calibration,
and confidence-interval calibration require additional evidence.

## Verification

Both release and debug builds completed all 36 experiment runs. The NumPy
replay agreed with the simulation state and position covariance at all
161 sample instants in every run, and the checked traces agreed across
build modes. The checker also exercised covariance positive
semidefiniteness, innovation decisions, the clock controls and the
stale-range rejection boundary.

The three existing runtime DBR configurations completed in both modes
with byte-identical capture CSV files. The nine existing cooperative
localization and tracking configurations also completed in both modes,
and their independent trajectory checker produced identical summaries.
The architecture check passed for the ranging exchange package.
The campaign catalogue now discovers 618 maritime configurations.
