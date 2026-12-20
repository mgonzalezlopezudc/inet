# Uncertainty-aware underwater waypoint navigation

> **Using a downloaded copy?** This file belongs in `showcases/underwaterranging/`.
> Relative links and figures resolve there in the INET checkout. From the INET root,
> run `python3 tests/maritime/maritime.py navigation --mode release --jobs 4`.
> In the printed output directory, open `waypoint-navigation/checker.log` for the
> measurements from `check_waypoint_navigation.py` on `waypoint-navigation.ini`.

The vehicle navigates a three-dimensional survey using its own fused
position estimates. It commands short relative movements, pauses when
position uncertainty is excessive, and accepts a waypoint only when
its estimated distance plus an uncertainty margin fits inside the
arrival tolerance.

The navigation model builds on the [sensor fusion study](FUSION.md) and
[uncertainty-adaptive ranging](ADAPTIVE-RANGING.md). The ranging endpoint
and estimator continue to operate while the vehicle pauses, allowing
the vehicle to recover its estimate and resume navigation.
The [anchor selection study](ANCHOR-SELECTION.md) compares two anchor
selection policies during this closed-loop survey.

## Closed-loop guidance

```mermaid
flowchart LR
    M["🌊 Vehicle mobility"] --> S["Motion and depth measurements"]
    A["⚓ Surveyed acoustic anchors"] <-->|Requests and replies| R["Ranging endpoint"]
    R --> F["🧭 Position fusion"]
    S --> F
    F -->|"Position, timestamp, uncertainty"| C["Waypoint controller"]
    W["📍 Survey waypoints"] --> C
    C -->|"Relative displacement or hold"| M
    F -->|"Uncertainty"| R
    M --> T["Reference trajectory for verification"]
```

The estimator publishes the position, frame identifier, timestamp and
root of the position covariance trace in a single borrowed observation.
The controller consumes this observation rather than reading the true
vehicle coordinates. It computes a displacement from the estimated
position to the next waypoint. The mobility actuator applies this
relative displacement to the simulated vehicle, at the configured speed
and with instantaneous changes of heading.

The command length is limited to 1 m and is recalculated at each 0.25 s
navigation update. This is a point-vehicle guidance model; it represents
the navigation decision and a bounded-speed actuator, without modeling
thrust, turn radius, current-relative dynamics or a physical obstacle
avoidance controller.

### Navigation decisions

```mermaid
flowchart TD
    E["New navigation estimate"] --> V{"Fresh and in mission frame?"}
    V -->|No| H["⏸ Hold for fresh estimate"]
    V -->|Yes| U{"Uncertainty permits movement?"}
    U -->|No| P["⏸ Hold and continue ranging"]
    U -->|Yes| D{"Estimated distance + margin ≤ tolerance?"}
    D -->|No| M["Move towards current waypoint"]
    D -->|Yes| A["✓ Accept waypoint"]
    A --> N{"More waypoints?"}
    N -->|Yes| G["Move towards next waypoint"]
    N -->|No| C["Survey complete; hold"]
```

The upper and lower uncertainty thresholds are 0.85 m and 0.55 m,
respectively. The vehicle initially waits for uncertainty to fall to
the lower threshold. Once navigating, it pauses at or above the upper
threshold and resumes at or below the lower threshold. This hysteresis
avoids repeatedly changing state near one threshold. A separate 0.75 s
watchdog expires a missing estimate independently of acoustic reception.

For waypoint acceptance, let *d* be the Euclidean distance from the
estimated position to the waypoint and *u* the root covariance trace.
The guarded controller requires **d + 1.5u ≤ 1.1 m**.
For example, when *u* = 0.4 m, the waypoint can be accepted
only once the estimated distance is at most 0.5 m. The margin is a
configurable model-based allowance. It has no field-calibrated probability
associated with it.

## Experiment

Four waypoints define a closed survey route:

| Point | X (m) | Y (m) | Z (m) |
|---|---:|---:|---:|
| Start | 5 | 5 | −12 |
| 1 | 10 | 5 | −12 |
| 2 | 10 | 10 | −14 |
| 3 | 5 | 10 | −12 |
| 4 | 5 | 5 | −12 |

