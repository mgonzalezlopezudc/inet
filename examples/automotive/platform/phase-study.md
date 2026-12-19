# When does a scheduled brake command miss the traffic update?

**The domain layout delayed the first slower speed sample by 3 ms on
average at all six SUMO steps.** The distribution changed sharply. At
1 ms resolution all 100 incident times showed a delay of 1–5 ms. At
100 ms resolution 97 showed a tie and three showed a 100 ms delay.
The [original benchmark](README.md) hit one of those three at 898 ms.

![Actuation delay by incident time and a heat map of extra time to the first slower speed sample](phase.png)

*Figure 1. Each column represents one incident time. In A the closely
spaced distributed and zonal traces overlap at this scale. The domain
trace repeats every 5 ms, the FlexRay cycle length. In B each cell
compares two measured rear speed traces at the same incident time and
traffic step. Pale cells indicate equal first response times.*

| Traffic step | Domain later than distributed | Same sample | Mean extra time | Maximum extra time |
|---:|---:|---:|---:|---:|
| 1 ms | 100 / 100 | 0 | 3 ms | 5 ms |
| 5 ms | 60 / 100 | 40 | 3 ms | 5 ms |
| 10 ms | 30 / 100 | 70 | 3 ms | 10 ms |
| 20 ms | 15 / 100 | 85 | 3 ms | 20 ms |
| 50 ms | 6 / 100 | 94 | 3 ms | 50 ms |
| 100 ms | 3 / 100 | 97 | 3 ms | 100 ms |

The zonal layout had the same first slower sample as the distributed
layout in all 600 pairs. Its actuator took 1.506760 ms after engagement,
compared with 1.484334–1.490334 ms for distributed control and
2.146075–6.146075 ms for domain control. In every layout the actuation
delay for any given incident time stayed constant across the six traffic
steps. The radio delay was 0.248334 ms throughout.

### Why the mean stays the same here

The domain actuator missed the 900 ms submission for incidents at
896, 897 and 898 ms while the distributed and zonal actuators made it.
At 895 ms all three made it. At 899 ms all three missed it. The raw
actuator timestamps around this boundary confirm the transition.

| Incident | Distributed applied | Domain applied | Zonal applied | First slower sample, distributed / domain / zonal |
|---:|---:|---:|---:|---:|
| 895 ms | 896.486 ms | 897.146 ms | 896.507 ms | 1000 / 1000 / 1000 ms |
| 896 ms | 897.486 ms | 902.146 ms | 897.507 ms | 1000 / 1100 / 1000 ms |
| 897 ms | 898.486 ms | 902.146 ms | 898.507 ms | 1000 / 1100 / 1000 ms |
| 898 ms | 899.486 ms | 902.146 ms | 899.507 ms | 1000 / 1100 / 1000 ms |
| 899 ms | 900.488 ms | 902.146 ms | 900.507 ms | 1100 / 1100 / 1100 ms |

Each tested step of 5 ms or more is a multiple of the FlexRay period.
The same three incident offsets straddle each submission boundary.
At a 20 ms step there are five such boundaries, giving 15 delayed cases
of 20 ms each. At a 100 ms step there are three delayed cases of 100 ms
each. Both totals are 300 ms over 100 cases. At a 1 ms step the observed
delay cycles through the five integer values from 1 to 5 ms equally often.

The mean onboard delay difference was about 2.661 ms. The 3 ms mean
for sampled motion also reflects the integer incident grid and fixed
clock alignment. **Use actuator timestamps to compare the electronics
and report the distribution of sampled responses separately.** The
sweep found ties and changes in the size of the difference, with no
ranking reversal. A useful follow-up would vary the clock alignment and
include noncommensurate steps and submillisecond incident offsets.

The [individual measurements](phase.csv) use absolute incident time
and elapsed times from that instant. The [paired summary](comparison.csv)
uses distributed control as the reference. A positive delta means later
motion. All 600 triplets passed the timing test below, as did the 12
additional no-warning controls.

## Design

Use three electronics layouts, six traffic steps and 100 incident times
from 800 through 899 ms inclusive. All 1,800 conditions reuse the same
network, drivers, ECU demand and seeds. Each millisecond in the interval
gets equal weight. The resulting counts describe this grid, with no
assumption about the distribution of braking times in traffic.

Record lead brake engagement, the rear CAN command, actuation and the
first rear speed sample below the initial 15 m/s. Check that the warning
produces one command and one application. A paired comparison holds
the incident and SUMO step fixed. Sampling at integer milliseconds leaves
submillisecond behavior between points unresolved.

## Audit and baseline

