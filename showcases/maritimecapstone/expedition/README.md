# Maritime expeditions · M76–M154

[Open the synchronized comparison](comparison.html) · [Direct links](direct.svg) · [Routed links](routes.svg)

[Native acoustic refraction](../../acousticchannels/RAYS.md) advanced
the first arrival by 128.464 µs over 1 km in the synthetic thermocline.
[Single reflections](../../acousticchannels/REFLECTION.md) added 20.848 ms
via the surface and 104.559 ms via the bottom in a 250 m water column.
[Receiver scheduling](../../acousticchannels/LISTENING.md) restored
three deliveries by shifting the wake and sleep commands together in
a separate 300 m water column.
[Spatial noise](../../acousticchannels/NOISE.md) raised the background
by different amounts at two receivers equally far from the transmitter.
[Adaptive power and bitrate](../../acousticchannels/ADAPTIVE.md) saved
43.75% of radiated energy versus fixed robust mode, with one fewer
successful decode in six attempts.
On a separate burst trace, [one parity block](../../acousticchannels/CODING.md)
raised successful decodes from two to four out of six. Changing the
block length changed which packets survived.

[Optical probing and steering](../../underwateroptical/HYBRID.md)
reduced the middle observation's delivery time from 177.62 ms to
1.77 ms on a three-point survey. The fixed optical route delivered
two of three observations. Both the acoustic route and the hybrid
policy delivered all three. On a separate [magnetic induction link](../../acousticchannels/INDUCTION.md),
doubling pickup turns raised ideal power at 3 m from 67.3 to 269.2 pW,
crossing the 100 pW reception threshold.

