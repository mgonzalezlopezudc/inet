# When does warning latency change rear-end contact?

**A single 10 ms traffic update changed the outcome in six of 12
matched layout comparisons.** In those six, the domain layout made
contact while the distributed and zonal layouts stopped short. The
comparison deliberately samples narrow margins at one incident phase.
It cannot establish a general ranking of vehicle architectures.

At 12 m/s with a 3.05 m gap and an 8 m/s² middle-car stop, distributed
and zonal control applied the command at 809.488 and 809.507 ms. Both
made the 810 ms SUMO update and stopped with 5 cm remaining. Domain
control applied the command at 812.146 ms via FlexRay. Its first lower
speed appeared at 830 instead of 820 ms. One extra step at 12 m/s
cost 12 cm, more than the remaining margin.

![Rear contact by speed, leader braking, gap and delivery setting](clearance.png)

*Figure 1. Each cell represents one distributed trial through 4 s. The
gap values change between panels and are unevenly spaced. “Clear” means
no observed contact during this window. The extended runs below check
the outage cases through 8 s.*

| Distributed command delivery | Contacts at 12 m/s | Contacts at 18 m/s | Total |
|---|---:|---:|---:|
| No added delay | 2/14 | 2/14 | 4/28 |
| 20 ms added | 4/14 | 6/14 | 10/28 |
| 100 ms added | 8/14 | 8/14 | 16/28 |
| Receiver outage | 12/14 | 14/14 | 26/28 |

With 20 ms of added service the rear travels an extra 24 cm at 12 m/s
and 36 cm at 18 m/s before slowing. That explains why the third column,
35 cm above the reference gap, changes outcome between speeds. In the
eight equal-braking controls no contact occurred, including with outage.
These counts describe selected simulation inputs, not probabilities.

## Architecture comparison

Each cell counts contacts across the same four speed and braking pairs.
The gap margin is relative to the reference defined below.

| Margin | Added output service | Distributed | Domain | Zonal |
|---:|---:|---:|---:|---:|
| +5 cm | 0 ms | 0/4 | 4/4 | 0/4 |
| +35 cm | 0 ms | 0/4 | 0/4 | 0/4 |
| +35 cm | 20 ms | 2/4 | 4/4 | 2/4 |

All three layouts agreed in the other six comparisons. The middle car
brakes independently, so none of these differences can result from a
change in the immediate leader's command.

## Extended outage check

In the main grid the 18 m/s outage cases all made contact. Some rear
cars in the other outage cases were still moving at 4 s. The
[36 additional runs](extended.csv) extended all 30 outage cases to 8 s
and added three larger gaps per braking level at 18 m/s. All 30 repeated
trajectories matched through 4 s and their contact classifications held.

| Middle braking at 18 m/s initial speed | Extra gaps with contact and SUMO time | Extra gap without contact |
|---|---|---:|
| 8 m/s² | 22.75 m at 4.07 s, 28.75 m at 4.60 s | 36.75 m |
| 9 m/s² | 25 m at 4.04 s, 31 m at 4.63 s | 39 m |

All four additional contacts would have been missed at 4 s. Both
remaining cars stopped with only 1 mm clearance under this zero-minimum-gap
model. These are sampled gaps, not estimates of a safe threshold.

## Research question

This follow-up to the [braking study](braking.md) tests whether a warning
can make the difference between stopping short and overlapping the car
ahead. Count a trial once at its first rear-to-middle collision. Check the
event independently against the two vehicle positions. Compare outcomes
at identical speeds, braking limits and gaps before comparing layouts.

## Constructing a short-gap test

```mermaid
flowchart TD
    F[Front car brakes and sends one warning] --> W{Rear receives warning?}
    W -->|Yes| P[CAN and layout-specific command path]
    P --> D[ECU output service and actuation]
    D --> R[Rear brakes at up to 6 m/s²]
    W -->|No| C[SUMO car following]
    M[Middle car brakes independently] --> C
    C --> R
    M --> G[Measure bumper clearance every 10 ms]
    R --> G
    G --> X[Check first overlap against SUMO collision XML]
```

All three cars start at the same speed. The front and middle cars request
a stop at 808 ms. Only the front broadcasts. The middle car is the
immediate obstacle. The rear can brake in response to the warning or
through ordinary SUMO car following, whichever limits speed first.