The vehicle starts with the same uncertain prior, sensor noise and
velocity biases used in the original fusion experiment. It moves at
1 m/s whenever a nonzero command is active. Each configuration runs
for 60 s across three seeds.

The position-estimate-only control uses the same filter and relative
actuator. It has no uncertainty hold or margin in its waypoint decision.
Both controllers stop when the estimate expires. The study also tests
12 s acoustic interruption, adaptive ranging, navigation without acoustic
measurements, estimator interruption and controller restart.
Two additional guarded configurations use an arrival multiplier of 2.0
instead of 1.5, with fixed and adaptive acoustic ranging respectively.
This tests the sensitivity of the arrival decision to the margin.

## Implementation log

1. Added an atomic position estimate signal to the existing filter.
2. Added a relative displacement command to the existing commandable
   waypoint mobility.
3. Implemented the estimate-driven controller, including conservative
   waypoint acceptance, hysteresis, freshness expiry and lifecycle
   cancellation. A controller restart preserves completed waypoints.
4. Made the fusion showcase's mobility configurable so the original
   trace-based study and the new closed-loop study share the same
   acoustic topology, sensors and estimator.
5. Added the larger-margin controls after inspecting a premature
   acceptance in the initial adaptive-ranging experiment. The
   controller-restart test stops the controller after the first
   waypoint has been accepted and checks that progress is retained.

## Measured results

The table gives the results over three seeds. An acceptance is outside
tolerance when the independently evaluated true three-dimensional
position is more than 1.1 m from the waypoint at the declaration
instant. The table counts these outcomes over all three runs. Completion
time is the mean time at which the controller declares the fourth
waypoint accepted. Mean arrival error is averaged over all accepted
waypoints. Acoustic requests are counted up to the declared completion
time, or to the simulation horizon if the survey is incomplete.

| Navigation configuration | Accepted waypoints (of 12) | Outside tolerance | Completion (s) | Mean arrival error (m) | Mean requests before completion |
|---|---:|---:|---:|---:|---:|
| Position estimate only | 12 | 7 | 16.75 | 1.108 | 26.3 |
| Guarded | 12 | 0 | 27.08 | 0.425 | 43.0 |
| Guarded, larger margin | 12 | 0 | 28.25 | 0.368 | 44.7 |
| Position estimate only, outage | 12 | 6 | 16.58 | 1.159 | 25.3 |
| Guarded, outage | 12 | 0 | 35.00 | 0.503 | 53.3 |
| Guarded, adaptive ranging | 12 | 1 | 29.83 | 0.517 | 22.0 |
| Guarded, adaptive ranging, larger margin | 12 | 1 | 47.17 | 0.424 | 28.3 |
| Guarded, adaptive ranging, outage | 12 | 0 | 42.50 | 0.535 | 40.3 |
| Guarded, no acoustic ranges | 0 | 0 | — | — | 0 |
| Position estimate only, no acoustic ranges | 12 | 12 | 17.50 | 2.884 | 0 |
| Guarded, estimator interruption | 12 | 0 | 43.83 | 0.517 | 68.7 |
| Guarded, controller restart | 12 | 0 | 34.17 | 0.496 | 54.0 |

![Top-down survey paths and uncertainty during an acoustic interruption for seed 0, with mean waypoint error and completion-time trade-offs across all three seeds.](doc/figures/waypoint-navigation-results.svg)

**A. Survey trajectory.** The circles are horizontal projections of the
three-dimensional arrival tolerance. The controller using the uncertainty
margin comes closer to the waypoints before changing course. In fixed
continuous coverage, all twelve guarded waypoint acceptances are within
tolerance. The position-estimate-only controller declares seven of twelve
waypoints outside tolerance. The guarded controller completes about
10.3 s later on average.

