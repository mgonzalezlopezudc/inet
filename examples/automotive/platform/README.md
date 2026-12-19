# Integrated vehicle platform and implementation report

Run `inet --debug -u Qtenv -c DomainVisualized -r 0` here and pause at
813 ms. Both followers accept the lead car's warning. The panel follows the
rear car's command through the ECU and gateway. The Ethernet monitor
verifies a parallel copy before the FlexRay actuator accepts its own.

Compare `DomainOutageVisualized` and `DomainCutSingleVisualized` at the
same time. The outage drops the command at the gateway. With the FlexRay
branch cut, the monitor can still verify the payload while the actuator
row stays empty. The [Qtenv guide](../visualization.md) explains how the
panel matches events. The original `Domain` experiment omits the panel.

The [shared launcher](experiments.py) supports all twelve studies.
See the [consolidation report](consolidation.md) for storage requirements,
campaign manifests, recovery commands and the visualization comparison.

The [local congestion study](localbusy.md) tests a live override
using the sender's own radio measurement. It includes a synchronized
control, randomized packet phases and false announcements.

The [congestion timing study](onset.md) tests six burst start times.
It compares the deadline scheduler with an ideal schedule announcement
and checks how much a local radio measurement can reveal.

The [processor queueing study](queueing.md) crosses two competing
radio loads with two ECU scheduling rules. Its timing diagram follows
one command from warning submission to actuation and contact.

The [deadline study](deadline.md) combines the estimated stopping
margin with radio delivery probabilities and processor delay. It
compares four live policies with three warning submissions each.

The [braking-capability study](capability.md) combines 384 live runs
with a replay of five estimation error levels. It checks whether
better estimates of stopping distance lead to fewer contacts.

The [stopping-margin study](risk.md) adds an optional decision based on
received vehicle reports. It compares five policies in 640 simulations
and checks how often the sender correctly identifies a short margin.

The [adaptive warning study](adaptive.md) compares five policies in
640 runs. It measures first delivery, contact, sender airtime and the
rear vehicle's channel busy ratio.

The [336-run warning study](resilience.md) compares one and three
ITS-G5 warning submissions across 48 matched scenarios. It measures
how often a recovered warning arrived in time to prevent contact.

The [rear-end contact study](clearance.md) compares short gaps, unequal
braking capability, command delay and warning loss in 144 main trials
and 36 longer checks. It traces six cases where the layout changed
whether the rear car stopped short.

The [288-run braking study](braking.md) measures stopping distance,
clearance and collisions under CAN traffic, ECU contention and loss of
the rear warning. It traces two delays across the SUMO update boundary.

The [1,800-run timing study](phase-study.md) extends this benchmark to
100 incident times across six SUMO steps. It explains how the same
3 ms mean delay can arise from many small differences or three large ones.

**The incident time determined whether a few milliseconds of onboard delay
changed the observed response.** With a warning at 810 ms, the rear car
first slowed at 1.000 s in all three layouts. With a warning at 898 ms,
the distributed and zonal layouts still responded at 1.000 s. The domain
layout responded at 1.100 s. Its scheduled FlexRay slot fell just after a
traffic update.

