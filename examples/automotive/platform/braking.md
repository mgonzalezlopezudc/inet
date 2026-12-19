# Does contention change stopping distance?

**Yes, by 15 cm when a delay moved the command across a 10 ms traffic
update.** Losing the warning had a larger effect. By 5 s the rear car
had travelled 28.67–28.82 m farther in each matched outage case and was
still moving. SUMO recorded no collisions in the 288 trials.

![Extra travel by layout, CAN burst, ECU policy and incident time, with rear clearance by reception](braking.png)

*Figure 1. Panel A compares stopping distance at each incident time with
distributed control on a quiet bus with preemption. At 809 ms even that
reference missed the 810 ms update, so the entire column is tied. Panel B
includes the 144 outage trials in which only car following slowed the rear.*

| Rear reception | Trials | First slower sample | Rear stop time | Travel from incident through 5 s | Minimum rear clearance |
|---|---:|---:|---:|---:|---:|
| Warning received | 144 | 820 or 830 ms | 4.15 or 4.16 s | 24.95–25.14 m | 44.85–45.00 m |
| Receiver outage | 144 | 2660 ms | Still at 7.52 m/s at 5 s | 53.76–53.89 m | 16.18 m |

### Which delays mattered?

Among trials with reception, switching off preemption increased stopping
distance in 16 of 72 matched comparisons. Adding the CAN burst increased
it in four of 72. Every increase was 15 cm. Each comparison changes only
one factor. The counts overlap across comparisons and cannot be added.

- **A small delay mattered.** With distributed control, preemption and
  an incident at 808.4 ms, the burst moved actuation from 809.882 to
  810.102 ms. This missed the 810 ms submission. The first slower sample
  moved from 820 to 830 ms and stopping distance rose from 24.949 to
  25.099 m. The zonal layout also crossed this boundary at 808.4 and
  808.5 ms, as did distributed control at 808.5 ms.
- **A larger delay had no driving effect.** With domain control, a quiet
  bus and an incident at 806 ms, disabling preemption moved actuation
  from 812.146 to 817.146 ms. Both reached the 820 ms submission.
  Stopping distance was 25.135 m in both runs. The scheduled FlexRay
  path already missed the earlier submission even with preemption.

Distributed and zonal control produced equal stopping distances at all
matched settings. With reception, contention sometimes erased their
advantage over domain control. During the outage no onboard command was
created, so all three layouts followed the same trajectory. With an
initial 45 m clearance and SUMO car following enabled, these runs cannot
establish how collision risk changes at shorter gaps.

## Scenario

The experiment compares distributed, domain and zonal control during a
sustained stop. The front and middle vehicles brake independently at the
same instant. Only the front broadcasts. This keeps the immediate leader's
motion independent of the rear receiver. SUMO car following remains active.

```mermaid
flowchart LR
    I[Incident] --> F[Front brakes and broadcasts]
    I --> M[Middle brakes silently]
    F --> R{Rear receives warning?}
    R -->|Yes| C[CAN arbitration] --> E[ECU scheduling] --> A[Brake actuator]
    R -->|No| N[No onboard command] --> S
    A --> S[SUMO rear motion]
    M -->|Car following| S
    S --> O[Stopping distance, minimum clearance and collisions]
```

The primary comparison is distance from incident to first rear standstill
at the same incident time. A difference of one 10 ms update at 15 m/s
amounts to 0.15 m of travel. This provides a simulation resolution
benchmark. A run that ends before standstill has a known lower bound on
stopping distance. This is called a censored observation.

## Design

[The runner](braking.py) crosses three [platform layouts](omnetpp.ini),
12 incident times and three binary factors. Each of the 288 trials lasts
5 s. These are deterministic contrasts. The full grid contains ten
integer incident times from 800 through 809 ms plus two targeted probes
at 808.4 and 808.5 ms. The latter put the distributed actuator close to
the 810 ms submission boundary predicted by the [phase study](phase-study.md).
Do not interpret the fraction of cases affected as a traffic probability.

