# Information-based acoustic anchor selection

> **Using a downloaded copy?** This file belongs in `showcases/underwaterranging/`.
> Relative links and figures resolve there in the INET checkout. From the INET root,
> run `python3 tests/maritime/maritime.py navigation --mode release --jobs 4`.
> In the printed output directory, open `anchor-selection/checker.log` for the
> measurements from `check_anchor_selection.py` on `anchor-selection.ini`.

The ranging initiator can now choose its next anchor using the
predicted reduction in position uncertainty from each possible
acoustic measurement. This extends the [sensor fusion study](FUSION.md)
and can operate together with [adaptive ranging](ADAPTIVE-RANGING.md)
and [closed-loop waypoint navigation](WAYPOINT-NAVIGATION.md).

## Geometry and uncertainty

The information obtained from a range depends on both the anchor
location and the current position covariance. For example, when
horizontal uncertainty is largest along the X axis, a nearby anchor
whose line of sight is primarily along Y might contribute less information
than a more distant anchor whose line of sight is along X.

```mermaid
flowchart LR
    A["⚓ Surveyed anchor coordinates"] --> F["🧭 Position filter"]
    R["Received acoustic ranges"] --> F
    S["Motion and depth measurements"] --> F
    F -->|"Expected position variance reduction per anchor"| C["Anchor selector"]
    C -->|"Chosen anchor identity"| T["Acoustic request"]
    T --> A
    A --> R
```

For anchor a, the filter forms the same range Jacobian H used in its
scalar measurement update. Its position components are the unit vector
from the anchor to the estimated vehicle position. If the filter estimates
a common range bias, the corresponding bias component of H is one.

Let P be the current seven-state covariance matrix and R the assumed
range measurement variance. The predicted reduction in the trace of the
three-dimensional position covariance is

```
cross = P Hᵀ
S = H P Hᵀ + R
gain = (crossₓ² + crossᵧ² + cross_z²) / S
```

The gain is expressed in square metres. This includes correlations
between position and estimated range bias, so an anchor is scored
according to how it constrains position after accounting for the
uncertainty of that bias. The score uses the current filter covariance
and estimated position. It approximates the expected reduction for a
future valid observation; propagation delay, intervening motion and
innovation rejection can alter the realized reduction.

## Selection and retry policy

```mermaid
flowchart TD
    T["Next ranging opportunity"] --> E{"Eligible anchors?"}
    E -->|None| W["Wait until earliest retry deadline"]
    E -->|Available| F{"Fresh position estimate?"}
    F -->|No| R["Round-robin selection"]
    F -->|Yes| V{"Anchor due for revisit?"}
    V -->|Yes| O["Oldest eligible anchor"]
    V -->|No| G["Largest predicted information gain"]
    G --> R2["Send acoustic request"]
    O --> R2
    R --> R2
    R2 --> Q{"Valid ranging response?"}
    Q -->|Yes| U["Update filter"]
    Q -->|No| B["Defer failed anchor when enabled"]
```

The policy begins by visiting eligible anchors that have never been
attempted. It then prioritizes anchors whose last attempt is at least
12 s old, choosing the oldest first. Otherwise, it selects the
largest predicted gain from feedback at most 0.75 s old. Round-robin
order breaks ties and provides the fallback during missing feedback.
If a successful range has arrived after the current position snapshot,
the score of that anchor is excluded from gain-based selection until
a newer snapshot arrives. This avoids immediately reusing an estimate
that has not yet incorporated the range.

The revisit interval is a priority threshold. A pending exchange,
the configured acquisition gap and anchor deferral still determine
when the next attempt can occur.

The retry deferral defaults to 5 s when information-based selection
is enabled. Round-robin operation defaults to zero deferral. It can
also use the same deferral independently. An anchor becomes temporarily ineligible after a completed
request fails to produce a valid range. When every anchor is deferred,
the initiator schedules the next opportunity at the earliest retry
deadline. Later successes clear the anchor's deferral. No remote
availability state is supplied to the initiator by the scenario.

## Experiment design

The study compares round robin and information-based selection using
the four-anchor moving vehicle of the fusion study:

- Fixed fast ranging and fixed relaxed ranging with a 2 s gap.
- Uneven geometry with three clustered anchors and one spatially
  separated anchor.
- One anchor stopped from 12 to 28 s, with and without retry deferral.
- All four anchors stopped from 12 to 24 s, exercising deferral when
  none is eligible.
- Adaptive acquisition spacing and a closed-loop waypoint survey.
- Estimator feedback interruption and endpoint restart.

