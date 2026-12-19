# How much does knowledge of braking capability help?

**Keep the fixed 15 ms and midpoint policies as benchmarks.** Accounting
for bounded estimation error avoided three contacts and added one
compared with the point estimate. That net reduction of 1.56 percentage
points fell short of the five-point target and cost 25.7% more sender
airtime. Knowing the exact braking limits improved classification but
produced the most contacts among the three new policies.

This follow-up reuses the 128 [stopping-margin episodes](risk.md).
Each episode holds the vehicles, radio seed, interference and onboard
workload fixed across policies. Three new live simulations per episode
compare the same CAM observations under different braking assumptions.
Since the first study motivated this comparison, it is exploratory.

## Decision and design

Compare the bounded policy with the point estimate on contact by 6 s.
A reduction of at least five percentage points with less airtime than
fixed 15 ms would warrant independent confirmation. Conservative
estimates could prevent late warnings, or simply spend more airtime
on vehicles that would stop anyway. Count every fallback and require
all 128 pairs. At this size the worst-case 95% Wilson half-width for
one contact rate is 8.5 percentage points. Report discordant pairs.

The cars cruise at constant speed before onset. Their CAMs reveal
speed and position but cannot identify maximum braking capability.
We simulate a separate capability estimate for each car by adding an
independent uniform error between −0.5 and +0.5 m/s² to its configured
braking magnitude. This range matches half the spacing between the
two simulated levels per role. It is a sensitivity assumption. No
capability information is transmitted over the radio.

```mermaid
flowchart TD
    C[Configured braking limits] --> K[Known limits for diagnosis]
    C --> E[Add independent bounded errors]
    E --> P[Point estimates]
    E --> B[Stronger leader and weaker follower within error bounds]
    P --> D[Delay budget using received CAMs]
    B --> D
    K --> D
    D --> U{At most 50 ms?}
    U -->|Yes| F[15 ms]
    U -->|No| R[30 ms or 45 ms by channel load]
```

*Figure 1. Three separate runs use the same sender logic. When a report
is missing, each falls back to the original congestion rule.*

The point policy passes the two noisy braking estimates to
[`EmergencyBrakeApp`](../../../src/inet/applications/its/sumo/EmergencyBrakeApp.cc).
The bounded policy adds the error radius to the leader estimate and
subtracts it from the follower estimate. A stronger leader stops sooner,
and a weaker follower takes longer to stop. These endpoints give the
smallest delay budget compatible with the assumed bounds. This only
covers braking uncertainty. The CAM gap, radio delay and onboard
processing can still be wrong or unknown. The known-limits policy
retains the same CAM gap and uses the exact simulated braking magnitudes.

## Results on the same 128 episodes

| Policy | Contacts | 15 ms selections | Mean sender airtime (µs) |
|---|---:|---:|---:|
| Fixed 15 ms, earlier study | 26 | 128 | 1964 |
| Midpoint assumptions, earlier study | 27 | 63 | 1522 |
| Known limits | 34 | 63 | 1511 |
| Point estimates | 31 | 64 | 1520 |
| Conservative bounds | 29 | 121 | 1912 |

![Urgency classification errors and sensitivity of contacts to braking uncertainty](capability.png)

*Figure 2. Panel A counts missed urgent cases and unnecessary urgency
relative to the 50 ms stopping calculation. Panel B varies the error
radius. Shading describes variation from changing the estimates alone.
It does not measure uncertainty across traffic scenarios.*

All six errors with known limits occurred exactly at the 50 ms reference
boundary, where a small positive gap error changed the decision. The
bounded policy caught all 68 urgent cases but also marked 52 of 58
relaxed cases urgent. Two missing reports triggered the fallback for
all policies. Of 128 episodes, just four changed contact status between
the point and bounded policies (two-sided exact p = 0.625). All four
changes occurred under heavy traffic. This sample gives little evidence
for a reliable reduction.

## What goes wrong with a precise estimate

