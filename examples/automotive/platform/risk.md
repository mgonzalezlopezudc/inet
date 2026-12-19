# Can a sender use stopping margin to time a brake warning?

**Adding the stopping estimate reduced contacts from 36 to 27 in 128
matched episodes.** Fixed 15 ms repetition recorded 26 contacts but used
more radio time. Keep that fixed policy as a benchmark. The sender
misclassified nearly half of the available estimates, so the next
experiment should vary how much it knows about braking capability.

This experiment compares a policy based on the estimated time left to
brake with the [channel-load policy](adaptive.md) and fixed 15, 30 and
45 ms repetition intervals. The primary comparison is the change in
rear-end contact when adding the stopping-margin estimate to the
channel-load policy. Each episode supplies one matched observation.

![Contact probabilities and estimated versus reference delay budgets](risk.png)

*Figure 1. Panel A includes all 128 episodes per policy. The bars show
uncertainty for individual proportions. Panel B excludes two episodes
with missing reports. Orange points fall on opposite sides of the
urgency threshold in the sender and reference calculations.*

## What changed in the matched episodes

| Policy | Contacts | Received by 50 ms | Mean sender airtime (µs) | Mean rear busy time (%) |
|---|---:|---:|---:|---:|
| Fixed 15 ms | 26 | 116 | 1964 | 26.40 |
| Fixed 30 ms | 30 | 113 | 1220 | 26.02 |
| Fixed 45 ms | 41 | 111 | 972 | 25.91 |
| Load only | 36 | 113 | 1468 | 26.17 |
| Risk + load | 27 | 119 | 1522 | 26.19 |

The sender changed the interval in 63 episodes relative to load alone.
Nine contacts disappeared and none appeared, a reduction of 7.03
percentage points (two-sided exact McNemar p = 0.00391). Eight of those
nine occurred with competing packets every 4 ms. In episode 2053,
switching from 45 to 15 ms brought first receipt forward from 46.04 to
26.03 ms. Both were within 50 ms, yet only the earlier delivery avoided
contact. The common delivery cutoff cannot predict each outcome.

Compared with fixed 15 ms, the combined policy saved 22.5% of mean
sender airtime across the observation window. It avoided two contacts
and added three. Five discordant pairs give little evidence about the
difference in contact probability. These data cannot establish
equivalence. Comparisons beyond load alone are exploratory.

## What the sender knows

The front car brakes and sends a decentralized environmental notification
message (DENM). The middle car brakes independently at the same time.
The rear car responds to the warning through the distributed controller
or follows the middle car through SUMO. The front estimates the gap
between the other two cars using Cooperative Awareness Messages (CAMs)
that its own radio received before the event. The sender knows the two
station identifiers and their order. It has no access to the other
cars' live SUMO state, future packet losses or actual braking limits.

```mermaid
flowchart TD
    L[CAM from middle car, station 11] --> V{Both CAMs usable?}
    F[CAM from rear car, station 12] --> V
    V -->|Yes| P[Project positions to onset and estimate bumper gap]
    P --> U{Estimated delay budget at most 50 ms?}
    U -->|Yes| A[15 ms]
    U -->|No| C{Busy ratio at least 20%?}
    C -->|No| B[30 ms]
    C -->|Yes| D[45 ms]
    V -->|No| X{Busy ratio at least 20%?}
    X -->|No| A
    X -->|Yes| D
```

*Figure 2. The sender selects once at brake onset. The fallback uses
only congestion. A missing congestion estimate counts as below threshold.
A 90 ms window excludes its endpoint, so 15, 30 and 45 ms give six,
three and two submissions, respectively. Medium access can delay them.*

The [application](../../../src/inet/applications/its/sumo/EmergencyBrakeApp.cc)
keeps the most recent report from each station. It unwraps the 16-bit
generation timestamp and rejects reports at least 500 ms old. A new
unavailable position, heading or speed invalidates older information.
The moving follower must be behind the leader and both must be behind
the sender with headings within 10 degrees of its direction. These
checks assume a known pair on a straight road. They do not identify
lanes, curves or cut-ins.

Project both front-bumper positions onto the sender's forward axis.
Advance each by reported speed times age. Subtract the follower position
and the 5 m leader length from the projected leader position to obtain
the estimated gap. Using metres and seconds, calculate

```text
available distance = estimated gap + middle speed² / (2 × 8.5)
required distance  = rear speed² / (2 × 5.5)
delay budget       = (available distance − required distance) / rear speed
```

At 12 m/s for both cars and a 5 m gap, the estimated budget is about
32 ms. Even with a busy channel the sender requests 15 ms repeats.
Negative values count as urgent. This is a constant-speed reaction
followed by constant braking approximation. It does not predict whether
a specific repetition will arrive or model the ECU and network delays.