For a starting speed *v* and middle braking magnitude *a*, use the
difference between simultaneous constant-deceleration stopping distances
as a reference gap in metres.

```text
reference = v² / (2 × 6) − v² / (2 × a)
```

| Initial speed | Middle brakes at 8 m/s² | Middle brakes at 9 m/s² |
|---|---:|---:|
| 12 m/s | 3.00 m | 4.00 m |
| 18 m/s | 6.75 m | 9.00 m |

This reference selects test points. SUMO determines the actual motion.
For each row and column, add −0.25, 0.05, 0.35, 1, 3, 7 and 12 m to
the reference. Cross these gaps with 0, 20 and 100 ms of added ECU output
service and a rear receiver outage. The outage removes the only warning.
The added service delays the command after computation. It does not
change over-the-air propagation. These 112 distributed trials isolate
onboard delay and complete warning loss at a fixed incident phase.

Repeat the +0.05 m case with no extra delay and the +0.35 m case with
0 and 20 ms extra delay for domain and zonal control. These 24 additional
trials probe whether natural layout delays can change the outcome.
Eight distributed controls match the shortest gap in the 8 m/s² group
at both speeds and all four delivery settings with both cars limited
to 6 m/s². Keep all 144 trials separate from pilot runs.

## Pilot and measurement choices

The first pilot at 12 m/s requested a 4.05 m gap. SUMO inserted the rear
at 60 ms while the middle entered at 10 ms, giving 4.65 m at braking.
Disabling only the rear vehicle's insertion checks restored the requested
gap. The runner checks each pre-incident trajectory. The normal speed
constraints remain active throughout the trial.

These are deliberately adverse sensitivity settings. SUMO's assumed
leader deceleration is 6 m/s², so the follower underestimates a middle
car capable of 8 or 9 m/s². Each car has a 5 m length, zero minimum gap,
a 50 ms desired time headway and no driver noise. The faster-braking cars
have matching normal and emergency deceleration limits. The rear's limits
and requested braking are all 6 m/s². These choices allow a late warning
to have consequences even with car following enabled. They do not model
typical drivers or provide real-world safe distances.

SUMO uses a zero minimum-gap collision threshold and continues with a
warning after contact. Post-contact motion has no impact dynamics.
Report only first contact and avoid inferring damage from continued motion.

## Verification and reproduction

Across the [144 main runs](clearance.csv), all 66 trials with a SUMO
collision also showed negative bumper clearance in the trajectory.
The other 78 had neither. In 60 contact trials both records first showed
contact on the same step. In six trials the trajectory showed up to 1 mm
of overlap one step earlier. For example, at 18 m/s, 8 m/s² middle
braking, 7.10 m gap and 20 ms added service, distributed control showed
1 mm overlap at 3.760 s and SUMO reported contact at 3.770 s. The
analysis preserves both times. It does not infer a precise contact
instant between samples.

The tables give absolute simulation timestamps in milliseconds.
`first_overlap_ms` and `sumo_contact_ms` use SUMO step-start labels.
INET observes motion at the end of that step, 10 ms later.
`first_slower_ms` and `actuator_ms` use INET time. `closing_mps` is
rear speed minus middle speed at the first sampled overlap. Minimum
clearance is reported only for runs without contact. Blank output time
with outage 1 means no warning reached the rear ECU.

Use the [SUMO-enabled release environment](phase-study.md#reproduce-the-sweep)
with Python and Matplotlib. The campaign used OMNeT++ 6.5.0, embedded
SUMO 1.25.0, OMNeT++ seed set 0 and SUMO seed 42. From the repository root

```sh
cd examples/automotive/platform
python3 clearance.py --jobs 6 --results results/clearance
```

Choose a new results directory for each run. Allow about 300 MB.
The [runner](clearance.py) generates the routes and configurations,
checks the logs, scalar files, collision records and trajectories, then
writes both tables and the plot. Directory numbers are zero-based row
indices in each table, under `extended/` for the longer runs. Add
`--reuse` to reanalyze a complete campaign. Verification included
mismatched settings and a copy with the collision record removed.
The analysis rejected both types of invalid input.