[Reserving acoustic airtime](../../underwateroptical/HYBRID.md#reserving-the-acoustic-channel)
after optical timeout increased the middle observation's delay from
177.62 to 653.97 ms. Both policies delivered all three observations
with a working return path. The survey has no competing sender.

The [five-MAC contention comparison](../../acousticfama/CONTENTION.md)
adds CSMA and TDMA to the short-range ALOHA, FAMA and tone experiments.
At a two-second offer interval, TDMA delivered 100% and CSMA delivered
93.3% of observations. The ideal synchronized TDMA schedule uses known
sensor membership. An optional FAMA retry policy also waits for a
potential grant to expire, so a receiver can issue a fresh grant.

The [simultaneous acoustic multipath experiment](../../acousticchannels/MULTIPATH.md)
measured a peak power 2.361 times the direct-path power and an additional
104.559 ms of receive-window occupancy. A following frame can interfere
with the echo tail. [Sampled optical tracking](../../underwateroptical/DYNAMIC-TRACKING.md)
at 45°/s kept all three survey offers optical, while a 10°/s actuator
needed acoustic fallback at the turn.

The [three-bearer survey](../../underwateroptical/THREE-BEARER.md)
used optical at 10 m, induction at 2 m and acoustic at 14.14 m.
At 2 m, induction reduced elapsed time from 189.53 to 22.68 ms
relative to the case where both preferred probes failed.
[Transmitted acoustic feedback](../../acousticchannels/FEEDBACK.md)
also reproduced the ideal modem's five-of-six delivery result
with actual return packets. A 25 nW return transmitter added
39.6 nJ, bringing total radiated energy to 140.85 nJ.

In the [distributed AUV task allocation](../../maritimecooperation/TASKS.md)
study, two vehicles exchange bids over UDP and independently agree
on distinct task locations. A crashed vehicle stops mid-leg, rejoins
the next round and completes its remaining leg. In the
[cooperative navigation experiment](../../maritimecooperation/NAVIGATION.md),
a received pose report triggers a six-second hold, increasing sampled
minimum separation from 0.283 to 4.201 m.
The [cooperative localization and tracking experiments](../../maritimecooperation/OBSERVATIONS.md)
use actual acoustic position beacons for a static 3D fix and moving
target estimation. Compared with following the last reported
position, extrapolation reduces mean separation from 2.076 to
1.159 m. Both receivers invalidate expired estimates.
The [formation and docking experiments](../../maritimecooperation/FORMATION-DOCKING.md)
extend this to three vehicle formations and a native request/grant
charging exchange. A shared leader broadcast reduces the triangle
formation's slot RMSE from 1.981 m to 1.368 m with extrapolation.
The docking vehicle receives 15 J during the confirmed five-second
charging period.
The [energy-aware mission and shared berth experiments](../../maritimecooperation/ENERGY-SHARED-DOCK.md)
integrate propulsion, hotel, radio and charging power with
INET energy storage. The energy-aware vehicle returns successfully
from a survey when an unconditional vehicle with the same 30 J
battery depletes partway through its return. A shared berth uses
FIFO or configured priority and expiring reservations.
The [distributed fleet autonomy experiments](../../maritimecooperation/FLEET-AUTONOMY.md)
extend task selection to three or more configured vehicles with
local battery feasibility and use round-based majority voting
for formation leader recovery. Four vehicles compete for three
tasks, while two surviving formation members can elect a
replacement leader after a crash.
The [adaptive charging and reliable berth experiments](../../maritimecooperation/ADAPTIVE-RELIABLE-DOCK.md)
select charging time from the remaining mission energy requirement
and optionally limit it when other vehicles are waiting. The
reliable exchanges recover missed grants, arrival confirmations,
cancellations and releases with bounded retries. The direct matched
survey needs 17.2% less charging energy, and staggered terminal
retries free the shared berth 25.150 s earlier than the paired
unreliable case.

[Native buoy feedback experiments](../../maritimegateway/FEEDBACK.md)
measure the effect of transmitted confirmations, class scheduling and
deadline-limited retries over UDP.

[Multi-bearer receipts](../../maritimegatewayvde/unified/RECEIPTS.md)
show how reverse Ethernet traffic changes the gateway's estimates
for UDP, terrestrial VDE, satellite VDE and BPv7.
[Multipath recovery](../../maritimegatewayvde/unified/MULTIPATH.md)
shows how terrestrial VDE rescued a copy after a UDP port error.

[BPv7 restart recovery](../delivery/RESTART.md) and
[two-of-three coding](../../dtncollection/ERASURE.md) cover storage
outages and partial contacts. In the combined control a relay recovered
three bundles after a crash and delivered a complete 17-byte observation
using two. Parity raised peak serialized storage from 142 to 213 bytes.
The restart and coding comparisons passed 29 configurations in each
build mode, including three legacy collection controls.

[Concurrent coding](../../dtncollection/BATCH.md) recovered all three
records in six slots. Planning for that window reduced peak relay
storage from 633 to 422 bytes. The [two-hop forecast](../../dtncollection/BATCH.md#deriving-the-budget-from-both-contacts)
uses contact times, pacing and expiry to estimate that budget.

**The new sampling rule recovered the 16.5 °C peak at shore with six
reports instead of seven.** The previous threshold policy delivered
four and missed the peak. All three native controls produced matching
counts and maxima in release and debug at seed zero.

## What reaches shore?

A sensor can miss an excursion before the network gets a chance to deliver it.
The reef trace peaks at 16.5 °C just one second after a 16.3 °C sample.
That 0.2 °C increment falls below the adaptive threshold. The new
`ReefExtrema` policy keeps strict running highs and lows alongside the existing
change and silence rules. It operates online, including before batch assembly.
A hard record cap still takes precedence.

```mermaid
flowchart LR
    S["🌡️ Sensor trace"] --> C{"New extreme<br/>or due?"}
    C -->|yes| G["📦 Gateway queue"]
    C -->|no| D["Suppressed"]
    G --> R["📡 Contact"]
    R --> H["🏠 Shore record"]
    H -. reverse contact .-> G
```

*Figure 1. Sampling, transport and confirmation are separate decisions.
The dashed return path requires an available reverse service.*

## Native experiments

1. Compare `ReefFixed`, `ReefAdaptive` and `ReefExtrema` in
   [missions.ini](../missions/missions.ini). Decode the last eight bytes of
   each source 42 numeric record as a big-endian double.
2. Run `TerrestrialBursts` in [the VDES harbor](../../vdes/omnetpp.ini).
   The application offers seven requests at 35, 37, 39, 49, 51, 53 and 63 s.
   The gap starts at the last request of each burst. The final burst is
   partial. A periodic sender uses burst size one and a positive burst gap.
   Expiry remains absolute. Compare submissions, asynchronous completions
   and successes separately. Stopping the application cancels its train.

| Source 42 · release run 0 | Reports | Highest sent | 70 s sample |
|---|---:|---:|---|
| Every sample | 7 | 16.5 °C | retained |
| Change and silence | 4 | 16.3 °C | omitted |
| Also keep running extremes | 6 | 16.5 °C | retained |

```mermaid
xychart-beta
    title "Reef trace · individual sampling instants"
    x-axis "Time (s)" [64,65,68,69,70,73,74]
    y-axis "Temperature (°C)" 10 --> 18
    line [11.8,11.9,15.2,16.3,16.5,12,11.8]
```

*Figure 2. Samples are equally spaced on this categorical axis. The trace
has irregular time intervals. The last sample ties the initial minimum.*

In the release burst run, requests 1 and 2 succeeded, 3 was interrupted,
4–6 received no allocation and 7 was outstanding at 190 s. The single
request control sends a larger payload. These are scheduling checks and
cannot isolate the effect of traffic rate on delivery.

## Reproduce the checks

From the repository root with the INET and OMNeT++ environments active,
use a new output directory for each campaign.

```sh
python3 tests/maritime/campaign.py /tmp/expedition \
  --pattern 'vdes/omnetpp.ini:Terrestrial(Bursts|Coverage)$|missions.ini:Reef(Fixed|Adaptive|Extrema)$' --jobs 2
python3 showcases/maritimecapstone/expedition/verify.py /tmp/expedition
```

The runner expands the local maritime catalogue through OMNeT++ queries.
Use `--list` to enumerate without simulating. Each run gets a private copy
of its scenario directory and adjacent files from included INIs. External
input paths outside that tree may require additional staging. Wall time
includes process startup. A horizon override is a smoke test only.

## Predicting a crossing from shore

The new `CrossingTracks` configuration sends two vessels through the
same point at 200 s. The [encounter analysis](../../ais/analysis/encounters.py)
uses fresh estimates from the same receiver, ten seconds apart. It
estimates relative velocity in a local tangent plane and minimizes the
predicted separation over the next 90 s. It discards stale estimates,
pairs farther than 50 km apart and samples without a matching earlier
estimate. Latitudes above 80° in magnitude are outside its projection.

| Shore time | Estimated current distance | Predicted encounter time | Upper distance at predicted time |
|---:|---:|---:|---:|
| 120 s | 786.79 m | 200.032 s | 302.39 m |
| 150 s | 491.92 m | 200.043 s | 190.65 m |
| 190 s | 98.74 m | 200.046 s | 48.70 m |
| 200 s | 0.46 m | 200.044 s | 15.59 m |

The predicted times are close to the controlled crossing. The wide early
distance bound reflects assumed error of 5 m per fix plus 0.5 m per
second of report age. Extrapolation carries both endpoint errors forward.
This sensitivity interval is conditional on constant velocity. It is
neither a confidence interval nor a navigation recommendation. The two
builds produced identical CSVs with 288 estimates each.

```mermaid
flowchart LR
    A["🚢 Eastbound<br/>ship 0"] --> P["Crossing<br/>200 s"]
    B["🚢 Northbound<br/>ship 1"] --> P
    A -. AIS .-> S["📡 Shore tracker"]
    B -. AIS .-> S
    S --> T["Fresh pairs<br/>10 s apart"] --> E["Closest approach<br/>within 90 s"]
```

*Figure 3. Only the shore observations enter the predictor. The waypoint
intersection supplies an independent timing check.*

From the repository root, run the configuration and reconstruct its history.

```sh
python3 tests/maritime/campaign.py /tmp/crossing --pattern 'vesseltracking/omnetpp.ini:CrossingTracks'
python3 showcases/ais/analysis/encounters.py /tmp/crossing/0-0/CrossingTracks-0.csv /tmp/encounters.csv
```

## What changed when a return path was available?

The [interactive study](comparison.html) follows three vehicles and a
shared relay for 150 seconds. Select a mission, choose a record and move
the time slider. The queue number counts eligible records before service.
The delivery counter counts unique arrivals. An unconfirmed arrival can
produce another transmission.

```mermaid
sequenceDiagram
    participant Q as 📦 Relay
    participant S as 🏠 Sink
    Q->>S: Record 1 at 0 s
    Note over S: Arrives at 1 s
    alt Return contact
        S-->>Q: Confirmation at 2 s
        Note over Q: Retire record
    else No return contact
        Q->>S: Retry at 3 s
        Note over S: Same identity counts once
    end
```

*Figure 4. This example uses one tick of forward delay. A path is
ineligible if its arrival would coincide with expiry. The synthetic
acknowledgement takes one tick and consumes no reverse-link capacity.*

The control uses acoustic delivery without feedback. The adaptive run
adds feedback, alternate routes and a return-to-dock policy. The reef
case also changes sampling. The relay treats the bearer choices as
alternative end-to-end paths. It does not simulate their individual hops.
The profiles change several factors at once. They demonstrate sensitivity
and cannot attribute gains to one intervention.

| Five seeds, 0–4 | Control delivered | Adaptive delivered | What to inspect at seed 0 |
|---|---:|---:|---|
| Ocean Digital Twin | 76.5% | 100% | Sound-speed gradient and travel time |
| Offshore Wind Farm | 62.2% | 100% | Two of four targets inspected despite full delivery |
| Autonomous Seabed Survey | 76.1% | 100% | Low battery returns |
| Congested Shipping Strait | 75.7% | 100% | 120 vessel tracks competing for capacity |
| Global Maritime Internet | 76.5% | 84.3% | Both runs delivered 36 of 46 at seed 0 |
| Under-Ice Exploration | 76.5% | 100% | Accumulated position error without fixes |
| Coral Reef Observatory | 76.5% | 100% | 36 of 46 versus 31 of 31, including other traffic |
| Subsea Infrastructure Network | 76.1% | 100% | Reduced propulsion from 50 s |
| Autonomous Smart Harbor | 75.7% | 100% | One dock shared by three vehicles |
| Energy-Neutral Ocean Network | 76.5% | 100% | Synthetic 4 J per tick input and battery cap |

Percentages average each run's unique arrivals divided by offered
records. The five-seed offshore internet result has a population standard
deviation of 7.5 percentage points. Nine adaptive cases hit the ceiling.
The reef example illustrates why the fraction alone can mislead. The
adaptive run delivered fewer individual records. Its repeated synthetic
cycle is separate from the single native reef trace above.

## Where can an orbital relay reach a gateway?

| Direct visibility required | Inter-satellite routing enabled |
|---|---|
| [![Direct coverage, delay and outage](direct.svg)](direct.svg) | [![Routed coverage, delay and outage](routes.svg)](routes.svg) |

*Figure 5. North is up. Longitude runs west to east from −180° to 180°.
Each square spans ten degrees. Hover over a square in the standalone SVG
for its centre and value. Each panel has its own scale.*

The [atlas](../../vdes/constellation/atlas.py) samples 48 synthetic
satellites in two orbital groups at 850 and 1100 km, four ground stations
and 648 cell centres. It uses 24 snapshots spaced 180 s apart and a 10°
minimum elevation. For each snapshot, a shortest-path search finds the
least geometric distance to a visible station. Crosslinks must clear
Earth. Their capacity, pointing and acquisition times are unconstrained.
Mean availability across equally weighted cells rose from **11.8% to
91.9%**. The number of cells with no route in any sample fell from 433
to zero. This is a geometric upper bound under these assumptions. It
does not estimate the fraction of ocean area covered. Land cells are
included. Delay includes propagation only and averages reachable samples.
Outage is the longest sequence of missed samples multiplied by 180 s.

## Rebuild the analytical figures

From this directory, choose fresh output paths.

```sh
python3 -m unittest test_expedition
python3 missions.py /tmp/expedition-study --seeds 5
python3 ../../vdes/constellation/atlas.py /tmp/direct-atlas --direct
python3 ../../vdes/constellation/atlas.py /tmp/routed-atlas
```

The study writes a standalone HTML file and JSON with per-second traces
for seed zero and summary statistics across seeds. The optional
`--measurements` CSV accepts `range_m,loss_db` and fits an intercept and
log-distance exponent. The fit is reported separately. It does not change
the link budget. The regression test uses an exact synthetic slope.
For a held-out check, add `campaign,split` columns. Use `train` and
`test` on distinct campaigns. A same-stem JSON sidecar supplies
`instrument`, `source`, `license`, `version`, `channel` and `sha256`
as strings. A digest mismatch rejects the input. Metadata alone cannot
establish calibration quality. The JSON `checks` array retains counts,
environment and inspection totals for each seed after checking time,
position, energy, arrival and acknowledgement consistency.

## Implementation and evidence boundaries

| Proposals | Available here | Remaining work |
|---|---|---|
| M76–M84 | Native extrema selection, transmitted UDP feedback, multipath recovery, class and congestion scheduling, bounded retries, BPv7 restart and [cross-process queue transfer](../delivery/RESTART.md#moving-a-queue-between-processes), concurrent coded collection. | Transfer covers unsent whole bundles only. Coding uses one batch and two-of-three recovery. SQLite retains queued records only. |
| M85–M94 | Native direct-ray and simultaneous echo timing, spatial noise, scheduled listening, adaptive power and bitrate, transmitted modem feedback, parity recovery, optical probing, sampled tracking and three-bearer selection including coaxial induction. | Transmitted feedback uses dedicated return radios and a simulation-local identity and timestamp. Multipath combines powers incoherently, erasure detection is ideal and tracking uses sampled perfect target positions. Phase-resolved equalization, actuator acceleration and field calibration remain open. |
| M95–M104 | Central target assignment, contact and battery returns, limited propulsion, drift, relative corrections, native multi-vehicle bidding and runtime waypoint replanning, packet-based yielding, synchronized beacon localization, target tracking, formations with majority leader recovery, energy-aware survey return and shared packet-controlled charging berth with queue, priority, adaptive charging and bounded reliable exchange. | Fleet allocation assumes a fixed task catalogue and complete configured roster. Navigation assumes constant velocity and fixed right of way. Localization assumes surveyed static anchors and calibrated delay. Formation slots use a common coordinate frame and leader elections use synchronized rounds. Shared berth scheduling assumes cooperative leases and configured priorities. Dynamic membership, physical occupancy sensing and controller integration remain open. |
| M105–M114 | Native VDE burst trains and crossing tracks. AIS encounter reconstruction with error bounds. Generated traffic, horizon, obstruction and shore range tests in Python. | Installed antennas, terrain and shipboard and shore protocol integration. |
| M115–M124 | Geometric routing atlas. Separate corridor model with overlapping beams, channel reuse, shared quota, handover and finite beam budgets. | Native beam PHY, orbital queues, routing, service coexistence and energy accounting. Corridor coordinates are independent of the atlas. |
| M125–M134 | Offline synchronized comparison, animated rays, ray density, battery histories, active beams, relay events and generated figures. | Geographic 3D ocean, map editing, live instrumentation and packet correlation across native layers. |
| M135–M144 | Analytical checks, synthetic regression, five-seed variation, machine-readable evidence and parallel INI sweep runner. | Independent physical validation, qualified campaigns, full catalogue execution, cross-model checks and detailed profiling. |
| M145–M154 | Ten runnable paired sensitivity profiles. | Native integrated showcases and field validation. The twin is synthetic and has no live data feed. |

The native verification used focused recompilation of the two changed
translation units and three other users of the sensor header, followed by
relinking against existing objects in both modes.
Both application packages passed scoped architecture checks. Four invalid
VDE cases failed during initialization as expected. The existing `BulkTer`
control reassembled one 320-byte object in both modes. The interactive script
ran in JavaScriptCore with simulated canvas and document objects at 0, 70
and 149 s for every mission. A full browser render remains unverified.

OMNeT++ enumerated 756 runs in 296 configurations before the crossing
case was added. The separate crossing query adds one configuration and
one run. Ten feedback, fifteen restart, eleven coded collection and eleven
UDP receipt cases plus eleven multipath cases bring the total to
815 runs in 355 configurations. Twelve concurrent coding and eight
forecast cases plus seven acoustic timing and six spatial noise cases
give 848 runs in 388 configurations. Ten reflection and eleven
listening cases, twelve adaptive modem cases and twelve parity study
cases give 893 runs in 433 configurations. Eight probe, seven optical
steering, ten induction and six reservation cases bring the catalogue
to 924 runs in 464 configurations. All 31 additions and both original survey controls
passed in release and debug builds. Two 12-run contention configurations
and two deferred-retry cases give 950 runs in 468 configurations.
Ten simultaneous multipath cases and eight dynamic tracking cases
give 968 runs in 486 configurations. Nine three-bearer cases and
ten transmitted feedback cases give 987 runs in 505 configurations.
Nine distributed allocation cases and six cooperative navigation
cases extend the catalogue to **1002 runs in 520 configurations**.
The merged 2D visualization branch adds seven configurations.
Localization and tracking add nine, bringing the discovered
catalogue to **536 configurations**.
Formation control and docking add 14, bringing the discovered
catalogue to **550 configurations**.
Energy-aware missions and shared berth scheduling add 14 more,
bringing the discovered catalogue to **564 configurations**.
Distributed task allocation and formation recovery add 16 more,
bringing the discovered catalogue to **580 configurations**.
Adaptive charging and reliable berth coordination add 26 more,
bringing the discovered catalogue to **606 configurations**.
Underwater localization with uncertain measurements and sensor fusion adds
12 configurations (36 runs across three seeds), bringing the discovered
catalogue to **618 configurations**.
Uncertainty-adaptive acoustic ranging adds 12 configurations (36 runs
across three seeds), giving **630 configurations**.
Uncertainty-aware closed-loop waypoint navigation adds 12 configurations
(36 runs across three seeds), giving **642 configurations**.
Information-based acoustic anchor selection and retry deferral add
21 configurations (63 runs across three seeds), giving **663 configurations**.
Build repetitions and deliberate
configuration failures are excluded from the catalogue counts. The two offloading
variants and the reef extrema case passed a parallel one-second smoke
check. Enumeration alone does not demonstrate that every run succeeds.
