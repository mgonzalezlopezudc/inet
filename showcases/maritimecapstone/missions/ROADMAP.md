# Maritime feature guide

[Mission results](index.html) · [Interactive comparison](compare.html) · [Reproduction steps](README.md) · [Model evidence](maturity.html)

**Use the INET cases to test packet behavior.** Use the analytical studies
to inspect a decision or its sensitivity to assumptions. Several proposals
now have working experiments and still need further integration before they
could support deployment claims. This guide separates those cases.

* **INET** runs a native simulation or changes an opt-in model.
* **Study** executes a separate calculation, event model or replay. It may
  exchange configuration or results with INET. The last column states how.
* **Tool** prepares, analyzes or presents data.
* **External input needed** identifies evidence missing from the workspace.

## Delivery, access and the underwater environment

| ID | Proposal | Implementation and boundary |
|---|---|---|
| M01 | Delivery-aware forwarding | **INET** · [Retire a matching bundle](../delivery/README.md) after a destination report. Locally originated whole bundles only. |
| M02 | Online gateway | **INET** · [Learn service estimates](../../maritimegatewayvde/unified/README.md) from matched sink signals and timeouts. The return notification is ideal. |
| M03 | Adaptive acoustic access | **INET** · [Switch between interfaces](../access/ONLINE.md) with a hold-down and fixed controls. Two independent media carry the two MAC formats. |
| M04 | Clock drift estimation | **INET** · [Two turnaround requests](../../underwaterrouting/adaptive/CLOCK-CALIBRATION.md) estimate the responder rate. Stable range and a known local rate are required. |
| M05 | Modem sleep | **INET** · [JANUS decoder startup and depletion](../../janus/doc/wake.rst). Synthetic receive-only powers and detector behavior. |
| M06 | Dynamic noise | **INET** · [Time-varying power multipliers](../../../tests/module/AcousticTimedBackgroundNoise_1.test) preserve the background spectrum. |
| M07 | Online vehicle planning | **Study** · [Reschedule on events](../../maritimeswarm/MISSION-CONTROL.md). Initial assignments feed INET. Later updates run in the planner. |
| M08 | Predictive optical selection | **Study** · [Forecast readiness](../../acousticchannels/environment/link_study.py) with perfect knowledge of the next sample. The native storm test checks present geometry. |
| M09 | Dynamic ocean | **Tool** · [Prepare time-indexed layers](../../acousticchannels/environment/README.md), currents, speed, reflection, absorption and optical availability for replay. |
| M10 | BELLHOP | **Tool, external input needed** · [Cache verified outputs](../../acousticchannels/environment/bellhop_cache.py). Mocked cache checks passed. The two solver integrations require the [qualified executable](../../../examples/acousticchannels/README.md). |
| M11 | Doppler effects | **INET and study** · The cable experiment exercises the existing motion penalty. [Sampled shifts](../../acousticchannels/environment/link_study.py) are first-order estimates. |
| M12 | Multipath reception | **Study** · Compare RMS delay spread with symbol duration. This is a feasibility rule without a waveform equalizer. |
| M13 | Surface and seabed | **Tool** · [Prepare direct and reflected paths](../../acousticchannels/environment/prepare.py) by the image method with incoherent power addition. |
| M14 | Magnetic induction | **INET** · [Coaxial loop packet transfer](../../acousticchannels/INDUCTION.md) uses ideal load power and optional exponential loss. The loss coefficient is a sensitivity setting. |
| M15 | Hybrid modem | **INET** · [Optical probes and acoustic fallback](../../underwateroptical/HYBRID.md) test both directions before each observation. The echo confirms reachability without reserving channel time. |
| M16 | Empirical modem profiles | **Tool, external input needed** · [Screen, fit and evaluate](../../acousticmodems/calibration/README.md) by acquisition group. Synthetic tests pass. No field profile qualified. |

## Cooperative networking and satellites

The [underwater study](../../underwaterrouting/adaptive/NETWORK-STUDY.md)
uses matched random draws for two access policies. Its single seed yielded
22 of 30 records in 61 attempts with fixed access and 23 in 56 with
adaptation. The [satellite study](../../vdes/constellation/NETWORK-STUDY.md)
uses one-second slots. A radio standard, measured beam pattern or fleet
coverage guarantee cannot be inferred from these abstractions.

