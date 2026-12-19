# Can local radio measurements replace advance notice?

**Keep local sensing optional and randomize competing packet timing
in future studies.** In early bursts the local policy detected a busy
channel in 56 of 64 episodes where the effective ratio stayed below
20%. It changed 31 decisions but prevented only one contact and added
none. The reduction of 1.56 percentage points fell short of the
five-point target (two-sided exact McNemar p = 1).

| Traffic condition | Measured contacts | Local contacts | Notice contacts |
|---|---:|---:|---:|
| Early burst with random phase | 14 | 13 | 13 |
| Burst just after onset with random phase | 10 | 10 | 10 |
| False announcement | 9 | 9 | 8 |
| Exactly simultaneous control | 28 | — | — |

![First submission delivery and contact by policy and traffic condition](localbusy.png)

*Figure 1. Each setting uses the same 64 episodes. Panel A counts
warnings received from the initial submission. Panel B includes all
episodes, including complete losses. The aligned control isolates
the timing of competing traffic under the measured policy.*

The largest difference came from moving the competing stream by
36–3936 µs after brake onset. First-submission delivery rose from
6 to 51 episodes. Contacts fell from 28 to 10, with 18 avoided
and none added. The measured policy selected identical intervals
in every aligned and randomized pair. The shift gave the initial
warning a head start, so this comparison describes sensitivity to
relative timing. It cannot establish how often synchronized starts
occur on real roads.

In episode 6063 the local radio measured 20.352% and the effective
ratio was zero. Selecting 15 ms instead of 30 ms moved receipt from
30.25 to 26.31 ms after onset. The rear car first slowed one 10 ms
SUMO update earlier and stopped with 0.12 m clearance. This was the
only early-burst episode in which the choice changed contact.

False notice changed 36 intervals. It helped once, in episode 6035,
where the rear car missed all three warnings under 30 ms spacing
and received a warning after 25.83 ms under 15 ms spacing. Noise
remained present even with the competitor silent. One changed
outcome cannot establish that false notices are beneficial or
harmless. All notice runs selected 15 ms, so the results also describe
fixed fast repetition in this sample.

## Experiment design

The [onset study](onset.md) found that the local radio could detect
a burst before the scheduler's effective channel busy ratio reached
20%. Its competing packets were synchronized with braking. This
experiment tests the local signal in the running brake application
with randomized packet timing. It also checks the cost of acting on
notice when the competitor never transmits.

Use 64 fresh episodes (6000–6063), with the same vehicles, ECU phase,
radio seed and noise settings across all ten runs in each episode.
The primary comparison is the reduction in rear-end contact by 6 s
from enabling local sensing during an early burst. Count avoided and
added contacts within episodes. Use a two-sided exact McNemar test.
A five percentage point reduction would warrant a larger study. The
worst-case 95% Wilson half-width at one setting is 12 percentage points,
so this screen has limited precision. Include missing warnings, require
every matched set and exclude pilot episode 5900.

| Case | First competing packet relative to braking | Policies |
|---|---|---|
| Early | −60 ms plus random phase | Measured, local, notice |
| At onset | 0 ms plus random phase | Measured, local, notice |
| False announcement | No competing packets | Measured, local, notice |
| Aligned control | Exactly 0 ms | Measured |

Draw one phase uniformly from 1–3999 µs per episode and reuse it
across the randomized cases. This shifts the entire stream while
preserving the 4 ms packet spacing. Each real burst contains 75
broadcasts of 1200 bytes. The false announcement uses the same
nominal start as the early burst with zero packets. It retains
intermittent noise, vehicle traffic and all onboard work.

## What changed in the running model

