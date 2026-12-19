# Choosing an emergency warning interval from channel load

**Keep 30 ms as the comparison baseline.** Switching to 15 ms under
light load and 45 ms under heavy load produced the same total number of
contacts as fixed 30 ms, with 25.8% more sender airtime. The adaptive
policy delivered six more warnings within 50 ms, but its advantage
depended on that cutoff. The simulations do not establish an optimal
interval.

![Rear contact, timely reception and actual sender airtime by policy and competing load](adaptive.png)

*Figure 1. Each pair of bars separates the 64 light-load and 64 heavy-load
episodes. Panels A and B count episodes. Panel C measures transmitting
time over a common 300 ms window. Lower is preferable in A and C, higher
in B.*

| Policy | Contacts / 128 | Contact probability (95% interval) | Received by 50 ms | Ever received | Mean sender airtime | Mean rear busy fraction |
|---|---:|---:|---:|---:|---:|---:|
| Single | 60 | 46.9% (38.4–55.5%) | 75 | 75 | 0.464 ms | 25.61% |
| 15 ms | 28 | 21.9% (15.6–29.8%) | 112 | 124 | 1.704 ms | 26.20% |
| 30 ms | 32 | 25.0% (18.3–33.2%) | 107 | 120 | 0.960 ms | 25.81% |
| 45 ms | 36 | 28.1% (21.1–36.5%) | 114 | 114 | 0.712 ms | 25.73% |
| Adaptive | 32 | 25.0% (18.3–33.2%) | 113 | 118 | 1.208 ms | 25.94% |

These are simulated contact fractions for an equally weighted mixture
of two offered loads and deliberately short gaps. The intervals are
approximate 95% Wilson intervals. They reflect sampling uncertainty only.
They cannot account for model error or establish real-world collision risk.

### What changed within matched episodes?

Compared with fixed 30 ms, the adaptive policy avoided contact in four
episodes and introduced contact in four others. The two-sided exact
McNemar test gives *p* = 1. This balance does not establish equivalence.
Against a single warning the adaptive policy avoided 28 contacts and
introduced none. Fixed 15 ms had the fewest observed contacts, but
switching from adaptive to fixed 15 ms avoided five and introduced one
(*p* = 0.219). Treat the comparisons beyond 30 ms as exploratory.

Under light traffic the adaptive branch used 0.744 ms more sender airtime
than fixed 30 ms and had one fewer contact (13 versus 14). Under heavy
traffic it saved 0.248 ms and had one more contact (19 versus 18).
The effective busy ratios ranged from 6.78% to 8.62% under light load
and 39.01% to 42.69% under heavy load. The policy therefore always took
the expected branch. These inputs do not distinguish a 20% threshold
from other thresholds between the observed groups.

### Why the delivery deadline changes the ranking

![Cumulative number of rear cars that accepted a warning by elapsed time](delivery.png)

*Figure 2. The vertical scale focuses on the later deliveries after the
first submission reached 75 rear cars. Unreached cars stay in the
denominator. All policies start with the same initial delivery count.*

At 40 ms the adaptive policy reached 90 cars versus 107 with fixed 30 ms.
At 50 ms it led 113 to 107. At 90 ms it trailed 117 to 120. Fixed 45 ms
produced the highest 50 ms count, yet it had the most contacts among
repeating policies. A single deadline misses differences in the time
available for each vehicle to stop.

- In episode 1020 the adaptive second warning arrived after 25.497 ms.
  The actuator applied it at 829.820 ms, before the 830 ms SUMO update.
  The rear stopped with 6 cm clearance. With fixed 30 ms the actuator
  applied the command at 834.635 ms and the cars made contact.
- In episode 1032 the adaptive sender submitted six times, but the
  radio started those transmissions at 802.000, 827.248, 852.496,
  877.744, 902.992 and 928.240 ms. The [DCC admission logic](../../../src/inet/linklayer/ieee80211/itsg5/ItsG5Dcc.cc)
  enforces at least 25 ms after the preceding data transmission ends.
  Only the sixth submission reached the rear, 126.489 ms after onset.
  Contact followed. The third fixed 30 ms submission arrived after
  60.555 ms and the rear stopped with about 4 cm remaining.

## Research question

The question is whether the sender can improve timely warning delivery
under light traffic and conserve airtime under heavy traffic without
increasing rear-end contact. Compare the adaptive policy first with the
30 ms setting in the [earlier study](resilience.md), then with its two
fixed branches and a single submission.

```mermaid
flowchart TD
    B[Brake onset] --> D[Read sender DCC effective channel busy ratio]
    D -->|Below 20% or unavailable| F[15 ms interval]
    D -->|At least 20%| S[45 ms interval]
    F --> W[Submit within a 90 ms window]
    S --> W
    W --> M[ITS-G5 admission and medium access]
    M --> T[Measure actual sender airtime and rear busy time]
    M --> R[First accepted warning or loss]
    R --> A[Distributed CAN and ECU braking]
    A --> C[Check contact against SUMO trajectories]
```

## Design and pilot

The [emergency brake app](../../../src/inet/applications/its/sumo/EmergencyBrakeApp.cc)
reads the effective channel busy ratio from the sender's decentralized
congestion control module (DCC) once at brake onset. DCC uses its latest
finite global estimate, falling back to the local observation. The app
keeps the normal interval when neither estimate is available. The
optional module path is empty by default, preserving the existing policy.
The DENM service schedules repetitions of the same event. This policy
does not use receiver feedback or change the event after submission.

