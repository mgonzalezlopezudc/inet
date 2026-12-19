# Automotive experiments and implementation report

The [platform consolidation report](platform/consolidation.md) inventories
the studies and shows how to run, recover and compare three of them.

The [local congestion study](platform/localbusy.md) tests live
warning scheduling with randomized competing traffic and false
burst announcements.

The [congestion timing study](platform/onset.md) varies when radio
traffic starts relative to braking. It compares advance notice with
measured congestion and traces the delay between the two signals.

The [processor queueing study](platform/queueing.md) traces how a
burst of radio traffic changes when a brake command encounters a
busy processor. It compares preemption and waiting in matched runs.

The [deadline study](platform/deadline.md) tests warning intervals
under a common radio airtime budget. It uses earlier runs to estimate
delivery probabilities and 128 fresh episodes to evaluate the policy.

The [braking-capability study](platform/capability.md) compares noisy
estimates, conservative bounds and known braking limits. It tracks
how urgency decisions change delivery and contact under interference.

The [stopping-margin study](platform/risk.md) tests whether the sender
can identify urgent warnings from vehicle reports. It recorded nine
fewer contacts than load alone across 128 matched episodes.

The [adaptive warning study](platform/adaptive.md) compares fixed and
load-dependent repetition across 128 new matched scenarios. It shows
how channel access affects delivery timing and rear-end contact.

The [repeated-warning study](platform/resilience.md) measures delivery
and rear-end contact under fading, interference and variable onboard
load. It includes paired comparisons and 95% confidence intervals.

The [rear-end contact study](platform/clearance.md) shows when a single
traffic update changes whether two vehicles make contact. It includes
matched layout comparisons and extended warning-loss trials.

The [braking study](platform/braking.md) compares 288 trials with CAN
traffic, ECU contention and receiver outage. It shows when a scheduling
delay adds 15 cm to stopping distance and how far the rear car travels
when it misses the warning.

The [incident timing study](platform/phase-study.md) compares 600 matched
triplets of distributed, domain and zonal control. At 100 ms resolution,
three of 100 incident times exposed the extra domain delay. At 1 ms
resolution, all 100 did.

Start with the [integrated vehicle platform](platform/README.md) to compare
distributed, domain and zonal control in the same three-car incident.
The [50-run benchmark](platform/measurements.csv) measures command delay,
traffic response, processor load and the effect of losing a delivery path.
With a warning at 898 ms, two layouts applied the brake before the 900 ms
SUMO step. The domain controller caught the following step, moving the
first observed speed change from 1.0 to 1.1 s.

![Measured actuator timing, speed response, SUMO steps and FlexRay cycles](platform/timing.png)