| ID | Proposal | Implementation and boundary |
|---|---|---|
| M17 | Adaptive routing | **Study** · Rank shallower neighbors by depth, probability, energy and uncertainty. |
| M18 | Cooperative forwarding | **Study** · Try a second eligible relay after failure. Charge attempts and suppress duplicate deliveries. |
| M19 | Network synchronization | **Study** · Recover clock offset and rate from timestamp pairs. This assumes reference timestamps are available. |
| M20 | Neighbor discovery | **Study** · Refresh and expire neighbors from timestamped beacons. Beacon arrival is supplied. |
| M21 | Cross-layer selection | **Study** · Evaluate relay energy and transmission costs as the access mode changes. |
| M22 | Distributed localization | **Study** · A node with a range-based position fix supplies an additional anchor to a peer. |
| M23 | Satellite AIS fusion | **Tool** · [Combine receiver observations](../../ais/analysis/fusion.py) with feed loss, delay, age and bounded position errors. |
| M24 | Dynamic satellite link budgets | **Study** · [Recompute visibility and path power](../../vdes/constellation/network_study.py) along circular orbits. |
| M25 | Predictive handover | **Tool and INET** · [Rank visible minutes by forecast rate](../../vdes/constellation/ORBIT-GENERATOR.md). INET executes the generated schedule and records delivery. |
| M26 | Multiple beams | **Study** · Check geometric footprints, simultaneous transmissions and a co-channel collision threshold. |
| M27 | Onboard storage | **Study** · Keep queued packets until contact, expiry or overflow. |
| M28 | Inter-satellite links | **Study** · Check Earth occultation and transfer a queued packet between satellites before downlink. |
| M29 | Maritime VHF | **Study** · Test attenuation and terrain loss as scenario inputs. The terrain is not inferred from a map. |
| M30 | VDES traffic control | **Study** · Share capacity by packet class, priority and deadline. [Native coexistence experiments](../../vdes/aiscoexistence/) cover separate protocol cases. |
| M31 | Broadband paths | **Study** · Compare Wi-Fi, cellular and satellite routes as services with availability and capacity limits. |

## Vehicles, commands and storage

The [vehicle guide](../../maritimeswarm/MISSION-CONTROL.md) distinguishes
planner calculations from native collection tracks. The [contact study](../../dtncollection/planning/README.md)
uses observation bytes from the simulator. Its SQLite tables are separate
from the bundle agent’s in-memory forwarding state.

| ID | Proposal | Implementation and boundary |
|---|---|---|
| M32 | Vehicle digital twins | **Study** · [Six synthetic profiles](../../maritimeswarm/cooperative_mission.py) represent speed, sensors, power and drag. There is no live telemetry synchronization. |
| M33 | Energy-aware navigation | **Study** · Evaluate through-water velocity, cubic propulsion, hotel load, reserve and available charging. |
| M34 | Two-way commands | **Study** · [Accept or reject commands](../../maritimeswarm/mission_control.py) with acknowledgements, duplicate detection and expiry. |
| M35 | Distributed task allocation | **INET** · [Two cooperative AUVs](../../maritimecooperation/TASKS.md) exchange timed bids and independently compute the same assignment. A missing bid prevents local commitment. |
| M36 | Communication-aware trajectories | **Study** · [Select a feasible path](../../maritimeswarm/contact_mission.py) by offload completion and energy within the supplied alternatives. |
| M37 | Docking and charging | **Study** · Model request, grant, arrival, timeout and charging, with a separate ramp-power calculation. |
| M38 | Failure recovery | **Study** · Detect heartbeat timeout, return interrupted tasks to the pending pool and reassign after repair. |
| M39 | Cooperative mapping | **Study** · Merge distinct samples by cell. Conflicting identities are rejected. |
| M40 | Collision avoidance | **INET** · [Acoustic pose reports](../../maritimecooperation/NAVIGATION.md) drive yield and resume decisions in a synthetic crossing. Fixed right of way and instantaneous stopping are assumed. |
| M41 | Probabilistic contacts | **Study** · Compare policies with shared seeded contact openings and packet-loss opportunities. |
| M42 | Adaptive replication | **Study** · Vary the number of coded transmissions per contact as a deadline approaches. |
| M43 | Information value | **Study** · Rank anomaly sources, remaining lifetimes and creation times before transmission. |
| M44 | Persistent storage | **Study** · [Resume from SQLite](../../dtncollection/planning/study.py) with observations, batches, partial decoding and progress. Native BPv7 storage remains in memory. |
| M45 | Aggregation and compression | **Study** · Combine observations within the frame budget and compress the batch. |
| M46 | Network coding | **Study** · Recover an original batch from any two of three pieces using XOR parity. |
| M47 | End-to-end feedback | **INET** · [Return original observation identities](../delivery/README.md) to buoy, sensor and AUV endpoints over fixed-delay services. Source generation remains unchanged. |

