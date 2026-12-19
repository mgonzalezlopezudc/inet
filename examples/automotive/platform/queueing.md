# When radio congestion and processor queueing coincide

**Letting the brake task interrupt background work prevented 20 contacts
in light traffic and 19 in heavy traffic.** Each comparison covers the
same 128 simulated episodes. Preemption added no contacts. The results
support preemption under this workload. They give little evidence that
the traffic burst changed its average benefit.

| Traffic | Brake task | Received | Mean wait (ms) | Mean onset to actuation (ms) | Contacts |
|---|---|---:|---:|---:|---:|
| Light | Preempt | 121 | 0 | 11.69 | 22/128 |
| Light | Wait | 121 | 12.18 | 23.87 | 42/128 |
| Heavy | Preempt | 119 | 0 | 12.71 | 24/128 |
| Heavy | Wait | 119 | 12.31 | 25.01 | 43/128 |

![Measured processor waits by arrival phase and contact probability by scheduling rule](queueing.png)

*Figure 1. Panel A shades the 30 ms when the periodic job runs.
Points overlap when the command arrives at the same time under both
traffic levels. Panel B includes lost warnings in the denominator.*

Waiting increased contact probability by 15.63 percentage points
in light traffic (paired 95% bootstrap interval 9.38 to 21.88) and
14.84 points in heavy traffic (8.59 to 21.09). The difference was
−0.78 points (−3.91 to +1.56). Preemption helped in 18 episodes at
both traffic levels, two only in light traffic and one only in heavy
traffic. Just three episodes therefore determine the interaction.
The bootstrap cannot capture combinations absent from this sample.

Mean channel occupancy at the rear rose from 9.11% to 42.22% with
preemption. Yet in both arms 87 of 128 warnings reached the rear
before the competitor started. The next test should move the burst
across brake onset, including starts early enough to affect the
sender's last measurement. That would separate interference during
first delivery from adaptation to a busy channel.

## Experiment design

Does a sudden rise in traffic change how often preemption in the
electronic control unit (ECU) prevents rear-end contact? The
[deadline scheduler](deadline.md) selects the
interval at brake onset using earlier channel measurements and a
configured processing allowance. It cannot see future radio traffic or
how much processor work will remain when a command arrives.

Each of 128 fresh episodes (4000–4127) runs in all four combinations
of light or heavy competing traffic and preemptive or nonpreemptive
execution. The primary comparison is the difference between the two
traffic levels in the contact penalty for waiting. Count contacts by
6 s. A positive interaction means waiting adds more contacts in heavy
traffic. A negative interaction can arise when radio losses eliminate
the opportunity for preemption to help. Keep losses in the denominator.

Estimate uncertainty by resampling complete four-run episodes with
replacement. Use 10000 draws and report the 2.5th and 97.5th percentiles.
Treat an interaction of five percentage points as worth investigating
in a larger sample. The worst-case 95% Wilson half-width for one
contact rate is about 8.5 percentage points. Require every matched set
and reject failed or incomplete runs. Pilot episodes 3900–3901 are
excluded.

## What changes during an episode