The [brake application](../../../src/inet/applications/its/sumo/EmergencyBrakeApp.cc)
selects one repetition interval at brake onset. The effective channel
busy ratio comes from [ITS-G5 congestion control](../../../src/inet/linklayer/ieee80211/itsg5/ItsG5Dcc.h).
It normally follows the GeoNetworking global estimate and falls back
to the radio's local measurement when the global estimate is unavailable.
The [earlier signal traces](onset.md#why-the-estimate-can-lag) show
how the global estimate can lag a recent increase in traffic.

The new `useLocalBusyRatioForDeadline` parameter defaults to false.
It requires a congestion source and two deadline tables. When enabled,
the application also reads the last local sample from the same
controller. A local sample at or above the configured threshold is
sufficient to select the heavy table. A missing local sample cannot
override the original decision. The controller's admission logic
and the warning format stay unchanged.

```mermaid
flowchart TD
    C[Brake onset] --> V{Both vehicle reports usable?}
    V -->|No| F[Keep effective-ratio fallback]
    V -->|Yes| E{Effective ratio at least 20 percent?}
    E -->|Yes| H[Heavy table]
    E -->|No| P{Policy}
    P -->|Measured| L[Light table]
    P -->|Notice| H
    P -->|Local| R{Local ratio at least 20 percent?}
    R -->|Yes| H
    R -->|No| L
    L --> D[Look up interval for remaining radio time]
    H --> D
    D --> S[Submit three warnings]
    F --> S
```

*Figure 2. Each decision uses information available at brake onset.
The notice policy assumes the sender has been told to expect a burst.
In the false case the same configuration is used and the competitor
stays silent. Notice is supplied offline with no signaling cost.*

The [deadline table](deadline-calibration.csv) selects 15 ms in every
heavy slot. Under light traffic, 40 to less than 60 ms of remaining
time or at least 70 ms selects 30 ms. The other slots select 15 ms.
Missing or stale vehicle reports retain the original fallback based
only on the effective ratio. A prediction of heavy traffic therefore
cannot change every decision.

In the early pilot the effective ratio was 0% and the local sample
was 22.048%. The measured policy selected 30 ms. The live local policy
and the notice policy selected 15 ms. When the competitor was silent
the local sample was 0% and the local policy kept 30 ms.

## Reproduction and checks

Use the [platform environment](README.md) with a rebuilt release
library, SUMO, Matplotlib and a fresh output directory with 1.5 GB free.

```sh
cd examples/automotive/platform
python3 check_repetition.py -v
python3 localbusy.py --jobs 6 --results results/localbusy
```

Add `--reuse` to validate and analyze completed runs. The
[runner](localbusy.py) retains the [preemptive ECU workload](queueing.md)
and [deadline model](deadline.md). Every run lasts 6 s. The three
warning submissions occupy 744 µs at this radio rate. The sender
airtime statistic includes other traffic in the 300 ms window
starting at 1.5 s. The vehicle draw, processor phase and radio phase
use Python seeds 127000, 631000 and 971000 respectively, each plus
the episode number. OMNeT++ seed sets 19000–19063 repeat within each
episode. SUMO seed 42 stays fixed.

The [trial table](localbusy.csv) records the effective and local ratios,
the selected interval, delivery, actuation and contact. The
[summary](localbusy-summary.csv) reports individual Wilson intervals,
busy counts and first-submission deliveries. The [paired results](localbusy-pairs.csv)
compare each alternative with the measured policy in the same case.
The aligned comparison instead measures the effect of shifting the
competing stream while keeping the measured policy. Reductions are
fractions. Empty test fields indicate no discordant pairs.

The analysis checks the configured interval tables and sensing option.
It reads the last local and global samples strictly before the brake
timer and checks both against the live decision. The local run must
match the notice run when the local measurement reaches 20% and the
measured run otherwise. This includes receipt, actuator timing, contact
and all other shared fields. Relabeling the measured pilot as either
alternative triggered the expected rejection.

Two earlier measured runs (5000 and 5002 with the burst at −200 ms)
reproduced their original records after rebuilding with the new option
disabled. Debug and release builds and both scoped architecture checks
passed. The CAM, DENM, ITS position and GeoNetworking congestion
regressions passed.

All 640 main simulations and 16 release application checks passed.
The regression for pilot 5900 requires the local ratio to be above
threshold while the effective ratio is below it. An independent
count from SUMO collision files reproduced all ten contact totals.
Every rear vehicle without contact had stopped by 6 s.
