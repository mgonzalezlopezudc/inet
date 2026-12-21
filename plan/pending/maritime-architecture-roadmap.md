# INET-Maritime architecture roadmap

Keep protocol decisions with the components that own their state. The changes below cover AIS station data and reporting cadence, DTN scheduled forwarding, submission statistics and replication settings, underwater relay eligibility and suppression, VDES receiver wiring and access priorities, and maritime gateway selection and packet handoffs. They keep production NED configuration and event scheduling in the existing modules.

The review baseline is `ec540bbcea37824f557f8571b168f7f5a70fcd21`. The [previous ownership review](../evidence/maritime-architecture.md) and [completed extractions](../evidence/maritime-model-refactoring.md) cover shared estimate-adapter lifecycle and binary64 encoding. Keep those changes and the existing layer and feature boundaries.

## Architectural objectives

A1–A6 are the high-priority coupling problems. A7–A9 guide maintenance as new models and integrations arrive. The priority reflects architectural impact. [C1–C19](#implementation-sequence) address parts of A1–A6.

### A1. Separate AIS access decisions from event scheduling

[AisMac](../../src/inet/linklayer/ais/AisMac.cc) selects slots, maintains reservations, schedules reports, processes assignments, arbitrates application traffic and controls the radio. C1 addresses the dependency described in A6 by moving three parameter lookups behind the existing reporting API. It leaves access decisions in the MAC.

When a profile change affects several mechanisms, isolate the smallest rule that can be tested independently. For example, [reporting cadence](../../src/inet/linklayer/ais/AisMac.cc#L2058) depends on heading and course history, anchor dragging, congestion, synchronization and assignment state. Two stations moving at the same speed can report at different intervals. Test a single interval-selection rule with explicit inputs. Keep history updates, qualification timers and transition order in the MAC until a separate state owner is justified. Reuse [AisSlotMap](../../src/inet/linklayer/ais/AisSlotMap.h) for slot state. Verify unchanged random draws and transmission order on unrelated access paths.

### A2. Separate bundle state from transport operations

The [bundle protocol agent](../../src/inet/applications/dtn/BundleProtocolAgent.cc#L92) queries the UDP adapter for its replication settings through typed accessors (C5). C2 moves submission counting to the agent. C9 removes the UDP adapter’s friend access and puts scheduled bundle eligibility in the agent. C18 gives the agent sole responsibility for resolving its UDP adapter path. C26 lets the [UDP adapter](../../src/inet/applications/dtn/BundleUdpCla.cc#L142) query the agent’s forwarding policy after local initialization. The [TCP adapter](../../src/inet/applications/dtn/tcpcl/BundleTcpCla.cc#L153) can check for a conflicting scheduled UDP configuration before the agent initializes.

When a transport change requires editing another adapter or duplicating a compatibility rule, identify the operation they share. The agent determines whether a retained bundle is available for forwarding and owns admission, data preparation, expiry and credit accounting. Each adapter determines whether it can transmit that bundle now. [UDP](../../src/inet/applications/dtn/BundleUdpCla.cc#L399) checks contact windows, pacing and peer MTU. [TCP](../../src/inet/applications/dtn/tcpcl/BundleTcpCla.cc#L401) checks session state, peer compatibility and transfer limits.

Preserve the distinction between UDP submission, confirmed TCP transfer and final application delivery. Check that the affected adapter can report attempts, interruptions and outcomes without reading another adapter's settings or mutating agent internals. Keep transport-specific compatibility rules local.

### A3. Make underwater forwarding decisions independently testable

The [four NED presets](../../src/inet/applications/underwaterrouting/UnderwaterForwarder.ned) select one UDP overlay. When a new policy would require edits to existing algorithms, separate eligibility, progress, holding time or suppression at the decision that varies. Keep socket handling, packet ownership, pending records, duplicate history, timers and delivery in the forwarder. A new policy should leave the decisions of existing algorithms intact. C27 uses INET’s serializer registry to serve both field-based forwarding and raw-byte acoustic transmission.

The [receive handler](../../src/inet/applications/underwaterrouting/UnderwaterForwarder.cc#L766) illustrates why the decision boundary matters. Hop-by-hop vector-based forwarding (HH-VBF) can cancel a pending relay before the pipe check. VBF updates suitability history after the check. C4 and C8 isolate the suppression decisions. C19 shares the range, pipe and progress checks for new arrivals while preserving that order.

### A4. Limit gateway subclasses for combinations of services

The [gateway hierarchy](../../src/inet/applications/maritimedtnvde/MarineDtnMultiBearerGateway.cc#L78) combines transport choices with queue and selection policies. When a new bearer or a repeated defect forces changes in multiple classes, trace admission, queuing, availability, [selection](../../src/inet/applications/maritimevde/MarineMultiBearerGateway.cc#L315), submission, completion and feedback. C16 shares readiness and static preference across paths. C28 gives the base gateway sole ownership of the queue and byte count. Isolate any further duplication at the step that causes it. The [satellite service](../../src/inet/applications/maritimevde/MarineSatMultiBearerGateway.cc) is a precedent for socket lifecycle.

Where existing admission and selection rules suffice, integrating another service should require no combination-specific gateway subclass. Keep observation admission, bundle retention and final delivery receipts distinct.

### A5. Encapsulate VDES radio layout and equipment commitments

Two changes expose different dependencies.

- **Receiver layout.** C6 separates receiver storage order from channel roles. The [radio port](../../src/inet/physicallayer/wireless/vdes/VdeTerRadioPort.ned) maps its receivers to outputs. The [vessel](../../src/inet/node/vdes/VdesVessel.ned#L182) connects those outputs to the [MAC inputs](../../src/inet/linklayer/vdes/ter/VdeTerMac.ned#L59). Keep these gate roles stable when changing the port layout.
- **Reservations.** The [coordinator](../../src/inet/linklayer/vdes/VdesTransmissionCoordinator.cc#L42) delegates terrestrial receive protection to the MAC (C14). The [short-data test](../../tests/protocol/vdes/vde-ter-rac.md) checks AIS and ASM access at the terrestrial bulletin boundary and at the first and last reply opportunities. When adding a reservation, let the MAC interpret its own commitments. Preserve synchronous queries and equipment-wide priority decisions in the coordinator. A reservation covered by an existing priority rule should require no new coordinator branch.

Keep shared VDE service messages in the terrestrial package until a separate build or external consumer justifies migrating generated names and consumers.

### A6. Make dependencies visible in NED and C++

[UDP ingress](../../src/inet/applications/maritimevde/MarineVdeUdpIngress.cc#L40) and [terrestrial reception](../../src/inet/applications/maritimevde/MarineVdeTerReceiver.cc#L50) resolve a named gate and send directly. C17 documents and tests both handoffs. When replacing an endpoint or changing a node topology, trace the affected gates, module paths, parameter reads, concrete casts and private access. Classify each dependency as packet transfer, local control, query or notification.

Prefer visible gate connections for stable packet paths, typed calls for synchronous decisions and signals for independent observations. Retain direct delivery where the topology requires it and document how to resolve the target. Trace the original endpoint through the revised boundary and verify unchanged packet ownership, delivery order and timing. For a replacement, verify the shared contract and test any intentional timing differences against the replacement's declared behavior.

### A7. Keep package ownership aligned with optional features

[Feature definitions](../../.oppfeatures#L374) separate observation services, transport integrations and recorders. Before adding another combination package, identify which feature requires each dependency. Keep shared observation formats and gateway policy independent of optional adapters. Keep recording code with its optional consumers. Retain optional integration packages where they isolate dependencies. Compile and load the affected NED types under each previously supported minimal feature combination and the integrated configuration. Preserve existing imports unless a migration has a concrete consumer.

### A8. Separate cooperative decisions from vehicle motion

[Fleet formation](../../src/inet/applications/underwatercooperation/CooperativeFleetFormationApp.cc#L48) and [peer applications](../../src/inet/applications/underwatercooperation/CooperativePeerApps.cc#L47) resolve a specific mobility implementation. When a second vehicle model needs the same commands, define the smallest motion-control role both support. Applications own peer communication and mission decisions. Mobility owns the trajectory. Verify that changing the vehicle implementation requires no changes to peer message processing. With the original vehicle, compare commands, trajectory and energy before and after refactoring. Check an alternative vehicle against its own motion and propulsion assumptions. Different acceleration limits can legitimately change both travel time and energy use.

Split a module out of the shared source file only for independent maintenance or reuse. A position probe that needs a separate build is one candidate.

### A9. Preserve physical model composition and feature isolation

[Acoustic FAMA](../../src/inet/linklayer/acousticfama/AcousticFamaInterface.ned) composes a queue, MAC and radio. Preserve the distinct timing, attenuation and reception rules of acoustic, optical and induction models. When the same topology change is needed in [JanusNode](../../src/inet/node/janus/JanusNode.ned) and [JanusPerNode](../../src/inet/node/janusper/JanusPerNode.ned), consider sharing the topology with a selectable compatible radio. Verify that baseline JANUS still builds and runs without the optional packet-error model and that each preset retains its original reception behavior.

## Choosing a NED module or a C++ component

Follow the [INET architecture rules](../../doc/project/rule/architecture.md#ar-org-contracts). Choose a NED module when a role needs independent configuration, replacement, lifecycle, connections or observation in the simulation. Keep internal decisions, encoding and local state in ordinary C++ when the existing module owns their lifetime. For example, a radio has a visible position in the node topology. Calculating a slot candidate needs no separate event or module. Introduce a new contract only for an identified substitution that existing roles cannot support.

## Implementation sequence

C1 and C2 are independent. In both debug and release, all 60 [AIS](../../tests/protocol/ais/) and 20 [DTN](../../tests/protocol/dtn/) test files passed on the baseline and the updated implementation. The comparisons used incremental builds. The results below cover the observed fields, timing and statistics. Random-number consumption and packet bytes were not independently compared.

### C1. AIS — put station parameter reads behind typed accessors

[AisMac](../../src/inet/linklayer/ais/AisMac.cc) and report construction now read station identity (MMSI), navigation status and ship type through [AisReporting](../../src/inet/applications/ais/AisReporting.cc). The accessors preserve the parameter integer range before validation and read on demand because [ship type and navigation status are mutable](../../src/inet/applications/ais/AisReporting.ned#L20). The MAC still depends on the concrete reporting class and subscribes to mobility changes.

- In [group assignment variant 7](../../tests/protocol/ais/M13716AisGroupAssignmentSelectors.test), Charlie changed ship type from 80 to 70 at 90 s. The cargo command at 100 s assigned Bravo and Charlie. Only Bravo was assigned in [control variant 0](../../tests/protocol/ais/group-assignment-selectors.md). All 58 observed assignment flags and frame ticks in variant 7 matched the baseline.
- In the [static report test](../../tests/protocol/ais/M13716AisClassAStaticReport.test), changing only ship type at 380 s produced [three Message 5 reports](../../tests/protocol/ais/class-a-reporting.md) with types 70, 80 and 80 at the same ticks as the baseline. The separate destination-change control still passed.
- Both 121 s `Joint` runs of the [VDES coexistence showcase](../../showcases/vdes/aiscoexistence/omnetpp.ini#L35) matched every baseline CSV field except the run ID. [The observer](../../showcases/vdes/aiscoexistence/VdesAisReception.ned#L19) at `ship[0]` recorded 24 deliveries with shared equipment and 25 with isolated equipment. The CSV cannot establish every internal arbitration decision.

### C2. DTN — count attempted UDP records in the bundle agent

For scheduled routing, [BundleUdpCla::finish()](../../src/inet/applications/dtn/BundleUdpCla.cc#L717) calls the agent's [countUdpAttemptedRecords()](../../src/inet/applications/dtn/BundleProtocolAgent.cc#L490). It counts retained records with `udpAttempted` set, including offline records. Using [getForwardingRecords()](../../src/inet/applications/dtn/BundleProtocolAgent.cc#L415) could hide those records, purge expired bundles or reschedule expiry. [Ordinary UDP routing](../../src/inet/applications/dtn/BundleUdpCla.cc#L369) still checks the attempt marker before declaring a terminal contact failure.

[Scheduled routing](../../tests/protocol/dtn/BundleScheduledRouting.test#L249) passed with 25 successful scenarios and 16 expected configuration errors. Cases 15 and 16 shut down the adapter. [Cases 39 and 40](../../tests/protocol/dtn/bundle-scheduled-routing.md) instead shut down the persistent origin agent at 0.4 s after one submission, leaving the adapter running. The end times bracket [expiry](../../src/inet/applications/dtn/BundleEncoding.cc#L743) by one tick. Debug traces confirmed that the offline [agent finished](../../src/inet/applications/dtn/BundleProtocolAgent.cc#L1312) before the adapter in both cases on both implementations. The following values matched in both build modes.

| Origin statistic | Case 39 at 1.500999999 s | Case 40 at 1.501000001 s |
|---|---:|---:|
| `cla.submissionMarkers` | 1 | 0 |
| `agent.storedRecords` | 1 | 0 |
| `agent.expiredOffline` | 0 | 1 |

### C3. AIS — separate Class B self-organizing interval selection

[AisClassBSoCadence](../../src/inet/linklayer/ais/AisClassBSoCadence.h) computes nominal and effective intervals from speed in knots, congestion and course-change state. At 23 knots without congestion a turn shortens the effective interval from 15 s to 5 s. The nominal interval remains 15 s, which lets the MAC distinguish the turn from a speed change. The MAC still maintains course history, qualifies congestion, applies assignments and schedules transmissions.

The [unit test](../../tests/unit/AisClassBSoCadence_1.test) covers 28 combinations, including unavailable speed and speeds at and immediately above each threshold. The [congestion fixture](../../tests/protocol/ais/class-b-so.md) exercises the MAC through congestion and recovery. All 37 Message 18 transmission ticks and frequencies matched parent `51ec9e7f9b` in debug and release. The unit test and all 60 AIS protocol tests passed in both modes.

### C4. Underwater routing — isolate fixed-pipe VBF suppression

Each pending relay owns a [sender history](../../src/inet/applications/underwaterrouting/VbfForwarderHistory.h). It counts a sender once, tracks the lowest score and decides whether to forward at the original deadline. The forwarder still checks geometry and owns the packet, timer and cancellation accounting. HH-VBF uses the initial sender identity and retains its separate immediate cancellation rule.

The [capacity controls](../../tests/protocol/underwaterrouting/vbf.md) reproduced the parent’s cancellation with one sender slot and transmission with two. The [history unit test](../../tests/unit/VbfForwarderHistory_1.test) and all 13 underwater routing protocol files passed in debug and release. Temporary observers compared 17 fixed-pipe, 10 HH-VBF fixture and 5 runtime-estimate submissions per mode against `e762e8c803`. Sender, raw submission tick and all 67 record bytes matched for each observation.

### C5. DTN — read replication settings through the UDP adapter

[BundleUdpCla](../../src/inet/applications/dtn/BundleUdpCla.cc#L92) reads `sprayCopies` and `blindReplication` on demand. The agent checks compatibility during local initialization, before the adapter loads its runtime flags. Returning the full configured integer lets the agent reject values outside 0–65,535 before conversion. The agent retains credit accounting and the [incoming Previous Node check](../../src/inet/applications/dtn/BundleProtocolAgent.cc#L748).

All 20 DTN protocol tests passed on parent `1d0ca54d8e` and the revised code in debug and release. In each mode the [Spray-and-Wait](../../tests/protocol/dtn/bundle-spray-wait.md) and [blind replication](../../tests/protocol/dtn/bundle-blind-replication.md) fixtures matched all 1,032 agent and adapter scalar records. The five intentional configuration errors produced identical diagnostics.

### C6. VDES — resolve terrestrial data receivers through their connections

[VdeTerMac](../../src/inet/linklayer/vdes/ter/VdeTerMac.cc#L110) follows the lower and upper data inputs to the radios at initialization. Ship and shore layouts must wire these paths to `radioIn[0]` and `radioIn[1]` respectively. The MAC still uses the configured port for transmitter notifications and sensitivity.

In the [broadcast test](../../tests/protocol/vdes/vde-ter-autonomous.md#receiver-wiring), swapping the two data receivers on one ship prevented delivery on parent `518d7b6312`. Both layouts now deliver the segment exactly once to each receiving ship. Across the original broadcast, coverage transition, duplex mapping and duplex transfer runs, all 457 RF transmissions per build mode matched the parent in start and end ticks, transmitter ID, frequency, packet name and bit length. The reordered broadcast reproduced the same 50 transmissions as its control.

### C7. AIS — separate Class A interval selection from anchor history

[AisClassACadence](../../src/inet/linklayer/ais/AisClassACadence.h) selects the base interval from navigation status, speed and the MAC’s anchor-drag qualification. [AisMac](../../src/inet/linklayer/ais/AisMac.cc#L2040) still samples courses, qualifies dragging and applies synchronization, assignment and slowdown rules. The existing high-speed branch above 23 knots retains anchor history. The ordinary underway branch clears it.

The [unit test](../../tests/unit/AisClassACadence_1.test) covers unavailable speed and the boundaries at 3, 14 and 23 knots. In the [anchor and speed tests](../../tests/protocol/ais/class-a-reporting.md#course-changes-and-anchor-drag), all 19 anchor and mooring reports and 282 speed-test reports matched parent `3bd3cdac82` in observed transmission ticks, frequency and message ID in each build mode. The comparison used the same three anchor and mooring scenarios on both revisions.

### C8. Underwater routing — isolate HH-VBF cancellation

[Sender history](../../src/inet/applications/underwaterrouting/VbfForwarderHistory.h) decides whether a duplicate cancels a pending HH-VBF relay. A distinct sender ahead of the listener can suppress it because the test measures distance to the target line, including behind the sender. The [forwarder](../../src/inet/applications/underwaterrouting/UnderwaterForwarder.cc#L780) applies this decision before checking the finite pipe and still owns the timer and cancellation count.

The [unit test](../../tests/unit/VbfForwarderHistory_1.test) covers repeated senders, the inclusive range and redundancy radius, and one millimetre beyond each. All 13 underwater routing tests passed in debug and release. In each mode the 17 VBF, 10 HH-VBF and 5 runtime-estimate submissions matched parent `cba896617a` in sender, raw simulation tick and all 67 bytes.

### C9. DTN — let the agent determine scheduled forwarding eligibility

[BundleProtocolAgent](../../src/inet/applications/dtn/BundleProtocolAgent.cc#L182) returns a scheduled routing snapshot only for an eligible, unexpired bundle with no prior UDP attempt. A temporary store outage suspends scheduling without clearing the adapter’s contact markers. [BundleUdpCla](../../src/inet/applications/dtn/BundleUdpCla.cc#L399) retains contact selection, pacing and peer size checks. The ordinary UDP path can still submit a bundle on a different contact. TCP forwarding is unchanged.

The [scheduled probe](../../tests/protocol/dtn/BundleScheduledTestSupport.h#L245) checks at submission that the agent still holds the bundle and no longer offers it for scheduled forwarding. It also checks the wire bytes, selected contact and forecast times. All 20 DTN protocol tests passed before and after C9 in debug and release. In each mode all 10,650 scalar records from modules named `agent` or `cla` matched.

### C10. VDES — map ASM occupancy by receive path

[AsmMac](../../src/inet/linklayer/vdes/asm/AsmMac.cc#L102) identifies radios through the input gates used for frame delivery. In the [occupancy test](../../tests/protocol/vdes/asm-mitdma.md), exchanging receiver indices on `76077bebe5` hid occupancy on ASM 1 when the ASM 2 radio was off. The announcement, ordinary occupancy and both isolated receiver cases now pass in debug and release.

### C11. AIS — use the connected listening radios

[AisMac](../../src/inet/linklayer/ais/AisMac.cc#L100) follows the A and B input paths for operational stations. Scripted stations follow the radio port outputs so a test can inject a frame at the MAC. On `76077bebe5`, the [region test](../../tests/protocol/ais/shore-control.md) with exchanged indices failed its band check at 4 s. All three region runs and the [direct injection case](../../tests/protocol/ais/AisDecodedBandFallback.test) now pass in debug and release.

### C12. AIS — separate candidate construction from slot selection

[Candidate construction](../../src/inet/linklayer/ais/AisMac.cc#L319) preserves free-slot order and adds reusable slots by priority and distance until there are four candidates or no more qualify. For random access, the MAC passes slot numbers in chronological order to RATDMA without drawing a slot. For immediate selection, it draws from the original candidate order and updates reuse history where applicable.

In each build mode, 85 candidate observations across [RATDMA maintenance](../../tests/protocol/ais/ratdma-candidate-maintenance.md), [mobile reuse](../../tests/protocol/ais/intentional-mobile-slot-reuse.md) and [Class B SO access](../../tests/protocol/ais/binary8-class-b-so-access.md) matched `76077bebe5` in tick, purpose, frequency, window, span, slot priorities and selected slot.

### C13. DTN — ask the agent whether scheduled UDP routing is configured

[TCPCL](../../src/inet/applications/dtn/tcpcl/BundleTcpCla.cc#L156) checks the [agent’s configuration](../../src/inet/applications/dtn/BundleProtocolAgent.cc#L176) without traversing the UDP adapter path or interpreting its parameters. The agent resolves the configured adapter on demand because local initialization can reach TCPCL first.

The [conflict test](../../tests/protocol/dtn/BundleScheduledTcpConflict.test) gets the same incompatibility diagnostic with TCPCL initialized before both other modules and after both. All 20 DTN tests passed in debug and release. The agent and adapter scalar records matched the baseline in each mode.

### C14. VDES — keep terrestrial receive protection in the MAC

[VdeTerMac](../../src/inet/linklayer/vdes/ter/VdeTerMac.cc#L461) combines bulletin and reply protection. The [coordinator](../../src/inet/linklayer/vdes/VdesTransmissionCoordinator.cc#L38) still applies the AIS exception and checks other commitments separately. The existing individual queries remain available to callers.

The [priority, short-data and reply-window tests](../../tests/protocol/vdes/vde-ter-rac.md) passed in both modes. All 34 RF transmissions per mode matched `76077bebe5` in start and end ticks, transmitter ID and path, packet name and bit length.

### C15. VDES — make simultaneous access order explicit

The [coordinator](../../src/inet/linklayer/vdes/VdesTransmissionCoordinator.h#L40) names the scheduling priorities shared by the VDES MACs. [AIS](../../src/inet/linklayer/ais/AisMac.cc#L29) keeps its priorities locally so it can still operate independently. Timer order determines which request runs first. Service rank determines whether an overlapping denial reports a late conflict.

The [scheduling test](../../tests/protocol/vdes/VdesEquipmentScheduling.test) sends synthetic requests in both insertion orders for the terrestrial and satellite bulletin tie. It also checks that terrestrial access precedes satellite service and that an interval can start when its predecessor ends. In the [AIS and ASM fixtures](../../tests/protocol/vdes/ais-asm-coexistence.md), all 25 transmissions matched `a3840b3376` in start and end ticks, transmitter ID, packet name and bit length in each build mode.

### C16. Maritime gateways — share backhaul readiness and static selection

[MarineBearerReadiness](../../src/inet/applications/maritimevde/MarineBearerReadiness.h) maps the service times for one record to the handoff mask and the earliest strictly future opportunity. For example, if UDP is ready now and terrestrial VDE opens in two seconds, adaptive scoring may reject UDP. The gateway can then wake at the terrestrial opening without retrying immediately. Static selection uses the same readiness information. The gateways still check sockets, handle duplicates and commit submissions. The legacy DTN path retains its separate precedence check.

The [unit test](../../tests/unit/MarineBearerReadiness_1.test) covers all 16 masks under four preference combinations. In each build mode, 63 handoff and completion events from the [adaptive](../../tests/protocol/maritime/MarineAdaptiveBackhaul.test) and [unified](../../tests/protocol/maritime/MarineUnifiedGateway.test) fixtures matched `a3840b3376` in tick, bearer, observation identity, ready mask, request ID and result. The seven gateway fixtures producing scalars matched across 45,593 records per mode.

### C17. Maritime gateways — verify direct packet ownership and timing

The [stationary gateway](../../tests/protocol/maritime/vde-ter-gateway.md) uses separate IP hosts and VDES stations. The vessel connects its TER application to its MAC and has no UDP dispatcher. Keep the two existing direct handoffs and their module path parameters. The [fixture](../../tests/protocol/maritime/MarineVdeTerGateway.test) checks packet identity, sender, receiving gate, ownership and simulation time for admitted ingress packets and every validated shore packet. The radio path carries serialized bytes between these handoffs.

All seven scenarios passed in debug and release, including four shore copies after acknowledgment loss. All 3,122 scalar records per mode matched `e8625d57a6`. This step changes test coverage and documentation only.

### C18. DTN — keep UDP adapter lookup in the bundle agent

The [agent](../../src/inet/applications/dtn/BundleProtocolAgent.h#L212) checks whether the requesting UDP adapter is the one named by `udpClaModule`. The [adapter](../../src/inet/applications/dtn/BundleUdpCla.cc#L144) still checks its ingress gate and applies the scheduled routing and Spray-and-Wait rules at startup. Both policies now use the agent’s path resolution, including on restart.

[Scheduled routing case 43](../../tests/protocol/dtn/bundle-scheduled-routing.md) assigns the relay’s adapter to the origin agent. [Spray-and-Wait case 14](../../tests/protocol/dtn/bundle-spray-wait.md) omits the agent’s adapter path. Both fail as expected on `d285188dca` and the revised code. Restoring only the local adapter path allowed both release runs to finish. All 20 DTN tests passed in both modes. Per mode, 47,336 scalar records across the suite and all 23 expected diagnostics from the two fixtures matched the parent.

### C19. Underwater routing — isolate VBF hop eligibility and scoring

[VbfHop](../../src/inet/applications/underwaterrouting/VbfHop.h) checks range and finite pipe membership, then reports relay eligibility, suitability and hop distance. Fixed-pipe VBF measures displacement from the source-to-target line. HH-VBF starts the pipe at the last sender. Both project progress along the last sender’s direction to the target. For example, a listener behind that sender can still be inside the fixed pipe. Its copy can affect suppression even though the listener makes no forward progress.

The [geometry test](../../tests/unit/VbfHop_1.test) covers range and pipe boundaries, sender position, the target’s exclusion from relaying and both scores. All 13 underwater routing tests passed in debug and release. In each mode, 32 submissions and three HH-VBF sink observations matched `8a08deb32d` in raw simulation ticks and all 67 wire bytes. All 27,413 scalar records also matched.

## Follow-up to the review of 9e75d0f5c9

Fix feature isolation first. Preserve existing wire images and public result codes before changing representation. C20–C24 follow C19 and can be verified independently. C25 extends C24's inspection test. These changes cover build configuration, representation, composition and inspection. They introduce no new protocol semantics. C22 adds a protocol fixture and a reviewer guide because the existing integrated fixture cannot establish the smaller configuration.

### C20. visualizer — load maritime OSG without the ranging exchange

An OSG build can exclude the ranging exchange while retaining its headers. The header-presence checks in [MaritimeOsgVisualizer.cc](../../src/inet/visualizer/osg/scene/MaritimeOsgVisualizer.cc) then compile a reference to the missing estimator. A release relink without the exchange and its dependents failed to load with unresolved estimator type information. Have [the owning feature](../../.oppfeatures) define the compiler flag and use it at the include and the signal handler. Reject an unavailable overlay before creating the scene. Check library loading with the feature off and estimator references with it on. This change concerns visualization only.

### C21. maritime — preserve the numeric codes used in packets, configuration and signals

Assign existing values explicitly in UnderwaterForwarder.h, IVdesOwnTransmissionState.h, JanusMac.h, SyntheticRangingEndpoint.h, UnderwaterWaypointController.cc and CooperativePeerApps.cc. Compare every value with the parent declaration order. Check that the four underwater routing codes still occupy byte 1 with values 0 through 3 and the VDES services still map to 0 through 3. No new numeric code or protocol transition is introduced.

### C22. maritimedbr — allow a UDP-only observation gateway

The [adapter](../../src/inet/applications/maritimedbr/MarineDbrObservationAdapter.cc) delivers to MarineObservationGateway over local UDP. The feature graph previously required the DTN gateway and hence VDES and AIS. Move that requirement to ScheduledObservationShowcase in .oppfeatures. Keep the integrated MarineDbrObservationHandoff test with MaritimeDtnGateway enabled.

Add MarineDbrUdpHandoff.test and marine-dbr-udp-handoff.md under tests/protocol/underwaterrouting. Send one five-byte observation over the actual acoustic link and delay UDP service until the record is either eligible or exactly expired. Verify adapter handoff, gateway admission and expiry, and unique sink delivery without the extra features. Document the two paths and the integrated control.

### C23. janus — share the baseline and packet-error node topology

Make [JanusNode](../../src/inet/node/janus/JanusNode.ned) own the common wiring and default PacketQueue. Select the compatible radio through IRadio and retain [JanusPerNode](../../src/inet/node/janusper/JanusPerNode.ned) as the optional preset. Keep all module names, the unlimited FIFO default, antenna mobility and MAC timing. Run JanusIdleAccess and JanusPerReception, and load baseline JANUS with JanusPer excluded. These existing tests exercise both presets.

### C24. acousticfama — expose the FAMA frame and encapsulated protocol to packet tools

Register AcousticFamaProtocolDissector and AcousticFamaProtocolPrinter beside [the existing codec](../../src/inet/linklayer/acousticfama/AcousticFamaFrameCodec.cc). Validate the whole frame before visiting the header, protected identity check, payload and final frame check. Dispatch DATA by EtherType. In [MaritimePacketInspection_1.test](../../tests/unit/MaritimePacketInspection_1.test), compare typed and serialized RTS and protected DATA, check the nested IPv4 unit, verify printed exchange numbers and reject truncated input. The MAC's acceptance and timing rules stay unchanged.

### C25. vdes — inspect satellite frames and local deliveries

Register VdeSatProtocolDissector and VdeSatProtocolPrinter in linklayer/vdes/sat. In VdeSatFrameCodec.cc and its header, keep reception tied to the specified Link ID. Let inspection of an untagged block try the supported modes with full length, type, CRC and padding validation. Preserve the local short-data and segment indications. Extend C24's unit test with tagged and untagged uplinks, conflicting metadata, damaged and marked blocks, printed endpoints and a local delivery. Exercise the existing satellite broadcast fixture.

### Verification of C20–C25

Both debug and release passed 21 distinct test files per mode, counting each fixture once regardless of scenario count or reruns. The selection comprised all eight JANUS protocol fixtures, both ranging and both FAMA protocol fixtures, MarineDbrUdpHandoff, MarineDbrObservationHandoff, HhVbf, M20922VdeSatBroadcast, JanusNode_1, JanusNodeInvalidApplication_1, VbfHop_1, AcousticFamaFrame_1 and MaritimePacketInspection_1.

* **Feature isolation.** A separate release build kept VisualizationOsg, Janus and MaritimeDbrHandoff enabled and disabled SyntheticAcousticRangingExchange, JanusPer, BundleProtocolResearch, Vdes and Ais with their dependents. The library loaded and JanusIdleAccess and MarineDbrUdpHandoff passed. A fake-GUI smoke run accepted the default OSG view and rejected an explicit unavailable overlay. With ranging enabled, [MobileLocalized3d](../../showcases/maritimecapstone/omnetpp.ini) ran to 22 s in both modes with seed set 0. No rendered image was assessed.
* **Numeric assignments.** All 38 assigned values matched their original declaration positions in the seven enums at 9e75d0f5c9. This was a source comparison. No complete wire capture comparison was performed.
* **JANUS topology.** Using the same candidate library in each mode, compare the NED tree from 9e75d0f5c9 with the new tree. Across 40 JanusIdleAccess and seven JanusPerReception scenarios, all 2,135 scalar lines and 9,628 vector declaration and data lines per mode matched exactly. This isolates the NED change from the C++ changes.

### C26. DTN — keep UDP forwarding policy in the bundle agent

Continue C18 by removing direct reads of agent parameters from BundleUdpCla. Use the source and waypoint endpoints already normalized by BundleProtocolAgent. Let the agent check whether its policies support scheduled routing. Use the same deletion rule when the adapter selects a bundle and when the agent releases it. For example, an absent route permits deletion only when the agent enables deletion for that reason. The adapter still checks the record’s eligibility, peers, routes, contact windows and reverse binding at the appropriate stage.

All 20 DTN protocol test files passed on `0f509c02cb` and the candidate in debug and release. Within each mode, 47,336 scalar records, 106,236 vector declaration and data lines, 14,091 Cmdenv event lines, 181 finish notices and 25 error lines matched exactly by file and order. The errors include 23 expected diagnostics from scheduled routing and Spray-and-Wait. This comparison covers the emitted event lines and recorded results, without a separate wire capture.

### C27. Underwater routing — expose observation fields through the INET packet API

Continue C19 and C21 by moving the four algorithm codes and both wire layouts into [UnderwaterRoutingHeader](../../src/inet/applications/underwaterrouting/UnderwaterRoutingHeader.msg) and its [registered serializer](../../src/inet/applications/underwaterrouting/UnderwaterRoutingHeaderSerializer.cc). This applies [AR-PKT-CHUNKS and AR-PKT-DUAL](../../doc/project/rule/architecture.md#ar-pkt-chunks). The UDP overlay retains one header followed by the observation payload. Flooding and DBR use 30 bytes. VBF and HH-VBF replace depth with three signed Cartesian positions for a total of 62 bytes. UnderwaterForwarder still validates the configured algorithm, time, geometry, payload size and MTU before making relay decisions.

The [unit test](../../tests/unit/UnderwaterRoutingHeader_1.test) checks all four codes against independent byte sequences in both directions and checks truncation. All 14 underwater protocol fixtures passed in debug and release on the candidate. Temporary fixture copies logged 113 packet observations at nine fixtures per mode, including local handoffs and repeat receptions. Raw simulation ticks and complete bytes matched `1c12c45df0` in order. All 27,823 scalar records and 41,707 vector declaration and data lines per mode matched. With a 68-byte MTU, flooding accepted zero and ten payload bytes and rejected eleven in both modes. The ten-byte case also passed with radio byte conversion disabled.

### C28. Maritime gateways — keep queue accounting and validated headers together

Continue C16 in [MarineObservationGateway](../../src/inet/applications/maritime/MarineObservationGateway.h). Keep the deque and byte count private. Let derived gateways inspect records and take a selected index. Replace UDP queue rotation with the same indexed selection and removal. Keep deadline ties in arrival order. Update the oldest-first counter at the existing handoff points so a duplicate discard or failed UDP submission does not consume an opportunity. [C++ subclasses](../../doc/src/migration-guide/development/maritime-observation-queue.rst) that accessed the queue directly need to migrate.

Retain each validated header alongside its serialized bytes. Calculate how far the creation time advances for the same source, with zero gain for stale records. The feedback gateway divides this gain by byte length and ranks within priority classes using shore-confirmed times. The unified gateway ranks eligible records by absolute gain relative to local handoffs. A local handoff does not establish bundle admission or shore delivery. The retained header adds memory per queued observation. Capacity limits still count only serialized bytes.

Against `1335a657f0`, all 19 maritime protocol fixtures, five module fixtures and ten [feedback configurations](../../showcases/maritimegateway/feedback.ini) passed in debug and release. The module fixtures covered queue limits, configuration errors, selection, ordering and observation freshness. The selection probe also checks byte capacity and unseen, advancing, equal and stale timestamps. Within each mode the following matched.

* The maritime protocol fixtures produced 67,972 scalar records and 447,256 vector declaration and data lines. Temporary logging in the adaptive and unified fixtures matched 63 handoff and completion events by raw tick, bearer, source, sequence, ready mask, request ID and result. The fixtures cover duplicate handling, unavailable bearers, shutdown and crash.
* The module fixtures produced 248 scalar records and 146 vector declaration and data lines.
* The feedback configurations produced 62 selection log entries, 3,970 scalar records and 2,467 vector declaration and data lines.

### C29. VDES — query station motion independently of AIS report construction

Continue C1 and A6 with [IAisMotionProvider](../../src/inet/linklayer/ais/IAisMotionProvider.h). ASM geographic delivery and terrestrial VDE bulletin selection need a current position. Both MACs query the configured provider at the existing decision points. [VdesVessel](../../src/inet/node/vdes/VdesVessel.ned) defaults both paths to its local AisReporting module and allows each path to be overridden independently. The motion value preserves coordinates in 1/600000 degree, speed in knots, angles in degrees and the existing unavailable values. The name `AisReporting::Motion` remains usable.

The AIS MAC still needs report construction, mutable station fields and change notifications. Its implementation retains that application dependency. Its header only forward declares the reporting class. AisReporting includes the generated AIS message declarations and leaves serialization to the registered serializer.

Fourteen existing fixtures passed on `d7158e6435` and the candidate in debug and release. These cover motion conversion, antenna and imported tracks, Class A and B course changes, anchor dragging, static and group assignment updates, geographic delivery, shared radio access and terrestrial bulletin coverage. Per mode 2,651 scalar records, 574,921 vector declaration and data lines and 239,241 event banners matched by file and order. The event comparison excludes wall-clock progress output.

Two new fixtures exercise alternative providers. [ASM](../../tests/protocol/vdes/AsmMotionProvider.test) accepts a reported boundary position for a physically outside receiver and excludes a receiver with no fix. [Terrestrial VDE](../../tests/protocol/vdes/VdeTerMotionProvider.test) withdraws a stationary ship's position at 5 s. The active bulletin is absent at 5.5 s. Restoring each of the three provider paths individually to local AIS reporting failed the corresponding check in both modes.

The two vessel tracker module fixtures and four satellite PHY fixtures using the reporting header also passed on the candidate. Including the two new fixtures gives 22 distinct passing test files per mode.

### C30. AIS — share the vessel and shore station wiring

[AisStationBase](../../src/inet/node/ais/AisStationBase.ned) declares the common modules and connections once. [AisVessel](../../src/inet/node/ais/AisVessel.ned) keeps its three profiles and selects carrier sensing for Class B CS. [AisShoreStation](../../src/inet/node/ais/AisShoreStation.ned) fixes the MAC profile to shore and pins the mobility type to StationaryMobility. Both keep the original submodule order, two receive paths and single optional application binding. A second simultaneous client would need a service dispatch policy.

[NodeBase](../../src/inet/node/base/NodeBase.ned) makes status and mobility optional and supplies wildcard paths for mobility, clocks and energy. Its [initialization](../../src/inet/node/base/NodeBase.cc) also repositions submodules without gates, including an enabled tracker. These AIS stations require status and mobility, use radio-relative antenna paths and place the tracker in the application layer. The AIS base keeps those constraints without adding optional services or changing the fixed layout.

The [composition probe](../../tests/module/AisStationComposition_1.test) gives shore and a Class B SO vessel the same mobility wildcard. Only the vessel selects LinearMobility. The probe checks the default Class A and Class B CS stations, transmitter ramp-up, optional tracker, report path and both receiver indices. It passed against the NED tree from `3a5c9e6bbb` and the candidate. Temporary variants that relaxed shore mobility, disabled carrier sensing or swapped receiver paths each failed the corresponding check in debug and release.

Fourteen existing fixtures also passed on both trees in both modes. The selection covered invalid shore reservations, socket association, tracking, antenna mobility, three vessel reporting profiles, shore reservations and assignments, group assignment selectors, station restart, Class B CS sensing and Message 8 application delivery and lifecycle. Using the same test executables for the two NED trees, each mode matched on 2,040 scalar records, 94,626 vector declaration and data lines, 218,092 event banners excluding elapsed-time progress and 11 station, delivery and tracking rows.

Temporary logging in the Class A, Class B SO, Class B CS, shore reservation and shore assignment fixtures captured 821 transmitted and 818 received reports per mode. Each observation matched in station, direction, raw event tick, frame start and end ticks, frequency and all AIS message bits. This comparison covers the logical reports before VHF framing.

### C31. AIS and VDES — distinguish shore stations from the shared AIS base

The concrete shore role and the reusable AIS station base have nearly identical names. Use `AisShoreStation` and `VdesShoreStation` for the two concrete nodes. Keep `AisStationBase` for shared wiring. Preserve the AIS base station report message, observation signal, submodule names, station profiles and all gate paths.

The [migration script](../../_scripts/migrate/rename_shore_stations.py) updates explicitly selected files in place. Each NED file moved without content changes before the type rename. The [AIS](../../doc/src/migration-guide/development/ais-shore-station.rst) and [VDES](../../doc/src/migration-guide/development/vdes-shore-station.rst) instructions cover external models. The script changed qualified and short type names, preserved longer identifiers and line endings, and left the already migrated sample untouched on a second pass.

An independent substitution check reproduced all 105 AIS replacements in 50 files and 40 VDES replacements in 22 files. Against `2d8b814414`, 14 AIS, seven VDES and six maritime gateway fixtures passed on both NED trees in debug and release. In each mode 44,983 scalar records and 409,604 vector declaration and data lines matched exactly. The six expected errors matched after normalizing the temporary working directories.

## Acceptance criteria

Use the [project checks](../../doc/project/guide/run-the-gates.md) for each affected feature. Run matching parent and candidate cases in debug and release with identical configurations and seeds. Compare within each build mode.

- **Source inspection.** Confirm that the production changes preserve NED names, parameter paths, defaults, packet formats and lifecycle handling. Check that they add or reorder no random draws, timers or scheduled events. The new test scenarios deliberately introduce parameter changes and shutdown events.
- **Runtime comparison.** Compare affected transmission times in raw simulation ticks, decoded AIS fields, assignment decisions, captured packet bytes where available, DTN finish order and the listed scalars. A tolerance-based assertion alone cannot establish identical timing. Preserve existing per-case expectations and account separately for added cases and changed run totals.
- **Coverage limits.** Identify which properties were inspected, measured or left unverified. Matching packets and times cannot establish identical random-number consumption. Investigate unexplained differences before accepting a refactoring. Handle protocol defects or new capabilities separately under [TR-PLAN-PROTOCOL](../../doc/project/rule/testing.md#tr-plan-protocol).

## Regression checks by subsystem

For later refactorings, select the rows reached by the changed behavior. Compare against the same configuration on the parent. These are proposed checks, with coverage to confirm for each change.

| Subsystem and starting evidence | Compare |
|---|---|
| [AIS](../../tests/protocol/ais/) | Selected slots, reservation migration, channel assignments, report cadence and encoded fields |
| [VDES](../../tests/protocol/vdes/) | Receiver tuning, occupancy, equipment priorities, resource allocations and satellite sharing |
| [JANUS](../../tests/protocol/janus/) | Access timing, reception, wake transitions and decoder energy where enabled |
| [Acoustic PHY](../../tests/protocol/acoustic/) and [FAMA](../../tests/protocol/acousticfama/) | Arrival and decode results, exchange order, reservations and retransmission timing |
| [Underwater routing](../../tests/protocol/underwaterrouting/) | Relay identities, saved positions, [VBF hold ticks](../../tests/protocol/underwaterrouting/Vbf.test#L63) despite the fixture's one-tick tolerance, [HH-VBF cancellation](../../tests/protocol/underwaterrouting/HhVbf.test), [estimate withdrawal](../../tests/protocol/underwaterrouting/RuntimeVbfEstimate.test) and wire bytes |
| [DTN](../../tests/protocol/dtn/) | Admission, retention, expiry, credits, interrupted transfers and confirmations |
| [Gateways](../../showcases/maritimegatewayvde/unified/) | Record and bearer selection, deadlines, handoffs, receipts and terminal accounting |
| [Cooperation](../../showcases/maritimecooperation/) | Commands, trajectories, mission outcomes, power and battery consumption |

## Separate research directions

General network-layer depth-based routing (DBR) or VBF would forward traffic beyond the current observation overlay. Mission command arbitration would decide which controller wins when docking and avoidance issue conflicting commands. Both change simulated behavior and need separate requirements and protocol or scenario tests.

Revisit a station information provider when a second navigation source needs to replace the existing reporting implementation. Consider separating [JANUS wake control](../../src/inet/linklayer/janus/JanusMac.cc#L77) when comparing receiver designs.