In episode 2031 both vehicles travelled at 16 m/s. The middle car
could brake at 8 m/s² and the rear car at 6 m/s². Using these limits
and a 6.187 m gap from received reports, the sender calculated 53.35 ms
of spare time. The true gap was 6.3333 m, giving 62.50 ms. Both values
exceeded the 50 ms threshold.

| Assumptions in episode 2031 | Repeat interval | First receipt after onset | Outcome |
|---|---:|---:|---|
| Earlier midpoints, 8.5 and 5.5 m/s² | 15 ms | 26.33 ms | 0.680 m minimum gap |
| Known limits, 8 and 6 m/s² | 45 ms | Never | Contact at simulation time 3.32 s |

The 45 ms choice left only two warning submissions in the 90 ms
window. The earlier policy made six submissions and the second reached
the rear car. A good estimate of how late braking can start says little
about whether the radio will deliver a warning before then.

## Error sensitivity and reproduction

The [runner](capability.py) uses episodes 2000–2127, including 64 at
each competing load. It keeps the [original timing, workload, radio
settings and seeds](risk.md#experiment-design-and-pilot). The two
uniform errors use Python seed 511000 plus the episode number, with
the leader drawn first. The runner rounds the effective assumptions
to six decimal places in m/s². Episode 2000 was checked in a pilot
and appears once per policy in the analysis.

The sensitivity analysis varies the error radius over 0, 0.1, 0.25,
0.5 and 1 m/s². It recomputes each decision using the recorded CAM gap
and channel state and looks up that episode's corresponding fixed run
in the [earlier table](risk.csv). This works because the policy selects
an interval just once. It would need new simulations if later reports
could change the decision. For each radius we also redraw the two errors
500 times by adding 1000 times the draw index (1–500) to the seed.
Each draw uses common random numbers across policies and radii. These
are repeated calculations on 128 episodes, not additional traffic trials.

At ±0.5 m/s², the point policy averaged 32.07 contacts across redraws
and the bounded policy averaged 27.35. The middle 90% of bounded counts
ran from 27 to 28, so the 29 in the live comparison was unusually high.
The estimated benefit is sensitive to which vehicles receive which
errors. Even the mean reduction of 4.73 contacts per 128 episodes
(3.69 percentage points) falls short of the target. At ±1 m/s² the
bounded policy selected 15 ms in 126 episodes on the initial draw.
Larger uncertainty effectively pushes this policy toward fixed fast
repetition.

The next experiment should estimate the probability of delivery before
the braking deadline under each interval. Compare that rule against
fixed 15 ms and the earlier midpoint policy on fresh episodes with a
common airtime budget. The main question is whether the sender can
recognize when a slower interval risks losing every warning.

### Running the study

Use the [platform environment](README.md) with SUMO, a release build,
Matplotlib and a fresh results directory with at least 1 GB free.

```sh
cd examples/automotive/platform
python3 capability.py --jobs 6 --results results/capability
```

Add `--reuse` to validate and analyze existing simulation output.
The [trial table](capability.csv) adds effective braking assumptions
in m/s² to the original fields. The [summary](capability-summary.csv)
includes 95% Wilson intervals and counts of 15 ms selections (`fast`).
The [paired comparisons](capability-pairs.csv) count contacts avoided
and added relative to each reference with a two-sided exact McNemar
test. The [sensitivity table](capability-sweep.csv) separates the first
draw from the distribution of contact counts on redraws.

### Verification

All 384 runs completed. Each run matched its selected fixed control on
shared outcomes, including contact, latency and sender airtime. The
recorded gap and report ages matched the earlier midpoint run. All
rear vehicles without contact stopped by 6 s. Replay matched every
live decision at zero and ±0.5 m/s². An independent calculation using
the difference in stopping distances reproduced both redraw means at
±0.5 m/s². Presenting the point run as the known-limits case triggered
the expected parameter mismatch. A fresh midpoint run for episode 2000
matched the original record. Reanalysis of the earlier 640 runs
reproduced the original tables and figure byte for byte.