Use the [50-run measurements](measurements.csv) to compare the stages,
or [reproduce the experiments](#reproduce-the-experiments) and open the
interactive replay. The comparison keeps the road, drivers and warning
source fixed within each group.

## Starting point and scope

The [earlier experiment](../connected/) used one packet of eight identical
bytes, a single gateway route and a one-shot actuator. It measured 1.898 ms
of additional delay inside the vehicle. The first observable deceleration
fell at the same 100 ms traffic step with both paths. The original cases
serve as compatibility controls. All three new layouts use the same
numbered command and deceleration controller.

```mermaid
flowchart TD
    W["Lead car sends ITS-G5 warning"] --> R["Rear station accepts the warning"]
    R --> C["Command on CAN"]
    C --> D["Distributed brake ECU"]
    C --> G["Domain controller"]
    C --> Z["Front zone"]
    G --> F["Scheduled FlexRay slot"]
    Z --> U["Ethernet uplink"]
    U --> P["Central computer"]
    P --> T["Time-aware Ethernet egress"]
    T --> A["Actuator"]
    D --> A
    F --> A
    A --> S["SUMO command submission"]
    S --> M["Next observed motion"]
    L["LIN body activity"] -. competing work .-> P
```

*Figure 1. The three alternative command paths. Only one layout drives the
rear vehicle in a run. LIN activity can compete for processor time.*

### Initial investigation

The receiving service filters duplicate and outdated warnings using the
originating station and sequence number. The direct application already
keeps separate actions. The original CAN sender stops after one command.
The FlexRay buffer retains only the latest write, so a sequence of activation
and cancellation messages could lose a transition between slots. The
new design sends the current requested state and records the originating
events separately. This distinction also matters when interpreting a replay.

The [literature review](../research/) motivates independent tests of
command age, traffic step size and scheduling phase. The measured outcome
is a simulated vehicle response, with no inference about real stopping
distances.

## Implementation and observations

1. **Keep the command meaningful across hops.** The [multi-event
   actuator](../connected/multi-event.md) uses a serial number, generation
   time, remaining validity and brake demand in eight bytes.
   The high bit of the final byte flags withdrawal of an action. Its
   remaining bits encode the demand in tenths of a metre per second squared.
   Cancelling one of two warnings can therefore leave a positive demand.
   A [gateway route](../gateway/routing.md) chooses the output slot,
   channels and Ethernet copy. The gateway can queue or reject the packet.
   The original one-shot example remains available.
2. **Generate body traffic.** [Scheduled LIN](../lin/) adds timed tables,
   updated signals, collisions and their resolution, delayed responses,
   sleep and wakeup. In the loaded comparison two body clusters each
   completed 200 door and mirror frames in 2 s. The same 400 frame
   completions release work in each layout.
3. **Check signal values on the wire.** The [signal
   experiment](../signals/dynamic.md) exercises six samples with DBC
   definitions for CAN and an LDF extract for LIN. It checks bytes at
   receivers, including two copies on FlexRay per sample. The platform
   brake payload has its own explicit definition independent of that
   mapping example.
4. **Account for computation.** The [ECU model](../ecu/) schedules
   foreground and background tasks on one processor. A deadline miss
   records lateness and processing continues. A full input or output
   buffer can instead lose the job. The model tracks those outcomes
   separately. Here the foreground job needs 1 ms by default and has a
   2 ms relative CPU deadline.
5. **Replace the vehicle electronics.** [VehiclePlatform.ned](VehiclePlatform.ned)
   reuses the same three cars and warning service for all layouts. The
   distributed actuator computes locally after CAN reception. The domain
   controller runs before a gateway that writes FlexRay and mirrors the
   payload to Ethernet. The zonal computer sits between a front CAN
   ingress and a second front zone containing the actuator. Two rear
   zones carry LIN body data when enabled.
6. **Follow one warning end to end.** The [interactive
   replay](../../../showcases/wireless/itsg5/replay/#follow-one-warning-through-the-vehicle)
   joins a warning by packet identity and action, then tracks the command
   by serial and generation time. The speed comparison uses a matching
   no-warning run. The older motorway replay remains separate.
7. **Measure timing and failure effects.** [The checker](check.py) joins
   each log with its own vector and scalar results by run ID. It checks
   the original brake time, delivery count, command lifetime, CPU
   deadlines, link observations and sampled speeds. A missing response
   leaves the latency field empty in the exported table.

```mermaid
flowchart LR
    subgraph Front
        V["Rear car radio"] --> C["CAN or CAN FD"]
        C --> L["Left zone"]
        R["Right zone"] --> A["Brake actuator"]
    end
    subgraph Rear
        B["Left LIN cluster"] --> X["Left telemetry"]
        D["Right LIN cluster"] --> Y["Right telemetry"]
    end
    L -->|Ethernet| P["Central ECU"]
    X -->|Ethernet| P
    Y -->|Ethernet| P
    P -->|Scheduled path 0| R
    P -. Optional scheduled path 1 .-> R
```

*Figure 2. Zonal data flow with body traffic. Each Ethernet arrow is a
separate 100 Mbit/s link with 1 µs propagation. The links meet at the
processor. The comparison isolates egress scheduling and CPU contention.
It does not model a shared switch fabric, a full wiring harness or a
complete powertrain.*

For the two other layouts, each LIN frame releases the same amount of work
at local completion. In the zonal layout it releases work upon Ethernet
reception. With 1 ms per job the 401 completions in each loaded case
consumed 401 ms of CPU time, or 20.05% of the 2 s run. The two simultaneous
LIN releases test queuing. Their phase in this scenario leaves the CPU
idle at the instant of the brake command.

### Trace one event

In `Domain` a warning at 810 ms reached the rear radio at 810.248334 ms.
The recorded application bytes were `01 0000032a 03e8 2d`. They represent
serial 1, generation time 810 ms, 1000 ms remaining and 4.5 m/s² demand.
The time field is truncated to milliseconds. The end-to-end delay uses
the original event timestamps at full simulator resolution.

```mermaid
sequenceDiagram
    participant R as Rear radio
    participant E as ECU
    participant G as Gateway
    participant M as Ethernet monitor
    participant A as FlexRay actuator
    participant S as SUMO
    R->>E: CAN completes at 810.484334 ms
    E->>G: CPU finishes at 811.484334 ms
    G->>M: Mirror arrives at 811.491094 ms
    G->>A: Slot 3 arrives at 812.146075 ms
    A->>S: First target queued immediately
    Note over A,S: Nine 10 ms control updates submitted at 900 ms
    Note over S: First lower speed sampled at 1000 ms
```

*Figure 3. Event times from a single domain run. Ethernet reception
confirms the forwarded bytes. Only the FlexRay path actuates this car.
The first lower speed sample was 14.595 m/s.*

![Interactive replay of a radio warning, the vehicle electronics and rear speed relative to a no-warning run](../../../showcases/wireless/itsg5/replay/connected.png)

*Figure 4. In the interactive version, select the warning and jump to a
stage to inspect the recorded time and bytes. A missing observation alone
cannot identify a failure. The branch and link annotations use the matching
vector files.*

## Timing results

![Four panels showing the measured path delays, incident phase effect, traffic step sweep and cost of a missed FlexRay slot](timing.png)

*Figure 5. All times are relative to the lead car's brake event. A shows
one 810 ms incident in each layout. B repeats the comparison at 898 ms.
C varies the traffic step in the distributed layout. D uses the same
1 ms gateway service and slot assignments in three valid clusters.*

### When does the communication delay matter?

The SUMO manager samples motion before submitting the pending speed
requests. The first possible effect is therefore at the following sample.
With 100 ms steps an actuator at 899.5 ms makes the 900 ms submission,
while an actuator at 902.1 ms waits until 1000 ms. This accounts for a
100 ms difference in the observed reaction to the later incident.

| Vehicle layout | Time to actuator, 810 ms event | Time to actuator, 898 ms event | Time to first slower sample, 810 / 898 ms event |
|---|---:|---:|---:|
| Distributed | 1.484 ms | 1.486 ms | 190 / 102 ms |
| Domain | 2.146 ms | 4.146 ms | 190 / 202 ms |
| Zonal | 1.507 ms | 1.507 ms | 190 / 102 ms |

At a fixed 810 ms incident, the distributed actuator delay stayed at
1.484 ms across the six traffic steps. For steps of 1, 5, 10, 20, 50 and
100 ms, the first lower speed appeared after 3, 10, 20, 30, 90 and 190 ms.
The 898 ms incident gave 3, 7, 12, 22, 52 and 102 ms. The two incident
phases show why a single traffic step and one incident time are insufficient
to characterize timing sensitivity.

### Which stage changed the result?

| Factor and fixed conditions | Observation in this experiment |
|---|---|
| Classical CAN at 500 kbit/s, offered background occupancy 10, 30, 50, 70, 90% | Measured occupancy was within 0.022 percentage points of each target. CAN transfer took 236, 236, 271.666, 236 and 321.267 µs. A command can arrive between frames even at high utilization. |
| CAN FD with bit-rate switching on the zonal input | CAN transfer fell from 236 to 107 µs. Both commands waited for the same Ethernet gate and reached the actuator after 1.50676 ms. |
| Zonal egress with no gate, 0.5 ms closed/open or 5 ms closed/open | Actuation took 1.498, 1.507 and 5.007 ms. The time-aware gate starts closed. |
| Distributed ECU execution of 0.1, 1, 5 and 10 ms | The CPU missed its 2 ms deadline at 5 and 10 ms. The late jobs still ran to completion. |
| Zonal ECU with a 3 ms job released at 810 ms and every 10 ms thereafter | Preemption kept the foreground response at 1 ms. Without preemption it took 3.509 ms, missed one deadline and reached the actuator after 4.507 ms. |
| Domain gateway service of 0, 0.1, 0.5, 1 and 5 ms | The first three commands made the 812.146 ms slot. Both longer services reached the 817.146 ms slot. |
| [FlexRay cycle](../gateway/cycles.md) of 2.5, 5 or 10 ms, 1 ms gateway service | Missing one opportunity increased the total from 2.146 ms to 4.646, 7.146 or 12.146 ms. |

The CAN load cases vary the period of one lower-priority frame with
identifier `0x500`, eight `0xAA` bytes and first release at 200 µs. Its
228 µs occupancy includes intermission. The checker adds nominal-rate and
fast-rate occupancy from the bus, then divides by the run length. The
matched `Load` cases instead combine a 400 µs CAN period with the two
LIN clusters. They reached 57.001% CAN occupancy. CAN transfer increased
to 415.666 µs in all layouts. The domain path retained the original slot.

### What survives a failure?

| Injected condition | Independent observation | Rear actuator |
|---|---|---|
| `NoWarning` | Front car brakes with broadcast disabled | No command |
| `DistributedCut` | The CAN receiver accepts ID 0x101 in place of 0x100 | No CPU job or actuation |
| `DomainOutage` | Gateway drops one arrival during [800, 900) ms | No actuation |
| `DomainCutSingle` | Actuator branch on star A isolated at 805 ms, only A carries the command | No actuation |
| `DomainCut` | Same isolation, command on A and B | Once on B at 813.146 ms |
| `ZonalCut` | The only actuator link is disabled | No actuation |
| `ZonalSurvivor` | Link 0 disabled, link 1 receives a copy | Once at 811.507 ms |
| `ZonalReplicated` | Both receiver sockets deliver a copy | Once at 811.507 ms |

The two active stars also run fault-free in `DomainDual`. The arrival
time equals the surviving B path. The dual-star cluster has different
startup timing from the passive single-channel cluster. Compare the cut
cases with their own healthy controls. The Ethernet copies use independent
scheduled links and application-level duplicate suppression. This tests
the effect of losing a copy without implementing IEEE 802.1CB. The CAN
filter error, gateway outage and failed links are different mechanisms.
These runs provide no failure probabilities or reliability ranking.

### Vehicle motion and limitations

All three cars start at 15 m/s with 50 m between consecutive front bumpers.
The default one-second warning produced a minimum rear speed of 10.545 m/s
in the three baseline runs. The five lost or absent command cases held
15 m/s. In the three `Stop` cases the warning lasts four seconds. The
rear car travelled 25.754 m from incident onset to its first zero-speed
sample in each case. The checker advances its last pre-incident position
at the initial 15 m/s to obtain the position at onset. No stopping distance
is reported for a run that never reached zero.

The minimum sampled front-to-front spacing after the incident was 50 m
for the middle and rear cars, and 21.091 m for the front and middle cars
in the sustained-stop runs. The rear car receives a warning about the
front car. The intervening car follows SUMO's own car-following rules.
These spacings are longitudinal position differences including the length
of the car ahead. The experiment cannot establish real braking performance
or collision risk.

## Reproduce the experiments

Load OMNeT++ and INET with the embedded SUMO library available. From the
repository root, use a debug build and Python 3.11 or newer. Matplotlib
is only required for the figure.

```sh
opp_featuretool enable AutomotivePlatform
make makefiles
make MODE=debug -j6
cd examples/automotive/platform
inet --debug -u Cmdenv -c Distributed -r 0
python3 check.py --jobs 4 --results results --plot timing.png --replay results/connected.html
python3 check_sink.py
```

Open `results/connected.html` locally. The replay includes the 37 cases
that share a 2 s duration and a 100 ms traffic step. Select `DomainLate`
and compare its speed with `ZonalLate` at 1 s to inspect the missed
traffic step. Add `--reuse` to the benchmark command to repeat analysis
without simulation. After interruption, use `--resume` with the same
results directory. A fresh run refuses to overwrite existing evidence.
The output folder contains
a log per case, SUMO configurations for the step sweep,
`results/*.sca`, `results/*.vec`, the filtered `observations.csv` and
the compact `summary.csv` reproduced here as [measurements.csv](measurements.csv).
Keep the log prefix and module levels in [omnetpp.ini](omnetpp.ini).
The [four lifecycle checks](../connected/multi-event.md#what-survives-a-restart)
also stop the CAN application or actuator with traffic in flight.

Each of the 50 conditions uses run 0, OMNeT++ seed set 0, SUMO seed 42
and no warm-up. Forty-seven cases last 2 s and three sustained-stop cases
last 5 s. These are targeted comparisons, with two incident phases at
each of six traffic steps and separate sweeps of the other factors.
The timing, traffic and failure levels are experimental choices. A repeated
run checks reproducibility under the same seeds. Independent traffic
samples would be needed for uncertainty estimates.

## Verification record

Verification used OMNeT++ 6.5.0 and SUMO 1.25.0 on Linux, with the INET
debug library. Both passes through the 50 conditions produced identical
measurement CSVs and timing PNGs. The second pass used the corrected
lifecycle and LIN code. Each pass exported 1,020 scalars and 787 vectors.
The quantities in the table below count different kinds of checks and
should not be added into one simulation total.

| Area | Checks completed |
|---|---|
| Brake path | 13 original connected configurations, nine multi-event cases, four shutdown and restart cases and the brake command unit fixture |
| Gateway | Three original configurations, four routing and buffering cases, six rejected configurations and three cluster periods |
| LIN | Three protocol files with five runs, five examples and four setup rejection checks |
| Signals | 13 Python tests and eight fixed or time-varying simulations, including two rejected inputs |
| Computation | 12 scheduling cases and two invalid parameter checks |
| Integration | Three CAN and three ITS-G5 protocol files, two SUMO test files including the TraCI and embedded speed-control cases, and three feature migration tests |
| Replay | Seven parser tests and a Firefox check of the 37-run page, including seeking, switching the comparison, fault labels and narrow-window layout |
| Documentation and source | 33 Mermaid diagrams rendered, local links checked, NED syntax validated and scoped architecture checks passed for the vehicle applications, CAN applications, LIN and SUMO mobility |

Review exposed four boundary conditions worth retaining in future tests.

- Late deliveries to a stopped actuator and unrelated CAN traffic during
  sender downtime used to abort the simulation. The stopped applications
  now discard those packets. The independent warning service can still
  withdraw a pending request while the sender is down. Its next snapshot
  contains only current actions.
- A master-published LIN value must survive a change from a sporadic
  schedule to an unconditional poll. Retaining the value separately from
  its pending flag removed two missing responses in the
  [cross-table test](../../../tests/protocol/lin/schedules.md#master-polling-across-tables).
- The LDF encoder now fills unused bits with ones. The first body sample
  changed from `7e bc 0a 01` to `7e bc fa 01`. CAN padding remains zero.
  The [signal guide](../signals/dynamic.md) gives the bit positions and
  specification reference.
- CAN signal encoding can reject a sample. Packing before packet
  allocation avoids leaving an owned packet behind on that error path.
  An offset and scale test also checks that floating-point cancellation
  does not reject a representable physical value.

The verification scope excludes release builds, complete reduced-feature
linking, the repository-wide regression suite and hardware interoperability.
