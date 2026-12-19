# Do repeated ITS-G5 warnings prevent rear-end contact?

**Two extra submissions recovered six missed warnings. Three reached the
rear car in time to prevent contact.** In distributed control the
observed contact fraction fell from 12/48 to 9/48, a 6.25 percentage
point reduction. Only three paired outcomes changed and none worsened.
The exact two-sided paired test gives *p* = 0.25. The experiment leaves
substantial uncertainty about the size and even the direction of the
effect in new scenarios.

![Collision estimates with Wilson intervals and contact counts grouped by first successful transmission](resilience.png)

*Figure 1. A shows the seven configurations. Each horizontal interval
describes one probability in the synthetic scenario distribution.
B separates the 48 distributed trials with repetition by the first
transmission accepted at the rear. The +30 ms and +60 ms labels refer
to submission time relative to the original event.*

| Layout with interference | Single submission, 95% interval | Three submissions, 95% interval |
|---|---:|---:|
| Distributed | 12/48, 14.9–38.8% | 9/48, 10.2–31.9% |
| Domain | 13/48, 16.6–41.0% | 10/48, 11.7–34.3% |
| Zonal | 12/48, 14.9–38.8% | 9/48, 10.2–31.9% |

### Why reception and collision counts differ

The first warning arrived in all 27 scenarios at 60 m and 12 of 21 at
160 m. All six recoveries occurred at 160 m. The second transmission
recovered four events, preventing contact in episodes 14, 30 and 38.
The third recovered two more, both followed by contact. Three events
never arrived. All three layouts avoided contact in the same three
episodes, so the evidence comes from **three independent scenarios**.

In episode 14, the first warning was lost. After a repeat, the rear car
first slowed at 850 ms and stopped with 1.64 m remaining. Without the
repeat, car following first slowed it at 1240 ms and SUMO recorded
contact at 2520 ms. In episode 26, the repeat also produced the first
slower sample at 850 ms. Here the initial margin was only 30 cm and
contact still occurred. These episodes also differ in driver timing and
middle-car braking strength, so their contrast cannot isolate gap alone.

Reducing the interferer's power changed just one of 48 distributed
single-warning outcomes. Episode 14 went from contact to no contact.
The comparison had 11/48 contacts overall (95% interval 13.3–36.5%).
The distance groups have different randomly sampled road conditions.
Treat distance-specific delivery counts as descriptive.

### When architecture mattered

Only episode 39 distinguished the layouts under either warning policy.
All three received the same first warning at 801.594 ms. Distributed
and zonal control actuated at 809.828 and 809.841 ms, respectively.
Both stopped with 10 cm remaining. Domain control actuated at 812.146 ms,
missing the 810 ms traffic update. That extra 10 ms at 16 m/s cost
16 cm and the cars made contact. The 8 ms ECU job left little time before
the update even without competing CAN traffic.

The most useful follow-up would compare shorter repeat intervals with
fresh seeds and measure added channel occupancy. The two late third
transmissions here are too few to establish an optimal interval.

## What the simulations compare

This study asks whether a second or third warning reaches the brake
controller soon enough to prevent contact when the first warning is lost.
The primary comparison varies the warning policy within each distributed
vehicle scenario. The domain, zonal and interference comparisons help
explain the result.

```mermaid
flowchart TD
    E[Sample one incident and its road and radio conditions] --> A[One warning at onset]
    E --> B[Same warning at onset and after 30 and 60 ms]
    A --> R[ITS-G5 radio with fading and intermittent interference]
    B --> R
    R -->|First accepted DENM| C[CAN arbitration and ECU execution]
    C --> L[Distributed, domain or zonal actuator]
    L --> S[SUMO motion with car following]
    R -->|No reception| S
    S --> M[Compare first contact within 5 seconds]
```

## Experiment design

The [runner](resilience.py) chooses 48 independent scenario seeds. Each
scenario runs once per layout and warning policy with interference. A
seventh run keeps the distributed single-warning configuration and reduces
the interference power to a negligible level. The 336 runs yield 48
independent units for each comparison. Matching reuses scenario parameters
and the starting random streams. Different event sequences can consume
different draws after the interventions.

Measure one binary outcome per run, rear-to-middle contact by 5 s. Count
a received warning only if the rear DENM service accepts the event.
Compare the same incident under both policies and count changes in both
directions. Include every valid scenario, even when both policies fail.
Reject incomplete or inconsistent output. The sample size limits the
worst-case half-width of a two-sided 95% Wilson score interval for each
collision probability to about 14 percentage points. This is an
exploratory screen with limited sensitivity to small layout differences.

### Scenario distribution

| Input | Values and interpretation |
|---|---|
| Speed | 12 or 16 m/s, identical for all cars at onset |
| Braking limits | Front and middle 8 or 9 m/s², rear 5 or 6 m/s² |
| Initial rear gap | Difference in simultaneous stopping distances from the [clearance study](clearance.md), plus 0.1, 0.3, 0.6, 1, 1.5 or 2 m |
| Driver decisions | Rear SUMO action step and desired time headway both 20 or 100 ms. These vary car-following timing, not a measured human reaction time. |
| Radio distance | Front-to-rear separation 60 or 160 m. The middle car's bumper clearance is independent of this distance. |
| Warning time | Integer milliseconds from 800 through 809 |
| ECU execution | 1, 4 or 8 ms per brake job |
| CAN background | None or 300 lower-priority frames at 253.333 µs spacing starting at 798 ms |
| Co-channel source | 3 ms transmissions, with a fixed sleep per scenario sampled from 4000 through 9000 µs |

