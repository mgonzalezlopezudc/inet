# Does advance notice of congestion improve brake warnings?

**Keep fixed 15 ms repetition as the benchmark.** With perfect notice,
the sender chose 15 ms in all 320 cases where the burst overlapped the
warning window. That schedule recorded 153 contacts compared with 160
using measured congestion. The estimated reduction was 2.19 percentage
points (paired 95% bootstrap interval −0.31 to +5.63). It fell short
of the five-point target and remains uncertain. This comparison cannot
show that advance notice adds value over always using 15 ms.

| Burst start | Busy at decision | Interval changed | Contacts, measured | Contacts, announced |
|---|---:|---:|---:|---:|
| −200 ms | 17 | 29 | 41 | 38 |
| −60 ms | 0 | 35 | 35 | 33 |
| −20 ms | 0 | 37 | 37 | 35 |
| 0 ms | 0 | 37 | 34 | 35 |
| +20 ms | 0 | 37 | 13 | 12 |
| +100 ms | 0 | 0 | 12 | 12 |

![Busy detections, interval changes and paired policy contact rates](onset.png)

*Figure 1. Each row of the table and each offset in the figure covers
64 episodes. The bars in panel B describe individual proportions.
The primary interval above uses matched outcomes across offsets.*

Advance notice avoided 11 contacts and added four. Only six episodes
contributed a nonzero net difference across the five overlapping
offsets. In episode 5003 earlier repeats prevented contact at four
offsets. In episode 5017 they prevented contact at −200 ms but added
one at −20 ms, where first receipt shifted from 30.25 to 51.25 ms.

The largest observed change came from **when traffic started**. With
simultaneous starts, only seven rear vehicles received the first
submission. With a 20 ms delay, 52 did. All tested offsets are multiples
of the competitor's 4 ms packet spacing. Whenever the burst had already
started, a competing packet was scheduled exactly at brake onset.
The jump may depend on that alignment. The next test should randomize
packet phase within each 4 ms period and include bursts that never
occur to measure the cost of false announcements.

## Experiment design

A competitor starts a 300 ms burst at −200, −60, −20, 0, +20 or
+100 ms relative to braking. Negative offsets mean the burst begins
before the warning. The same 64 fresh episodes (5000–5063) run under
both policies at all six offsets. The 768 simulations represent 64
independent scenario draws. The pilots (4900 and 4907) are excluded.
Every pair must pass validation.

The primary outcome is contact by 6 s. We average the paired reduction
from advance notice across the five offsets that overlap the 90 ms
submission window, weighting each equally. The +100 ms offset checks
that both policies behave identically outside that window. We resample
complete episodes 10,000 times, keeping all offsets and policies together.
A reduction of five percentage points would justify a larger campaign.
This is an exploratory screen. At one offset the worst-case 95% Wilson
half-width for a contact rate is about 12 percentage points.

The measured policy uses the [existing deadline lookup](deadline.md).
The announced policy knows the competing transmitter's schedule at
decision time. When the burst overlaps the submission window it uses
the previously calibrated heavy-traffic entries even if the latest
measurement is below 20%. Both retain the same fallback for unusable
vehicle reports. Neither policy changes MAC congestion control. The
announcement is supplied as scenario configuration. There is no
simulated announcement message, prediction error or signaling cost.

## What the sender sees

The front car brakes and sends a warning. A second car brakes at the
same time. The rear car can react to a warning through its controller
or follow the second car through SUMO. The sender estimates the time
left for radio delivery from received vehicle reports, braking
assumptions and the processing allowance. It selects a repetition
interval once. Both policies submit three warnings. The simulator
checks that the transmitter spends 744 µs on warning-length frames.

```mermaid
flowchart TD
    L[Local radio measures occupied time] --> G[GeoNetworking updates the global estimate]
    N[Neighbor reports] --> G
    G --> D[Effective busy ratio at brake onset]
    D --> M{At least 20 percent?}
    M -->|Yes| H[Heavy traffic table]
    M -->|No| Q{Advance notice of overlap?}
    Q -->|Yes| H
    Q -->|No| B[Light traffic table]
    H --> I[Select interval using remaining radio time]
    B --> I
    I --> S[Submit three warnings]
    D --> A[MAC admission]
    S --> A
```

*Figure 2. Only the announced policy receives the schedule information.
Both policies still use measured congestion for medium access. The
diagram shows the path for usable vehicle reports.*

The [calibration](deadline-calibration.csv) selects 15 ms in every
heavy-traffic slot. Under light traffic it selects 30 ms for 40 to
less than 60 ms of remaining time and for at least 70 ms. Other slots
use 15 ms. The announced policy can therefore help only if the original
choice would have been 30 ms. Even with perfect notice the rule can
hurt if 30 ms spacing happens to avoid a lost delivery. With no usable
pair of reports both policies use the ordinary load fallback of 15 ms
below the busy threshold and 30 ms otherwise.

