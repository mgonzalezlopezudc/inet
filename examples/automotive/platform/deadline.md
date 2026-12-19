# Can delivery forecasts improve brake warning timing?

**Keep fixed 15 ms spacing as the benchmark for this budget.** The
deadline scheduler recorded 32 contacts in 128 fresh episodes, compared
with 35 for the stopping threshold and 30 for fixed 15 ms. The
deadline rule avoided three contacts and added none relative to the
threshold. The reduction of 2.34 percentage points fell short of the
five-point target (two-sided exact McNemar p = 0.25).

| Live policy | Contacts | Received by 50 ms | Actuated by reference deadline | 15 ms selections |
|---|---:|---:|---:|---:|
| Fixed 15 ms | 30 | 117 | 99 | 128 |
| Fixed 30 ms | 38 | 111 | 92 | 0 |
| Stopping threshold | 35 | 115 | 95 | 54 |
| Deadline | 32 | 117 | 98 | 95 |

All four policies used 744 µs of warning airtime per episode. Their
mean total sender airtime was identical at 1221.625 µs during the
300 ms measurement window. Changing the interval had no airtime
advantage here. The sample does not establish a general advantage
for one policy.

![Delivery differences by calibrated deadline and contact rates on fresh episodes](deadline.png)

*Figure 1. In panel A, positive values favor 15 ms spacing and negative
values favor 30 ms. Panel B shows individual contact rates. The last
two rows replay the matched fixed runs. Neither replay adds episodes.*

## Which decisions mattered

The deadline scheduler changed 41 decisions relative to the threshold.
All three avoided contacts occurred in heavy traffic. For example, in
episode 3081 the reference budget was 50 ms. The first receipt moved
from 61.39 ms to 26.25 ms when the interval fell from 30 to 15 ms.
In light traffic the deadline rule added two contacts relative to
fixed 15 ms. In episode 3098 the 30 ms schedule delivered no warning,
while 15 ms spacing delivered one after 50.74 ms against a reference
budget of 166.67 ms.

The load-only replay produced 35 contacts. Removing the processing
allowance changed one selection and no contacts. In episode 3068 the
allowance moved the estimate from 70.02 to 65.79 ms, across a table
boundary. The first submission reached the rear car in either case.
This experiment offers little evidence about larger processor delays.
The next useful test is to vary both processor queueing and channel
access delay around the same radio deadline while holding the number
of submissions fixed.

## Decision before testing

Compare the deadline rule with the earlier 50 ms stopping threshold
under a common budget of three equal-size warning submissions within
90 ms. Both can select 15 or 30 ms intervals. The threshold policy
uses 30 ms for all relaxed decisions because the earlier congested
45 ms interval allowed only two submissions. Fixed 15 and 30 ms runs
are paired controls. Require all four runs for every episode. Measure
actual sender radio time separately, including other traffic.

The primary outcome is rear-end contact by 6 s. A reduction of five
percentage points at the same warning cost would justify a larger
study. Count discordant pairs and report two-sided exact McNemar
probabilities. The 128 fresh episodes give a worst-case 95% Wilson
half-width of 8.5 percentage points for a single contact rate. Treat
smaller effects and secondary comparisons cautiously.

Use only episodes 2000–2127 for calibration. Freeze the resulting
table before evaluating episodes 3000–3127. Estimate the chance of
first receipt by each 10 ms deadline up to 100 ms separately below
and at or above the 20% busy threshold. Include losses in each denominator.
Count only receipts from the first three submissions. Select the
larger estimated probability, breaking ties in favor of 15 ms.

## What the sender can know