Each choice is uniform and independent except where specified. The
Python generator uses seed 127000 plus the scenario index. OMNeT++ uses
seed set 13000 plus that index, with a separate random stream for the
path loss module. SUMO seed 42 stays fixed. The radio model uses a
5 mW front transmitter, 10 MHz bandwidth at 5900 MHz, a −85 dBm receiver
threshold and Nakagami fading with shape 2. A stationary source at
(32, 22) m beside the road emits 0.05 mW bursts. The comparison source
uses 10⁻¹⁵ W with identical scheduling to preserve the topology.

These are deliberately challenging sensitivity choices. They exercise
packet reception in INET and traffic interaction in SUMO. The parameter
mixture is synthetic and has no deployment calibration. A stationary
noise source represents intermittent co-channel energy without modeling
a competing vehicle's MAC. The model omits correlated shadowing and
measured traffic density.

### Implementation and pilot

The [emergency brake app](../../../src/inet/applications/its/sumo/EmergencyBrakeApp.cc)
passes a repetition interval and duration to the existing DENM service.
Both default to zero, preserving a single submission. The service owns
the timer, action identifier, expiry and cancellation. The 90 ms window
excludes its endpoint. The pilot confirmed three submissions at 806,
836 and 866 ms with one event identity and a single rear brake command.
The generic stationary-vehicle event source cannot substitute for this
app because the brake receiver requires emergency braking cause 99/1.

The [wireless network](WirelessBraking.ned) adds a stationary source to
the [integrated vehicle platform](README.md). Disabling display-based
position initialization gives it explicit coordinates in headless runs.
SUMO uses ballistic integration in every arm, a 10 ms traffic step,
a 5 m vehicle length, zero minimum gap and a collision threshold at
physical overlap. The rear assumes a leader braking limit equal to its
own. As in the clearance study, rear insertion checks are disabled to
preserve the specified gap. Car following remains active after insertion.

## How to reproduce the experiment

Use the [platform release build](phase-study.md#reproduce-the-sweep)
with `AutomotivePlatform` and `WirelessNoiseSource` enabled. Rebuild
after changing the emergency brake app. The original simulations used
OMNeT++ 6.5.0 and embedded SUMO 1.25.0. With Python and Matplotlib
available, run from the project root

```sh
cd examples/automotive/platform
python3 check_repetition.py -v
python3 resilience.py --jobs 6 --results results/resilience
```

Choose a fresh output directory and allow about 600 MB. For reanalysis
only, add `--reuse`. Each subdirectory is named `episode-arm` with
zero-based indices. Arms 0 and 1 are distributed, 2 and 3 domain, 4 and 5
zonal, each in single then repeated order. Arm 6 is the distributed
low-interference control. The runner retains SUMO trajectories and
collision records, OMNeT++ scalars, generated inputs and console logs.

The [trial table](resilience.csv) uses m/s for speed, m/s² for lead and
rear braking magnitudes, and metres for gap, margin and distance.
`reaction` is the action step in ms, `cpu` the execution time in ms,
`sleep` the interferer's silent interval in µs, and `onset` the incident
time in ms. `busy_us` includes the brake frame when sent. A blank
`attempt` means the rear accepted no warning. Otherwise it gives the
one-based transmission number identified by the packet tree ID.
`accepted_ms`, `applied_ms` and `slower_ms` use the INET clock.
`contact_ms` uses SUMO's step-start timestamp. INET observes the same
motion sample 10 ms later. Only trials without contact report minimum
clearance and final speed. The model continues after collision without
modeling impact physics.

The [probability estimates](risks.csv) give the event counts and Wilson
intervals. The [paired comparisons](contrasts.csv) count avoided and
new contacts when repeating or removing interference. Positive reduction
means fewer contacts. The two-sided exact McNemar test conditions on
the number of scenarios whose contact outcome changes. When no pair
changes, the p-value is left blank. The test addresses direction among
changed pairs. Overlap between two separate intervals is not a paired
test. Only the distributed warning comparison is primary.

## Verification

The 336 release simulations completed with 336 unique episode and arm
combinations. Every trial's collision classification matched its vehicle
positions, and every rear car without contact had stopped by 5 s.
The analysis matched received packets to the original DENM tree IDs
and checked for missing or duplicate brake commands. It rejected a
mismatched configuration and a copy with a collision record removed.
Reanalysis reproduced all three CSV files and the figure byte for byte.
The Wilson interval and exact paired calculations agreed with SciPy's
binomial routines for all event counts at 48 trials and all discordant
pair counts from 1 through 48, respectively.

The first release run of the existing DENM protocol regression exposed
a separate timestamp conversion problem. An expiry offset exceeding
20 billion ms wrapped to a representable future time when scaled to
simulation ticks. The [ITS position adapter](../../../src/inet/networklayer/geonetworking/ItsPosition.cc)
now rejects out-of-range offsets before scaling. The campaign used the
same pre-fix release library throughout. Its six-second event lifetimes
are within range. Repeating eight selected trials with the corrected
library reproduced every measured field. Those checks covered all three
layouts in episode 39, all three distributed arms in episode 14, and
distributed repetition in episodes 3 and 26.

The focused architecture checks passed for the ITS SUMO applications
and GeoNetworking. Both `DenmDissemination.test` and `ItsPosition.test`
passed in debug and release builds, including new checks at and beyond
the representable time limits. The five [application checks](check_repetition.py)
passed in release mode. They cover default operation, duplicate filtering,
the exclusive repetition window, expiry, cancellation and negative inputs.
The cancellation check counts sender submissions separately from
receiver log messages.