A pilot revealed that the profile 1 busy ratio monitor counts incoming
IEEE 802.11 signals above −85 dBm. The existing noise bursts interfere
with reception but do not enter this metric directly. The
[study network](AdaptiveBraking.ned) therefore adds a stationary ITS-G5
load generator at (85, 25) m, transmitting 1200-byte broadcasts without
its own DCC limiter. With background traffic starting at 600 ms, the
sender still reported zero at 802 ms even though the rear measured
42.4% busy time during the preceding 100 ms. Starting the source at
300 ms instead gave the estimate time to settle. In separate pilots
the effective ratios were 8.48% and 42.4%. Pilot seeds are excluded.

The fixed and adaptive schedules use the same exclusive 90 ms window.
A 15 ms interval permits six submissions, 30 ms permits three and 45 ms
permits two. The single-warning control sends once. A 20% decision
threshold separates the two intended loads. These are sensitivity
choices. The transmitter still applies DCC and MAC access constraints,
so the nominal interval is not a guarantee of over-the-air timing.

The 128 new episodes use indices 1000 through 1127. Each runs in all
five configurations, yielding 640 simulations. The competing station
offers one packet every 20 ms in 64 episodes and every 4 ms in the other
64, from 300 ms to just before 1.2 s. Each comparison holds the traffic
pattern, propagation seeds, initial positions and vehicle parameters
fixed within an episode. Different policies may subsequently consume
different random draws. Use the episode as the statistical unit.
At 128 independent trials a Wilson interval has a worst-case half-width
of about 8.5 percentage points. The balanced load mixture defines the
population of interest. Small differences in contact probability may
remain unresolved.

Use distributed control throughout to isolate the repetition decision.
The [original scenario generator](resilience.py) draws seed 127000 plus
the episode index. It varies initial speed (12 or 16 m/s), lead braking
(8 or 9 m/s²), rear braking (5 or 6 m/s²), rear car-following decisions
(20 or 100 ms), speed-dependent bumper gap, radio separation (60 or
160 m), CPU execution (1, 4 or 8 ms), CAN load and onset (800–809 ms).
OMNeT++ seed sets 14000–14127 drive the simulations and SUMO uses seed
42. Nakagami fading, noise bursts and the short-gap model retain the
[previous study's settings](resilience.md#scenario-distribution).

## Measures

Count first rear-to-middle contact by 5 s. Check SUMO collision records
against bumper overlap. Measure latency from brake onset to first DENM
acceptance at the rear. Report acceptance within 50 ms across **all**
episodes alongside latency conditional on delivery. The 50 ms cutoff is
a comparison point, not a safety requirement. Reject missing or mismatched
runs instead of treating them as delivery failures.

Measure the front radio's total transmitting time in [800, 1100) ms.
Use the same window for the rear radio's local busy fraction, averaging
three complete 100 ms observations. Sender airtime includes all traffic
from that radio. Rear occupancy includes other qualifying transmissions,
which can overlap. Compare both with the matched single-warning control.
The 300 ms window extends beyond the generation deadline to include
deferred transmissions.

## Reproduce and inspect the results

Use the [previous release environment](resilience.md#how-to-reproduce-the-experiment)
with the ITS-G5 showcases available and rebuild after updating the brake
app. The campaign used OMNeT++ 6.5.0 and embedded SUMO 1.25.0. From the
repository root, with Python and Matplotlib available, run

```sh
cd examples/automotive/platform
python3 check_repetition.py -v
python3 adaptive.py --jobs 6 --results results/adaptive
```

Choose a fresh output directory with at least 1.2 GB free. Add
`--reuse` to validate and analyze existing runs. The [runner](adaptive.py)
writes each run under its episode number and policy name.

- The [trial table](adaptive.csv) extends the [original fields](resilience.md#how-to-reproduce-the-experiment)
  with competing packet interval (`load_ms`), selected repetition interval
  (`interval_ms`, zero for single), sender decision input (`effective_cbr`),
  delivery delay (`latency_ms`, blank on loss), timely receipt (`within50`),
  sender transmission time (`tx_us`) and rear busy fraction (`rear_cbr`).
- The [summary](adaptive-summary.csv) reports counts, risks, intervals,
  conditional median latency, mean sender airtime and rear busy percentage.
  The [matched comparisons](adaptive-pairs.csv) count avoided and added
  contacts when replacing each reference policy with the adaptive policy.
  The reduction is a fraction. The exact test is blank for identical pairs.

## Verification

All 640 runs completed. Every adaptive run matched its selected fixed
branch across all recorded outcomes. Every collision classification
agreed with sampled bumper overlap. Every no-contact rear vehicle had
stopped at 5 s. An independent export with `opp_scavetool` reproduced
airtime and occupancy for episodes 1000 and 1001. The analysis rejected
a deliberate policy mismatch.

The debug and release builds and scoped architecture checks passed.
The release DENM dissemination regression and eight emergency brake
application checks passed, including threshold equality, unavailable
measurements, invalid inputs, cancellation and expiry. The earlier
336-run study retained its results after the shared runner changes.