## Why the estimate can lag

The sender's [congestion controller](../../../src/inet/linklayer/ieee80211/itsg5/ItsG5Dcc.h)
prefers a finite global busy ratio to its latest local radio value.
The [GeoNetworking update](../../../src/inet/networklayer/geonetworking/GeoNetworkingCongestion.cc)
runs every 100 ms after an initial random phase. It combines the
previous local sample with summaries of neighbor reports before
storing the current local sample for the next update. A recently
emitted value can therefore describe an earlier channel state.

![Local and effective channel busy ratios in two episodes](onset-trace.png)

*Figure 3. Both bursts started 200 ms before braking. The local radio
and effective decision input are recorded at their native event times.*

In episode 5000 the local ratio reached 41.14% at −105 ms and 42.40%
at −5 ms. The effective input remained at 0% until +3.81 ms. The
sender had already selected its interval. In episode 5002 the
effective ratio crossed the threshold at −43.08 ms. The two examples
illustrate why a single fixed lag cannot describe every episode.

## Can the local measurement close the gap?

**The local replay matched the contact count with advance notice at
−200 and −60 ms.** At −20 ms neither measurement had crossed the
threshold before braking, so the replay recovered none of the two
net contacts avoided by advance notice.

| Burst start | Local ratio ≥20% | Effective ratio ≥20% | Replay changed interval | Contacts in replay |
|---|---:|---:|---:|---:|
| −200 ms | 64 | 17 | 29 | 38 |
| −60 ms | 58 | 0 | 32 | 33 |
| −20 ms | 0 | 0 | 0 | 37 |

An exploratory replay uses the heavy-traffic table if **either** the
effective ratio or the last completed local measurement reaches 20%.
It checks the three negative offsets. The competitor has no history
to measure if it starts at or after braking. In 192 extra runs the
sender records local and global ratios. These runs repeat measured
cases and do not increase the number of independent episodes.

The replay uses only samples strictly before the onset timestamp.
For each episode it takes the measured outcome unless the local flag
calls for the heavy table, in which case it uses the matched announced
outcome. This is possible because only the interval choice changes.
The radio, traffic and processor run with the same configuration in
both cases. A policy that revises its decision later would require
new live runs. The local rule uses saved outcomes and leaves congestion
control unchanged.

## Reproduction

The [runner](onset.py) uses the [queueing experiment](queueing.md)
with preemption enabled. A background task requires 30 ms of each
40 ms period. New episodes use Python seeds 127000 plus the episode
number for scenario conditions and 631000 plus the episode number
for background job phase. OMNeT++ seed sets 18000–18063 repeat across
policies and offsets. SUMO uses seed 42. Each run lasts 6 s. The
competitor offers 75 broadcasts of 1200 bytes at 4 ms intervals.
The sender's three-submission budget and processing allowance are
unchanged. At offset zero the competitor and the warning source
schedule their first submissions at the same simulation time. The
medium access model determines the transmission times.

With the [platform environment](README.md), SUMO, a release build
and Matplotlib, choose a fresh directory with at least 2 GB free.

```sh
cd examples/automotive/platform
python3 onset.py --jobs 6 --results results/onset
```

Add `--reuse` to validate and analyze the saved runs. The
[trial table](onset.csv) measures `detection_ms` from the start of
the burst to the first effective busy ratio at or above 20% within
500 ms. A blank means no crossing in that window. This records the
time of the indication, without claiming which transmission caused
it. The [summary](onset-summary.csv) reports this mean among runs
with a crossing. `first` counts first-submission receipts and
`within50` counts any first receipt within 50 ms of braking.

The [paired comparisons](onset-pairs.csv) count avoided and added
contacts when replacing the measured rule with advance notice.
Exact two-sided McNemar tests by offset are exploratory. Identical
outcomes leave the test field blank. The [primary effect](onset-effect.csv)
uses probability differences and the nearest-rank 2.5th and 97.5th
percentiles of the episode bootstrap with Python seed 735000.
The [local replay](onset-local.csv), [local summary](onset-local-summary.csv)
and [signal traces](onset-trace.csv) document the follow-up check.

## Verification

The analysis checks the competitor's start time, packet spacing and
transmission count. It reconstructs the sender's decision from the
latest available channel measurement and the received vehicle reports.
It checks the warning submissions and radio transmission durations,
the ECU job sequence and the brake command. SUMO collision records
must agree with sampled bumper overlap.

Deliberately assigning the wrong burst time to episode 5000 or
treating its measured run as announced caused rejection. Reading
the global signal from a run without the extra recording also
triggered the missing-data check.

All 768 main runs completed. Each of the 192 extra recordings matched
its measured run across all shared outcome fields. The effective
ratio agreed with the last global sample in all 192 cases.
An independent check of the configured
tables, processing allowances and SUMO collision records reproduced
the primary reduction. All 64 control pairs at +100 ms matched.
Every rear vehicle without contact had stopped by 6 s.