Two additional all-anchor interruption controls combine adaptive
spacing, deferral and each anchor selection policy. The 21
configurations use the existing synthetic sensor errors,
three matched seed sets and actual acoustic request/reply exchanges.
Changing anchor order changes which observations receive particular
draws from the range noise stream.

## Implementation log

1. Extended the atomic position estimate with a map of predicted
   position covariance reductions. Added covariance diagnostics
   sufficient to independently recompute the scores.
2. Extended the sequential initiator with optional score-based
   selection and independent failed-anchor deferral. The existing
   round-robin cursor provides deterministic tie breaking.
3. Added matched configurations in `anchor-selection.ini`,
   including a commanded waypoint control and a clustered survey
   geometry.
4. Made retry deferral the default for information-based selection
   after the gain-only outage control showed repeated selection of
   an unavailable anchor. The gain-only control explicitly disables
   deferral to measure its individual contribution.

## Measured results

The table gives means over three seeds. Position error is the
root-mean-square three-dimensional error over the 161 position samples
of each 40 s run. A failed request in this experiment is a transmitted
request followed by an invalid range observation. The final request
can still be awaiting a response at the simulation horizon.

| Acoustic condition | Policy | Requests | Failed | 3D RMSE (m) |
|---|---|---:|---:|---:|
| Spread geometry, fast | Round robin | 63 | 0 | 0.475 |
| Spread geometry, fast | Information | 63 | 0 | 0.435 |
| Spread geometry, relaxed | Round robin | 16 | 0 | 0.727 |
| Spread geometry, relaxed | Information | 16 | 0 | 0.780 |
| Clustered geometry | Round robin | 63 | 0 | 0.848 |
| Clustered geometry | Information | 63 | 0 | 0.685 |
| One anchor stopped | Round robin | 62 | 6 | 0.615 |
| One anchor stopped | Round robin + deferral | 62 | 3 | 0.658 |
| One anchor stopped | Information | 61 | 18 | 0.521 |
| One anchor stopped | Information + deferral | 63 | 3 | 0.464 |
| All anchors stopped | Round robin | 61 | 17 | 0.700 |
| All anchors stopped | Round robin + deferral | 53 | 9 | 0.680 |
| All anchors stopped | Information + deferral | 53 | 9 | 0.690 |
| All anchors stopped, adaptive | Round robin + deferral | 36 | 8 | 0.929 |
| All anchors stopped, adaptive | Information + deferral | 34.3 | 9.3 | 1.320 |
| Continuous availability, adaptive | Round robin | 26 | 0 | 0.656 |
| Continuous availability, adaptive | Information | 26 | 0 | 0.617 |

![Anchor geometry, trajectory error for seed 0, mean request distribution, and request times during a single-anchor interruption for seed 0.](doc/figures/anchor-selection-results.svg)

**A–C. Anchor geometry and allocation.** In clustered geometry,
three anchors lie close to one another at the same depth. A fourth,
spatially separated anchor offers a different measurement direction.
Information-based selection changes the mean distribution of 63
requests from (16, 16, 16, 15) to approximately (20, 8.7, 16.3, 18)
across anchors a–d. Whole-route RMSE falls by 19%. In the spread
geometry it falls by 9% with the same request count.

In the fixed relaxed control, information-based selection makes seven
gain-based decisions and nine revisit decisions per run. Its RMSE is
0.780 m versus 0.727 m for round robin. The limited number of available
measurements leaves less opportunity to exploit the one-step
information objective.

**D. Failure and recovery.** When anchor a is stopped from 12 to 28 s,
the gain-only policy repeatedly chooses it because that direction remains
uncertain. It averages 18 failed observations. Deferral reduces this
to three and changes the available measurements from the remaining
anchors. Mean RMSE improves to 0.464 m, compared with 0.521 m for gain
alone and 0.615 m for round robin without deferral.

When all four anchors are stopped, fixed-rate deferral reduces failed
observations from 17 to nine, and the total requests from 61 to 53.
The controller waits for an eligible anchor twice per run in each
fixed-rate deferral case. The combined adaptive-frequency and
information-based case exercises four all-anchor waits per run.

### Interaction with adaptive acquisition

With continuous availability, information-based adaptive acquisition
improves mean RMSE from 0.656 to 0.617 m with the same 26 requests.
With a complete acoustic interruption, the combined adaptive,
information-based and deferral policy instead increases RMSE from
0.929 to 1.320 m compared with the adaptive round-robin deferral
control. The following comparison investigates this result.