The front car sends a brake warning. The middle car brakes independently.
The rear car responds to a received warning through the controller area
network (CAN) and its ECU. It also follows the middle car through SUMO.
The sender estimates the time left to brake from earlier vehicle
reports and chooses 15 or 30 ms between submissions. As in the
[deadline study](deadline.md#what-the-sender-can-know), it allows for
1, 4 or 8 ms of processing and 0.234 ms of other onboard delay.

```mermaid
flowchart TD
    S[Sender selects an interval at brake onset] --> W[Three equal-size warnings]
    L[Competitor starts 2 ms after onset] --> R[Radio delivery]
    W --> R
    R -->|First receipt| C[CAN transmission]
    R -->|All lost| M[Car following alone]
    C --> E{Periodic task running at ECU arrival?}
    E -->|No| B[Execute brake job]
    E -->|Yes, preemptive| I[Interrupt periodic task]
    I --> B
    E -->|Yes, nonpreemptive| Q[Wait for periodic task to finish]
    Q --> B
    B --> A[Apply braking command]
    A --> G[Measure contact through 6 s]
    M --> G
```

*Figure 2. Each episode has two traffic levels and two scheduling
rules. Radio delivery determines when the command encounters the
periodic task. A lost warning produces no brake job.*

The competitor is initially silent. Starting 2 ms after brake onset,
it offers 1200-byte broadcasts every 20 ms (light, 15 packets) or
4 ms (heavy, 75 packets) for 300 ms. Both arms therefore have the
same channel history at the decision. An early first transmission
can finish before either workload begins. A delayed or repeated
warning can face different traffic. Both levels keep the intermittent
noise source and Nakagami fading from the earlier study.

The [ECU](../../../src/inet/applications/automotive/gateway/AutomotiveEcu.cc)
releases a lower-priority job every 40 ms. Each demands 30 ms of
processor time, giving 75% background utilization. Its first release
is 0–39 whole milliseconds before the incident, drawn uniformly once
per episode. The first brake job has higher priority. With preemption
it runs immediately and the background task resumes afterward.
Without preemption it waits for the current job to finish. These
durations are synthetic stress settings chosen to overlap the warning
intervals. They do not describe a measured vehicle.

In pilot 3900 the periodic task started at 1482 ms. The brake job
arrived at 1507.580 ms. Preemption let its 1 ms execution finish at
1508.580 ms. Otherwise it waited until 1512 ms and finished at 1513 ms.
In pilot 3901 the processor was idle when the command arrived and
neither policy introduced a wait.

## Why a shorter queue can coincide with a worse outcome

![Command timing by traffic and processor scheduling in episode 4004](queueing-timeline.png)

*Figure 3. Episode 4004 uses 30 ms between warning submissions. Blue
ends when the ECU receives the command. Gold marks the remaining work
that blocks the command. Green marks 1 ms of brake computation.*

In light traffic the rear vehicle accepted the second submission
30.58 ms after onset. Preemption allowed actuation at 31.92 ms.
Waiting for the running job added 24.08 ms. The two vehicles then
made contact at simulation time 4.47 s. In heavy traffic the rear
vehicle first accepted the third submission at 60.57 ms. By then the
background job had finished. Neither scheduling rule incurred a
queueing delay, yet both led to contact at 4.39 s.

Episode 4071 shows the opposite effect. First receipt moved from
30.55 to 60.59 ms after onset, but this time the later arrival
encountered *more* work. The wait increased from 13.07 to 23.18 ms.
In heavy traffic preemption allowed actuation at 68.82 ms. Waiting
delayed it until 92 ms and the cars made contact. Both rules avoided
contact in light traffic. The two examples were selected to explain
opposite contributions to the average interaction.

## Reading the comparison

For each episode subtract the contact indicator under preemption
from the indicator under nonpreemptive scheduling, separately at
each traffic level. Subtract the light-traffic difference from the
heavy-traffic difference. Averaging this last quantity estimates the
interaction on the probability scale. For example, if waiting causes
contact only in heavy traffic, that episode contributes +1. If waiting
causes contact under both loads it contributes zero even though
preemption helps twice.

Waiting time and mean time to actuation include only received warnings.
Contact rates include every episode. Channel occupancy is the rear
vehicle's local busy fraction averaged over three 100 ms windows
starting at 1500 ms. That window begins up to 9 ms before the incident.
The [runner](queueing.py) retains the earlier 744 µs warning budget.

## Reproduction

Use the [platform environment](README.md) with a release build, SUMO,
Matplotlib and a fresh results directory with at least 1 GB free.

```sh
cd examples/automotive/platform
python3 queueing.py --jobs 6 --results results/queueing
```

Add `--reuse` to validate and analyze an existing campaign.
The [scenario generator](resilience.py) uses seed 127000 plus the
episode number. The phase uses Python seed 631000 plus the episode
number. OMNeT++ seed sets 17000–17127 repeat across the four arms
within each episode. SUMO uses seed 42. The bootstrap uses Python
seed 631000 and the nearest-rank percentiles. The scheduler retains
the [frozen calibration](deadline-calibration.csv).

The [trial rows](queueing.csv) record the background phase at onset,
remaining periodic work at command arrival and actual wait, all in ms.
Missing wait and residual values indicate no command. The
[summary](queueing-summary.csv) reports counts, times and individual
Wilson intervals. The [paired effects](queueing-effects.csv) give
probability differences and bootstrap intervals as fractions.

## Verification

All 512 simulations completed. The sender inputs and interval matched
within each four-run episode. Preemption preserved first receipt and
removed exactly the measured wait under each radio load. No ECU job
was dropped. Each run had three warning submissions and three 248 µs
transmissions. Contact records agreed with negative sampled gaps.
Every rear vehicle without contact stopped by 6 s. An independent
count from SUMO collision files and reconstruction from job release
times reproduced the contact counts and mean waits.

The analysis reads the effective ECU and traffic parameters from the
OMNeT++ scalars. It checks every periodic release, including a timer
at exactly 6 s if one is due. It compares the foreground job release,
start, completion and output times with the recorded ECU latency and
brake actuation. Before the first brake job, the periodic task always
fits within its period. If the command arrives 8 ms after a release,
the running job has 22 ms left. A nonpreemptive ECU should wait
exactly that long. A preemptive ECU should interrupt that job and
start the command immediately.

For episode 4004, deliberately changing the expected scheduling rule,
radio packet interval or periodic start time triggered rejection.
Deleting a periodic release or shifting the foreground start by 1 ms
in a temporary log also triggered rejection. Reanalyzing all 512
earlier deadline runs reproduced their tables and figure byte for
byte after the shared runner changes.