The [interactive vehicle replay](../../showcases/wireless/itsg5/replay/#follow-one-warning-through-the-vehicle)
follows one event from radio reception to vehicle motion. The sections
below document the original experiments and compatibility checks.

## Reading the network diagrams

The [live Qtenv guide](visualization.md) lists configurations, useful pause
times and the signals behind the arrows and bus panels. It also shows how
to display exchanges between applications in another INET network.

| Qtenv icons | What to follow |
| --- | --- |
| ![Vehicle](../../images/automotive/realistic/vehicle.png) ![Pedestrian](../../images/automotive/realistic/pedestrian.png) ![Roadside station](../../images/automotive/realistic/roadside.png) | In [traffic awareness](awareness/), the roadside station observes the car and pedestrian. |
| ![Gateway](../../images/automotive/realistic/gateway.png) ![ECU](../../images/automotive/realistic/ecu.png) ![Monitor](../../images/automotive/realistic/monitor.png) | The [gateway](gateway/) forwards CAN data to FlexRay and an Ethernet monitor. Some configurations also model processing time on an electronic control unit (ECU). |
| ![LIN master](../../images/automotive/realistic/controller.png) ![Door](../../images/automotive/realistic/door.png) ![Mirror](../../images/automotive/realistic/mirror.png) ![Lamp](../../images/automotive/realistic/lamp.png) | In [LIN body electronics](lin/), the master schedules the controllers shown by their vehicle parts. |
| ![Client](../../images/automotive/realistic/client.png) ![Server](../../images/automotive/realistic/server.png) | In [SOME/IP](someip/), the laptop discovers the service offered by the server. |

The examples use the realistic icons by default. To change one node's
appearance, choose a set in its NED display string. All three sets share
the same icon names and size tags.

| Icon set | Small gateway | NED display string |
| --- | --- | --- |
| [Realistic](realistic.png) (default) | ![Realistic gateway](../../images/automotive/realistic/gateway_s.png) | `@display("i=automotive/realistic/gateway;is=s")` |
| [Prism](prism.svg) | ![Prism gateway](../../images/automotive/prism/gateway_s.png) | `@display("i=automotive/prism/gateway;is=s")` |
| [Original](icons.svg) | ![Original gateway](../../images/automotive/gateway_s.png) | `@display("i=automotive/gateway;is=s")` |

## Connected vehicle experiment

The connected vehicle experiment follows an electronic brake warning from
the lead car through a simulated radio link and the receiving car's internal
network to a SUMO speed change. The direct and detailed paths let the reader
isolate the extra time spent inside the receiving vehicle.

The [state-of-the-art review](research/README.md) compares 16 research
questions with published work and identifies experiments that could
distinguish competing explanations for the results below.

```mermaid
flowchart LR
    A["Lead car<br/>electronic brake"] --> B["ITS-G5<br/>DENM 99 / 1"]
    B --> C{"Rear vehicle"}
    C -->|Direct| S["SUMO target selection"]
    C -->|Detailed| D["CAN 0x100<br/>8 bytes"]
    D --> G["Gateway"]
    G --> F["FlexRay A<br/>slot 3"]
    F --> R["Brake actuator"]
    R --> S
    G --> E["Ethernet monitor"]
    S --> T["Sampled speed<br/>every 100 ms"]
```

In the first 3 s run, braking started at 810 ms. The command reached the
rear CAN sender at 810.248 ms and the FlexRay actuator at 812.146 ms.
The Ethernet monitor is a separate observer. The actuator reads the first
eight bytes of a valid slot before applying its one-shot hold.

![Measured communication and control timing in the connected vehicle example](connected/response.png)

The direct and onboard traces coincide in panel B because both commands
reached the same 100 ms traffic step. Removing the warning or dropping the
one CAN command produced the same constant speed. Panel C separates each
action's expiry from cancellation and a timed release. Panel D shows a
separate run using predecessor speed and position reports. All panels use
run 0, OMNeT++ seed set 0 and SUMO seed 42. [Run all 13 checks](connected/).

Use a debug build of INET with the optional SUMO features for co-simulation.
These are bounded simulation profiles. The measured timings depend on the
particular traffic, schedules, rates and seeds.

## 1. Track overlapping hazards and arbitrate speed targets

The starting point was `5b1f140f95`. Inspection found a single hazard flag in
the vehicle responder and a sequence-only expiry signal in the DENM service.
Two stations can both originate sequence zero. The service now supplies the
complete action ID as signal details, retaining the original scalar value.
Each action gets its own deadline. A shared speed arbiter in SumoMobility
selects the lowest requested target. SUMO still enforces its vehicle dynamics.
A speed decrease after a warning alone cannot prove causality. Compare against
the matched control with the same traffic and seed. The optional direction
filter projects the event onto the heading at receipt. Its straight corridor
cannot identify road connectivity, grade separation or bends.

## 2. Deliver diagnostic and signal data

The initial diagnostic experiment revealed an ISO-TP delivery loop. The
transport had emitted a reassembled payload as a request. Marking it as an
indication delivered it to the application. Three ISO-TP protocol checks now
pass, including application receipt of 5, 100 and 5000 bytes. The two
[UDS examples and single-frame J1939 profile](signals/protocol-profiles.md)
passed their debug module tests. The [DBC codec](signals/) passed five
Python tests. Two receiver captures confirmed the encoded bytes for both
an ordinary speed and a zero-speed boundary case.
The [FIBEX importer](fibex/) translates absolute frame timings into an
existing FlexRay cluster template. All 28,983 samples in the 240 ms
PassiveBus run matched the reference schedule, seed set 0.

## 3. Observe pedestrians and stopped vehicles

The [awareness example](awareness/) exchanges simulated pedestrian and
perceived-object reports using private BTP payloads. In five six-second
debug runs, each receiver accepted 12 reports of each kind. The stopped,
moving, interrupted, clustered and separated controls delivered 1, 0, 0, 2
and 0 stationary-vehicle warnings. This tests an observation heuristic and
does not establish ETSI VAM or CPM interoperability.

## 4. Forward CAN frames and interrupt gateway input

The [gateway](gateway/) uses a standard-format eight-byte Classical CAN
input and fans out to a FlexRay buffer and Ethernet. The first debug run
forwarded ten frames and measured 218 microseconds to gateway ingress. The
Ethernet socket preserved padding. The verifier checks the eight useful
bytes in the 46-byte payload. A 30 ms ingress outage removed three of ten
updates. Both FlexRay peers still received the continuously repeated slot.
Time-aware shaping delayed each Ethernet packet by 282 microseconds in
the selected gate schedule.

![Measured gateway ingress, queueing and delivery times](gateway/timing.png)

## 5. Compare obstruction models

The existing environment already moved each vehicle with SUMO. An optional
type map now changes body and cabin geometry. The [coverage study](../../showcases/wireless/itsg5/coverage/)
sampled the same grid at four instants in four traffic scenarios. All 59,696
power samples matched across the embedded and TraCI backends. At 850 ms,
354 of 3,731 paths were attenuated by one car and 1,298 by one truck.
Configured solid aluminium can produce zero computed power. These are
propagation samples, without a packet reception or reliability claim.

![Received power by traffic density and configured vehicle geometry](../../showcases/wireless/itsg5/coverage/coverage.png)

## 6. Measure intersection trade-offs

The [intersection study](../../showcases/wireless/itsg5/sumo/README.md)
compared no advice, perfect information and live signal messages. With the
same approach traffic, red-phase advice reduced waiting from 3.1 to 0.4 s.
The 31.6 s trip still included one stop. A separate two-light experiment
reduced the emergency trip from 35.5 to 20.4 s and increased each crossing
trip from 20.4 to 35.6 s. The cost to crossing traffic matters when choosing
the priority policy. Both experiments used one deterministic traffic pattern.

![Approach speeds, waiting time and trip durations for the matched traffic simulations](../../showcases/wireless/itsg5/sumo/intersection-results.png)

## 7. Check scheduled traffic and service discovery

The [LIN](lin/) monitor accepted four frames in 41 ms. Suppressing one
publisher or corrupting the other publisher's checksum left two valid
frames. The [SOME/IP](someip/) unicast example completed two echo exchanges
separated by offer expiry. Missing replies and wrong method IDs each led
to two timeouts. A mismatched service instance yielded no accepted offers.
The protocol tests exercise nominal and fault cases with seed set 0.

## 8. Close the vehicle control loop

The ETSI ITS common data dictionary V2.4.1 defines dangerous situation 99
and emergency electronic brake engagement 1. The updated DENM codec
preserves the original stationary vehicle option. An independent ASN.1
encoder produced the 54-byte brake vector used by the
[protocol test](../../tests/protocol/itsg5/DenmDissemination.test). The
dissemination, event-coordinate and end-to-end station tests passed.

In the [connected example](connected/) the rear car first slowed at
1.000 s, 190 ms after the event. The added bus path took 1.898 ms from
radio delivery through CAN and the FlexRay slot. The two paths could reach
different SUMO steps with other traffic timing. The overlap case reached
8.7 m/s, compared with 10.5 m/s for a single warning. A cancellation from
the first station left the second station's warning active.

Review found that stopping a FlexRay host during its hold could leave the
brake applied. The actuator now withdraws the target and cancels its timer
on stop or crash. Both tests interrupted it at 1.05 s. Speed recovered to
15 m/s by 1.5 s. Both simulations ran beyond the original release deadline.
The [arbitration test](../../tests/misc/sumo/SumoSpeedControl.md) also checks
restoration of lower-priority speed requests on the original SUMO API.

## 9. Compare cooperative merging policies

The [merge study](merge/) used six 21 s runs on a fixed approach. Without
cooperation the mainline and ramp vehicles crossed at 9.6 and 11.3 s.
A 4 s requested gap delayed both to 15.6 and 18.4 s. An 8 s target let the
ramp vehicle go first at 11.3 s, delaying the mainline vehicle until 16.0 s.
The requested gap is a control input. SUMO decides actual right-of-way.

![Approach speeds, control requests and measured merge crossings](merge/merge.png)

## 10. Replay the original motorway and gateway experiments

The [interactive replay](../../showcases/wireless/itsg5/replay/) synchronizes
vehicle movement, received reports and warnings on the highway. Six vehicles
reacted in the enabled run. All six were traveling at 16.67 m/s at 10 s,
versus 34.807 to 38.000 m/s with responses disabled. The vehicle interior
view uses a separate 240 ms gateway experiment. Its timeline cannot explain
the highway speed difference.

![Highway replay and vehicle awareness display](../../showcases/wireless/itsg5/replay/replay.png)

## 11. Check reproducibility and feature selection

The connected-vehicle comparison ran twice with the same configuration
and seeds. Each pass checked 13 configurations. The repeated export of
173 vectors produced a byte-identical four-panel figure. These repetitions
check determinism. They do not measure variation between traffic populations.

The gateway depends on the FlexRay demonstration host. The SOME/IP example
uses the loopback interface in a standard host. Isolated feature checks
caught both dependencies. The feature upgrade now leaves the new dependent
models disabled when a saved profile excludes their prerequisites. Three
upgrade tests passed. Minimal profiles were checked with NED exclusions
and the full debug library, plus selected syntax-only compilations.

| Verification | Evidence |
|---|---|
| Vehicle speed and signal advice | Two test files passed, including 14 speed-control runs covering both backend settings and scripted arbitration |
| Radio and geometry | Two environment fixtures passed, including configured and fallback geometry |
| LIN and SOME/IP | Eight protocol runs and nine example runs passed |
| DBC and FIBEX | Eight Python unit tests passed |
| Documentation | All 13 Mermaid diagrams rendered to SVG. All local file links checked in the changed guides resolved |
| Build and structure | Debug library linked. NED syntax and architecture checks passed in all ten changed source areas |

Use the individual guides above for run commands, traffic parameters,
measurements and model boundaries. The results used OMNeT++ 6.5.0 and
SUMO 1.25.0 on Linux. Verification covered focused debug builds and runs.
Release builds, full reduced-feature linking, repository-wide regression
campaigns and independent interoperability checks for the new protocol
profiles remain outside the evidence reported here.