The [previous study](capability.md) found that a precise stopping
estimate can still leave too few chances to deliver a warning. Here
the sender uses received Cooperative Awareness Messages (CAMs) and
the [midpoint braking model](risk.md#what-the-sender-knows). The
leader and follower braking magnitudes are assumed to be 8.5 and
5.5 m/s². Before choosing an interval the sender subtracts an allowance
for the rear vehicle's electronics from its estimate of time left to
brake. The experiment gives the sender the configured processor time
(1, 4 or 8 ms) plus 0.234 ms, the median remaining delay from receipt
to actuation in calibration. This assumes a known processor profile.
The sender does not observe future queueing or radio losses.

```mermaid
flowchart TD
    P[Reports from the two following cars] --> V{Both usable?}
    V -->|No| F[Fallback by channel load]
    V -->|Yes| M[Estimate time left to brake]
    M --> D[Subtract processor and bus allowance]
    D --> S[Round down to a 10 ms slot and clamp to 0 through 100 ms]
    C[Sender channel busy ratio] --> L{At least 20 percent?}
    L -->|No| A[Light traffic table]
    L -->|Yes| B[Heavy traffic table]
    A --> I[Look up repetition interval]
    B --> I
    S --> I
    I --> R[Submit three warnings]
    F --> R
```

*Figure 2. The sender selects once at brake onset. Missing or stale
reports give 15 ms below the busy threshold and 30 ms otherwise.
Medium access and congestion control still determine when each
submission goes on air.*

In episode 3000 the sender estimated 55.255 ms to start braking.
Subtracting 8.234 ms left 47.021 ms for radio delivery. In the 40 ms
slot under light traffic, 62 of 64 training episodes delivered by
the deadline at 30 ms spacing, compared with 60 at 15 ms. The sender
therefore selected 30 ms. At 60 ms the difference favored 15 ms by
one receipt. These small differences can change with the sample.

## Calibration and controls

The [calibration table](deadline-calibration.csv) uses the fixed
15 and 30 ms rows of the [earlier study](risk.csv). The older 15 ms
policy submitted six warnings. We use the originating submission ID
to exclude first receipts from submissions four through six. This
approximates a three-submission schedule during calibration. Every
evaluation run enforces the limit in the live application.

Below 20% channel occupancy, the table selects 30 ms when remaining
time is in [40, 60) ms or at least 70 ms. It selects 15 ms otherwise.
At or above 20%, every entry selects 15 ms. Negative estimates use
the zero slot. The sender still sends the warning
even if its model predicts that time has run out.

Two exploratory comparisons replay the matched fixed runs. Load only
uses the longest deadline entry for each traffic level, choosing
30 ms in light traffic and 15 ms in heavy traffic. No processing
uses the full stopping estimate without subtracting onboard delay.
The replay changes only the interval selection. It keeps the simulated
processor and bus delays in the actual response.

## Implementation and reproduction

[`EmergencyBrakeApp`](../../../src/inet/applications/its/sumo/EmergencyBrakeApp.ned)
accepts two equal-length interval lists, a deadline step, an onboard
allowance and an optional maximum number of active warning submissions.
The [implementation](../../../src/inet/applications/its/sumo/EmergencyBrakeApp.cc)
shortens the exclusive repetition window to enforce that maximum.
Expiry and cancellation can still stop repeats earlier. Cancellation
messages are separate. Empty tables preserve the threshold rule and
a zero cap preserves the original duration limit.

The [runner](deadline.py) retains the [earlier scenario distribution](risk.md#experiment-design-and-pilot).
Each episode uses Python seed 127000 plus the episode number and
OMNeT++ seed set 13000 plus that number. SUMO seed 42 stays fixed.
The four policies share each draw. Each traffic level has 64 episodes.
Pilot episodes 2900–2902 are excluded. Use a release build with SUMO
and Matplotlib and a fresh output directory with 1 GB free.

```sh
cd examples/automotive/platform
python3 check_repetition.py -v
python3 deadline.py --jobs 6 --results results/deadline
python3 deadline.py --audit --jobs 6 --results results/deadline-audit
```

Add `--reuse` to validate and analyze existing runs. The [live trials](deadline.csv)
record the stopping classification (`decision`), time remaining for radio
delivery in milliseconds and the zero-based slot. The stopping classification
is diagnostic for the deadline policy. Only the threshold policy uses
it directly. The `timely` field counts actuator commands applied by the
reference braking deadline calculated from true initial conditions.
The [summary](deadline-summary.csv) reports this separately from receipt
within 50 ms. The [paired comparisons](deadline-pairs.csv) count contacts
avoided and added by the deadline policy.

The last command checks the calibration approximation in a separate
directory. It reruns the original 128 fixed 15 ms episodes with the
cap in place. The [calibration check](deadline-audit.csv) compares
delivery counts at each deadline and the corresponding interval
choices. These runs do not enter the evaluation sample or change
the frozen table.

## Verification

All 512 evaluation runs completed. Three episodes required the fallback.
Both adaptive policies matched their selected fixed runs on every
shared outcome. All contact records agreed with sampled bumper overlap.
Every rear vehicle without contact had stopped by 6 s.

The 128 capped calibration runs reproduced the original first-three
receipt counts at all 22 combinations of channel load and deadline.
Every table selection stayed the same. Reanalyzing the earlier 640
stopping-margin runs reproduced the original tables and figure byte
for byte after the shared runner changes.

The pilot compared one submission and three submissions at 30 ms in
episode 2902. Total sender transmission time rose from 672 to 1168 µs
in the [1500, 1800) ms window. Each additional transmission occupied
248 µs. The analysis checks for three 248 µs transmissions in that
window independently of the three logged warning submissions. Duration
identifies the warning footprint in this particular radio configuration.
It would be ambiguous if another sender application used the same frame
duration. The total includes other traffic such as CAMs.

Changing the expected processing delay, the selected table entry or
the expected count of warning-length transmissions caused the analysis
to reject episode 3000. Debug and release builds and the scoped
architecture check passed. All 14 application checks passed, including
negative remaining time, table saturation, missing reports, invalid
tables and submission limits. The release CAM dissemination, DENM
dissemination and ITS position regressions passed.