| Factor | Reference | Intervention | Check |
|---|---|---|---|
| CAN | No competing sender | 50 lower-priority frames with identifier 0x500 from 798 ms, spaced 253.333 µs apart | 11.400 ms extra bus time per matched pair |
| ECU scheduling | Foreground brake job can interrupt background work | Background job must finish first | Job completion, latency and misses of the 2 ms foreground deadline |
| Rear ITS-G5 reception | −85 dBm sensitivity | 0 dBm sensitivity | Front submits a warning, middle receives it, rear reception and command counts agree |

The burst uses the existing Can90 spacing. Its nominal load while active
is 228 µs per frame divided by 253.333 µs, about 90%. A brake command
has priority at arbitration but must wait for a frame already on the bus.
Both scheduling policies run a 6 ms background job every 10 ms starting
at 806 ms, alongside a 1 ms brake job when a warning arrives. The first
background job can therefore hold the processor until 812 ms.
The receiver outage suppresses all weak incoming frames, including
awareness messages. It isolates complete loss of the warning in a scenario
without cruise control. It does not estimate a packet loss rate.

The [road and vehicles](../connected/cars.rou.xml) start at 15 m/s with
50 m between front bumpers. A direct libsumo length query returned 5 m
for the middle car. Subtract that length from the difference between
middle and rear positions at each 10 ms sample to get rear clearance.
The two leaders request zero speed for 6 s. The rear responds through
its onboard path or follows the middle car through SUMO alone. The shared
configuration fixes OMNeT++ seed set 0 and SUMO seed 42. The burst timing,
CPU demand, outage, warning duration and sample interval are sensitivity
choices, without calibration to a production vehicle.

## Measurement checks

A pilot showed why the horizon matters. With the receiver disabled, the
rear was still travelling at 1.425 m/s at 8 s. In a separate extended
domain pilot its speed at 20 s was about 0.000011 m/s. Neither sample
meets the exact zero-speed criterion. The matched trials use the existing
5 s stopping benchmark horizon and also report travel through 5 s for
every vehicle under test. The pilot runs are excluded.

The [trial table](braking.csv) uses absolute simulation timestamps in
milliseconds except for ECU latency, which is a duration. For each
incident, interpolate the rear position from its 800 ms sample at 15 m/s.
Subtract this position from the position at the first zero speed to obtain
stopping distance, including reaction time. Missing stop times and
distances indicate censoring. Clearance uses rounded console positions,
so submillimetre differences should be ignored. SUMO writes a separate
collision XML file for each trial.

The first check assumed a constant CAN command duration. The scalar
records showed 240, 242 and 244 µs across incident times. The payload
includes a timestamp and CAN inserts stuff bits depending on the data.
The analysis now compares busy time for the same incident with and
without the burst.

All 288 trials passed the timing, reception and completion checks. The
middle vehicle's recorded trajectory was identical across runs. Three
separate zonal probes reproduced their corresponding rows. Reanalysis
produced byte-identical CSV and PNG files. Negative checks rejected
mismatched settings, a missing position, an incorrect run ID and a
truncated log. A synthetic XML record exercised the collision counter
separately from the simulation results.

## Reproduce the study

Use a SUMO-enabled INET release build with AutomotivePlatform enabled
as described in the [timing study](phase-study.md#reproduce-the-sweep).
The campaign used OMNeT++ 6.5.0 and embedded SUMO 1.25.0. With Python
and Matplotlib on the environment path, run from the repository root

```sh
cd examples/automotive/platform
python3 braking.py --jobs 6 --results results/braking
```

Choose a fresh results directory for each campaign. Allow about 500 MB
for generated inputs, logs and scalar results. Add `--reuse` to validate
and analyze an existing campaign without running simulations. The runner
writes `braking.csv` and `braking.png` under that directory. Subfolder
numbers are zero-based data row indices in the CSV. A case overrides
the inherited 810 ms incident, so Cmdenv may flag that inherited setting
as unused. The analysis checks the effective times on both leaders.

Rows record binary factors as 1 for the intervention and 0 for the
reference. `bus_busy_us` covers the entire 5 s run. `ecu_miss` counts
missed CPU deadlines. A missing ECU latency or actuator timestamp means
the onboard path received no command. `first_slower_ms` is the first
rear speed below 15 m/s, including slowing by car following. The
`collisions` column counts SUMO records across the whole scenario.