**B. Acoustic interruption.** During the outage from 12 to 24 s, the
guarded vehicle pauses when uncertainty exceeds 0.85 m and resumes
when the recovered estimate falls to 0.55 m or below. All twelve
guarded outage acceptances are within tolerance. The adaptive ranging
variant accepts all twelve within tolerance and sends an average
of 40.3 requests before completion, compared with 53.3 for fixed ranging.

**C. Arrival margin.** With adaptive ranging, one accepted waypoint is
1.247 m from the true vehicle position. The 2.0 multiplier reduces
mean arrival error and still yields one acceptance outside tolerance
(1.100274 m). Its completion time increases from 29.83 to 47.17 s.
The covariance-derived margin has limited predictive coverage under
these synthetic biases. Increasing the margin trades progress for a
lower mean error. Establishing probabilistic coverage requires an
independently calibrated uncertainty model.

**D. Time and accuracy.** The naive controller moves immediately and
declares arrival earlier, including premature declarations. With
acoustic acquisition disabled for the full experiment, the guarded
vehicle waits at its initial position because the uncertain prior
never satisfies the resume criterion. The position-estimate-only
controller declares all four waypoints reached in every seed, but
all twelve declarations are outside the true tolerance.

### Navigation feedback and lifecycle

```mermaid
sequenceDiagram
    participant F as Position fusion
    participant C as Waypoint controller
    participant M as Vehicle mobility
    F->>C: Last estimate at 11.75 s
    C->>M: Bounded relative movement
    Note over F: Estimator stopped at 12 s
    C->>M: Hold at 12.50 s (estimate expired)
    Note over C,M: Await fresh sufficiently precise estimate
    F->>C: Estimator restarts at 20 s
    C->>M: Resume when uncertainty permits
```

In the estimator interruption experiment, the watchdog expires at
12.5 s in all seeds and holds the vehicle until navigation resumes.
In seed 2 it interrupts a still-active movement. The controller can
receive estimates again after the estimator starts at 20 s. The
restarted estimator uses its configured prior, and the vehicle waits
for uncertainty to fall sufficiently before moving.

In the controller-restart experiment it stops at 15 s, pauses until
23 s, and continues the survey from the first unresolved waypoint.
The first waypoint has already been accepted in all three seeds.
All twelve acceptances remain inside tolerance, with mean completion
34.17 s.

## Reproduce the study

From the INET root in the active OMNeT++ environment, with both modes
built:

```sh
python3 tests/maritime/campaign.py /tmp/waypoint-release \
    --pattern 'underwaterranging/waypoint-navigation.ini:' --mode release --jobs 3
python3 tests/maritime/campaign.py /tmp/waypoint-debug \
    --pattern 'underwaterranging/waypoint-navigation.ini:' --mode debug --jobs 3
python3 showcases/underwaterranging/check_waypoint_navigation.py /tmp/waypoint-release \
    --compare /tmp/waypoint-debug --figure /tmp/waypoint-navigation-results.svg
```

The independent checker reconstructs each command, waypoint acceptance,
navigation state and feedback expiry from the recorded position and
uncertainty snapshots. It separately integrates every commanded
displacement at the mobility speed, accounting for interruptions
and nanosecond tick rounding, and compares the resulting trajectory
with all 241 truth samples in every run.

## Verification

The 36 study runs passed in each of the debug and release builds.
The independent controller and mobility replay agreed with both
builds, and the checked traces agreed across modes. Six deliberately
invalid configurations were rejected during initialization (an
incomplete waypoint triple, reversed uncertainty thresholds, zero
arrival tolerance, zero estimate age, mismatched coordinate frame and
zero command distance).

The original 36-run sensor fusion campaign and the 36-run adaptive
ranging campaign also completed in both modes. All previously recorded
sensor, filter and ranging vector values matched the earlier
implementation exactly. The 94 existing maritime cooperation
configurations passed in both release and debug builds. Their six
independent task, avoidance, localization, formation, fleet and
docking checkers produced identical summaries across the two modes.

In total, the final study and regression selection comprises 404
successful simulation runs. The architecture checks passed in both
the ranging exchange and mobility packages. The maritime catalogue
now discovers 642 configurations.