The independent review found a comparison risk. Even the CAN transfer
took different times in the original 810 and 898 ms runs. Payload bits
can change the serialized length. Replaying a single measured delay at
100 new timestamps would suppress this variation. The sweep instead
executes each simulation from startup and checks the measured command,
processor and actuator events. The review also identified missing defaults
for module paths and the signal receiver's FlexRay slot. The baseline
now supplies them. The explicit paths used by the experiment remain
unchanged.

The source baseline ends at `e28d81bfdb` and includes four local commits.
The first covers CAN payload handling and signal conversion, the second
covers warning lifetimes and SUMO integration, the third introduces the
in-vehicle networks and ECU scheduler and the fourth adds replay and
research reports. The builds used OMNeT++ 6.5.0 on Linux. The full
release build used the optional `AutomotivePlatform` feature, embedded
SUMO and the existing compatible release objects.

| Reduced build | Check after regenerating the makefile and relinking |
|---|---|
| Disable AutomotivePlatform and ConnectedVehicle | The gateway completed its General run. |
| Also disable AutomotiveGateway, Lin and Someip | The standalone CAN example reached 1 ms. |

The reduced builds reused compatible objects after comparing the generated
feature defines. These checks cover source exclusion, linking and startup.
They do not measure clean build time.

## Timing check

A SUMO step publishes the vehicle sample before submitting newly queued
commands. The first slower speed in this free-flow experiment should
therefore appear at the second step boundary strictly after actuation.
The checker evaluates this prediction with integer femtoseconds and
compares it with the recorded speed vector. It also checks the actual
sample spacing, incident time, architecture-specific module paths,
one 1 ms ECU job, one brake application, the initial speed and both seeds.
Two additional no-warning controls per step brake the lead car at 800
and 899 ms and require the rear car to remain at 15 m/s.

```mermaid
sequenceDiagram
    participant L as Lead brake
    participant D as Distributed
    participant G as Domain
    participant S as SUMO
    L->>D: 898 ms incident
    L->>G: Same incident in paired run
    D->>S: Applied at 899.486 ms
    Note over S: 900 ms sample and distributed submission
    G->>S: Applied at 902.146 ms
    Note over S: 1000 ms distributed slowdown and domain submission
    Note over S: 1100 ms domain slowdown
```

*Figure 2. Paired 100 ms runs from the original benchmark. A request
made at a boundary after the manager has run waits for the next update.
The prediction assumes an unobstructed speed change and would need to
be rechecked for competing controllers or a binding car-following limit.*

## Reproduce the sweep

Load the SUMO-enabled OMNeT++ and INET environments. Use Python 3.11
or newer with Matplotlib. From the repository root run

```sh
opp_featuretool enable AutomotivePlatform
make makefiles
make MODE=release -j6
cd examples/automotive/platform
python3 phase_sweep.py --jobs 4 --results results/phase
```

[The runner](phase_sweep.py) copies the original SUMO configuration with
absolute input paths and changes only its step length. Each simulation
lasts 1.15 s, long enough for the final possible response sample in these
configurations. OMNeT++ seed set 0 and SUMO seed 42 stay fixed. Each
process handles up to 20 runs to amortize loading the network definitions.
The output contains the generated inputs, logs, native result files,
filtered vector exports, two CSV tables and the plot. Allow several GB
of disk space. Add `--reuse` to reanalyze existing results. Use `--resume`
after interruption only with the same model, build, configuration and
seeds. Start a fresh output directory when any of these change.

The initial batch launch encountered a temporary storage limit and
NED discovery errors when a second build tree briefly appeared under an
example directory. The reduced build was relocated outside all NED roots.
All 20 affected batches were rerun in full on disk. A successful
batch requires the expected count of time-limit completions. Per-run
checks use the recorded vectors, independently of the console progress.

## Verification

All 102 batches completed. The logs matched the 1,800 study runs and
12 no-warning controls. The analysis checked command counts and recorded
timestamps and rejected missing or mismatched inputs in separate tests.
Reanalyzing the saved results reproduced both CSV files and the figure
byte for byte. This checks the analysis. The simulations ran once each
in the accepted batches.

The campaign used an incremental release build. Two reduced feature
configurations passed smoke tests after relinking existing objects.
Clean builds of those configurations remain unverified.

The debug protocol suite passed all 55 selected test files in 33 min 46 s.
These comprised 34 CAN, 14 ITS-G5, three ISO-TP, three LIN and one SOME/IP
file. The Python checks passed all 13 automotive, seven replay and three
feature migration tests. The documentation checks rendered 34 Mermaid
diagrams. Verification excluded the full INET regression suite and
hardware interoperability.