## Interactive experiments

| ID | Proposal | Implementation and boundary |
|---|---|---|
| M48 | Dashboard | **Tool** · [Compare runs offline](compare.html), inspect measured energy, service windows and receipts. |
| M49 | 3D ocean scene | **Tool** · Rotate a projected local scene and inspect approximate geographic coordinates. The [native observatory](../observatory.ini) also has an OSG configuration. |
| M50 | Acoustic visualization | **Tool** · Use **Next AUV send** and 0.01× playback to inspect the estimated expanding wave. |
| M51 | Packet journey | **Tool** · Follow source, sequence, handoffs and first receipt through recorded application events. |
| M52 | Link budget | **Tool** · Inspect noise, power, threshold and margin at the replay clock. Values are one-second analytical samples, with no live simulator connection. |
| M53 | Time travel | **Tool** · Scrub or step through recorded events. Replay leaves the original simulation unchanged. |
| M54 | Graphical scenario designer | **Tool and INET** · [Drag nodes and export NED and INI](DASHBOARD.md). The analyzer checks the generated network and run identities. |
| M55 | Experiment reports | **Tool** · [Generate HTML and PDF](run.py) with paired results, original diagrams and a clearly marked companion-study summary. |
| M56 | Scenario comparisons | **Tool** · Find the first differing observation event even when totals agree. |

## Mission cases and research checks

The [mission definitions](missions.ini) share a small observatory network.
The examples measure the communications effect of the stated intervention.
They contain synthetic conditions and no real emergency or infrastructure data.

| ID | Exercise | Change under test |
|---|---|---|
| M57 | Tsunami warning | **INET** · Provide a short early contact for a supplied test alert. |
| M58 | Offshore infrastructure | **INET** · Switch away from optical service in turbid water. |
| M59 | Smart port | **INET** · Double the forwarding opportunities during a narrow shore window. |
| M60 | Search and rescue | **INET** · Send acoustic copies of test beacons and count duplicates. |
| M61 | Arctic expedition | **INET** · Move a sparse contact ahead of observation expiry. |
| M62 | Marine ecosystem | **INET** · Compare radio energy and the missed peak under sample suppression. |
| M63 | Subsea cable | **INET** · Sweep Doppler tolerance on a faster inspection track. |
| M64 | Storm observatory | **INET** · Check optical alignment while a timed noise burst affects the vehicle. |
| M65 | Global connectivity | **Study** · [Compare two fleet sizes and ground layouts](../../vdes/constellation/fleet_study.py) with four equatorial vessels. Worldwide coverage remains untested. |

See the [regression runner](../../../tests/maritime/README.md) and
[research report](../../../tests/maritime/research.md) for reproduction and
the meaning of each comparison.

| ID | Proposal | Implementation and boundary |
|---|---|---|
| M66 | Benchmark suite | **INET and tool** · Common run selection, workload checks and machine-readable results. |
| M67 | Paired experiments | **Tool** · Paired confidence intervals and precision-based stopping with an explicit run limit. |
| M68 | Global sensitivity | **INET and tool** · Decompose delivery variance over a uniformly weighted 12-cell factorial grid. |
| M69 | Analytical checks | **Tool** · Check travel time, vehicle position and energy against independent calculations. |
| M70 | External simulator | **Study** · [SimPy direct-path model](../../../tests/maritime/simpy_link.py) consumes the common workload without measured outcomes. |
| M71 | Versioned datasets | **Tool** · Verify input digests and record origin, license, version and optional calibration metadata. |
| M72 | Scaling and profiling | **Tool** · Record simulated time, events, wall time and memory. The measured parsing improvement applies to CSV processing only. |
| M73 | Showcase regressions | **INET and tool** · Execute one representative per discovered INI with separate behavioral suites. Other configurations require explicit selection. |
| M74 | Reproducible environment | **Tool** · [Pinned Python dependencies](../../../tests/maritime/requirements-research.txt), binary and feature digests. The compiled simulator and optional solver are separate. |
| M75 | Model maturity | **Tool** · [Search model evidence](maturity.html) with per-claim assumptions, checks and limitations. |