![Mean position error and mean velocity-bias estimation error across three seeds when all anchors stop from 12 to 24 seconds.](doc/figures/anchor-adaptive-outage.svg)

| Quantity | Adaptive round robin + deferral | Adaptive information + deferral |
|---|---:|---:|
| Mean position error at 12 s (m) | 0.604 | 0.918 |
| Mean velocity bias error at 12 s (m/s) | 0.088 | 0.114 |
| Mean position RMSE during 12–24 s (m) | 1.125 | 1.656 |
| Mean position RMSE from 24 s (m) | 0.887 | 1.373 |

The information-based policy enters relaxed acquisition at 6.5 s
in these seeds, while the round-robin control does so at 7.25 s.
It reaches the start of the interruption with larger actual position
and velocity bias errors. First valid responses after recovery
arrive at about 24.78 s in two information-based runs and 25.24 s
in the third, versus 24.84 s in the round-robin runs. Thus the
observed error difference already exists before the acoustic outage
and is amplified during dead reckoning. The information objective
targets instantaneous position covariance reduction under the
assumed measurement model. Different sampling sequences also
produce different bias estimates and subsequent uncertainty
threshold crossings.

### Closed-loop waypoint guidance and lifecycle

The two guarded adaptive-ranging waypoint policies each submit a
mean of 22 requests before mission completion. Information-based
selection declares all twelve waypoints inside their true arrival
tolerance across three seeds. The round-robin control has one
acceptance outside tolerance. Mean completion time is 30.75 s
versus 29.83 s respectively, with full-trajectory position RMSE
0.582 m versus 0.551 m. Waypoint acceptance and time-averaged
position error measure different consequences of the sampling policy.

During estimator interruption from 12 to 24 s, the endpoint
continues ranging using the round-robin fallback once the last
score snapshot expires. When the endpoint itself stops during the
same interval, it cancels its pending exchange and selection
schedule. On restart it revisits the first anchor after the
configured fast gap.

These are synthetic comparisons under a fixed surveyed geometry
and assumed error model. Field-derived channel availability, actual
modem energy use and covariance calibration would be needed to
quantify operational benefits.

## Reproduce the study

From the INET root in the active OMNeT++ environment, with both modes
built:

```sh
python3 tests/maritime/campaign.py /tmp/anchor-release \
    --pattern 'underwaterranging/anchor-selection.ini:' --mode release --jobs 3
python3 tests/maritime/campaign.py /tmp/anchor-debug \
    --pattern 'underwaterranging/anchor-selection.ini:' --mode debug --jobs 3
python3 showcases/underwaterranging/check_anchor_selection.py /tmp/anchor-release \
    --compare /tmp/anchor-debug --figure /tmp/anchor-selection-results.svg \
    --outage-figure /tmp/anchor-adaptive-outage.svg
```

The checker reconstructs each candidate's information score from the
recorded position and range-bias covariance terms. It derives the
eligible anchor set, revisit selection, deterministic tie breaking,
feedback freshness, retry timing and selected anchor at each request.
The continuously operating trajectory filters are also independently
replayed from measured vectors in release mode. Every recorded
input, state and decision vector is compared with the debug run.
The waypoint cases independently reconstruct each mobility command
and waypoint acceptance. The estimator-interruption case verifies
the selection fallback across the recorded feedback gap.

## Verification

The final 63 study runs completed successfully in each of the debug
and release builds. The independent score, selection and scheduling
checker passed, and all recorded vector series matched across the
two modes. The default information-based deferral was additionally
run in both modes with no explicit deferral parameter; its traces
matched the explicit 5 s control.

The earlier sensor fusion, adaptive ranging and waypoint navigation
campaigns completed all 108 runs in each mode. Every previously
recorded vector matched its corresponding earlier implementation
vector. Fifteen round-robin controls in the final study also matched
the previous navigation measurements and decisions. Nine existing
localized routing, DBR and scheduled observation configurations
passed in both modes, with the six capture CSVs in each mode matching
the preceding implementation byte for byte.

Five existing native module tests and the sequential-ranging protocol
test passed in both modes. Seven invalid configurations were rejected
during initialization, covering zero score age, zero revisit interval,
negative retry deferral, paired clock calibration, remote-node feedback,
missing feedback source and an incompatible feedback module.

The architecture checker passed for the ranging exchange package.
The final study, default-parameter checks and regression selection
comprise 362 successful simulations, plus 12 native test-file
executions. The maritime catalogue now discovers 663 configurations.