## Why the estimate can be wrong

In 126 episodes both reports were usable. Absolute gap error averaged
4.64 cm (median 4.12 cm, maximum 14.78 cm). The sender correctly
identified 34 of 68 urgent cases and 30 of 58 relaxed cases. Replacing
its estimated gap with the true gap changed **zero** classifications.
Replacing the assumed braking limits as well changed 62. In episode
2000 the sender estimated 9.83 m instead of 9.90 m, yet predicted a
100.74 ms budget where the simulated limits gave 18.75 ms. The two
missing rear reports in episodes 2002 and 2091 triggered the fallback.

Could the mix of intervals alone explain the improvement? In a post hoc
check, hold the two fallbacks fixed. Within each load level, assign 15 ms
to any 31 of the 63 usable episodes and the relaxed interval to the
other 32. Use the matched fixed runs to count contacts for every such
assignment. The [analysis](risk.py) counts combinations by the number
of fast intervals and contacts, then combines the two load levels.
The average was 31.06 contacts and 1.32% of assignments produced 27 or
fewer. This suggests that which episodes received fast repeats mattered
in this sample. It does not validate the urgency threshold. Six of the
eight gains under heavier traffic came from episodes the reference
classified as relaxed. The reference omits radio and controller delays.

## Experiment design and pilot

The earlier study braked before the first vehicle CAMs. This study moves
braking to 1500–1509 ms and the competing traffic to 1000–1900 ms. The
CAN burst, when enabled, begins at 1498 ms. The observation window for
airtime and occupancy is [1500, 1800) ms. Runs last 6 s. In pilot 1902
the CAMs were 128 and 440 ms old. Projection yielded 11.726 m for an
actual gap of 11.600 m. The six pilots are excluded from the comparison.

The [runner](risk.py) draws 128 fresh episodes numbered 2000–2127.
Each runs under all five policies for 640 simulations. The competing
source sends 1200-byte packets every 20 ms in even episodes and every
4 ms in odd ones. OMNeT++ seed sets 15000–15127 are reused across
policies within an episode. Python uses seed 127000 plus the episode
index. SUMO seed 42 stays fixed. The same radio noise, Nakagami fading
and [vehicle model](resilience.md#scenario-distribution) apply throughout.

Initial speeds are 12 or 16 m/s. The middle car brakes at 8 or 9 m/s²
and the rear at 5 or 6 m/s². Their true initial gap equals the difference
in simultaneous braking distances plus 0.1, 0.3, 0.6, 1, 1.5 or 2 m.
The sender uses the midpoints of those braking ranges in every run.
The rear car-following action interval is 20 or 100 ms. Radio separation
is 60 or 160 m. CPU execution takes 1, 4 or 8 ms. The CAN bus has either
no competing traffic or 300 lower-priority frames at 253.333 µs spacing.
These are synthetic stress conditions, not measurements of deployed cars.

For each policy count contacts by 6 s, first warning receipt within
50 ms, total sender radio transmission time and the rear's local channel
busy ratio. Only the analysis uses the actual gap and braking limits to
calculate a reference delay budget. Classify that budget with the same
50 ms threshold to distinguish estimation errors from delivery failures.
Reject incomplete or inconsistent trials. Count every fallback case.
At 128 episodes, a Wilson interval has a worst-case half-width of about
8.5 percentage points. Treat smaller differences cautiously.

## Reproduction and verification

Use the [platform environment](README.md) with SUMO, a release build
and Matplotlib. Choose a fresh results directory with at least 1.2 GB
free. To analyze existing output add `--reuse` to the last command.

```sh
cd examples/automotive/platform
python3 check_repetition.py -v
python3 risk.py --jobs 6 --results results/risk
```

The [trial table](risk.csv) extends the [load study](adaptive.md) with
the run length in seconds. Rows labelled `risk` add both report ages
in milliseconds, estimated gap in metres, estimated and reference delay
budgets in milliseconds and the decision. Missing estimates are blank.
`adaptive` means load alone. The [summary](risk-summary.csv) separates
the two traffic levels. The [paired counts](risk-pairs.csv) show changes
when replacing each reference policy with the combined policy.

All 640 simulations completed. The analysis checked received CAM ages,
the budget calculation and the selected interval. Every combined run
matched its selected fixed run on all shared outcome fields. SUMO
contact records agreed with negative sampled gaps. Every rear car
without contact stopped by 6 s. Deliberately changing a logged age or
budget caused the analysis to reject the record.

Debug and release builds and the scoped architecture check passed.
All 12 release application checks passed, including stale, missing and
reversed reports. CAM dissemination, DENM dissemination and ITS position
regressions passed. Reanalyzing the earlier 640 runs produced identical
tables and figures after the shared runner changes.
