# INET Maritime — U7–U16 implementation programme

The [maritime inventory](maritime-inventory.md) links the current models and tests to the original programme below.

**Revision 21 | 11 December 2026 | Status: proposed**

Repository: [`mgonzalezlopezudc/inet`, `inet-maritime`](https://github.com/mgonzalezlopezudc/inet/tree/inet-maritime). Historical review pin [`6c188f9476`](https://github.com/mgonzalezlopezudc/inet/commit/6c188f9476b2d5c58122224dd3d6d5d175d6ba30). Existing U1–U6 remain governed by their own [programme](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/plan/pending/README.md). This package adds ten prospective plans, each with a separate human summary and example/diagram. No GitHub source modifications, commits, builds or new test executions were made. Source/coverage anchors were inspected in the remote repository; resolved core contracts are specified; production API probes and unavailable evidence require C0 qualification. No empirical calibration, full BPv7 conformance or standard compatibility assumed.

## Files

| Package | Agent implementation plan | Human summary | Dependency boundary |
|---|---|---|---|
| U7 | [Acoustic modem profiles and calibration](u7-acoustic-modem-calibration.md) | [Summary](../summaries/u7-acoustic-modem-calibration-summary.md) | U2 core; empirical U2-C4b gate remains. Independent of U8–U16. |
| U8 | [Underwater routing protocols](u8-underwater-routing.md) | [Summary](../summaries/u8-underwater-routing-summary.md) | U4 acoustic interface and U5 depth convention. Native DBR accepts bounded relay depth traces. U7 calibration optional. |
| U9 | [Delay-tolerant networking and BPv7](u9-delay-tolerant-networking.md) | [Summary](../summaries/u9-delay-tolerant-networking-summary.md) | Independent of maritime. Uses existing IPv4/UDP. U16-C4 provides the proposed observation integration. |
| U10 | [Advanced acoustic MAC protocols](u10-advanced-acoustic-mac.md) | [Summary](../summaries/u10-advanced-acoustic-mac-summary.md) | U4 core, U2 threshold; U7 optional. No dependency on routing or DTN. |
| U11 | [Dynamic acoustic channel replay](u11-dynamic-acoustic-channels.md) | [Summary](../summaries/u11-dynamic-acoustic-channels-summary.md) | U3 fixed replay, U5 prepared mobility; U7 only for calibrated extension. |
| U12 | [Underwater optical wireless communications](u12-underwater-optical-phy.md) | [Summary](../summaries/u12-underwater-optical-phy-summary.md) | Independent PHY; U5 orientation/coordinate reuse; U4 for hybrid showcase. |
| U13 | [AUV mobility and civilian survey missions](u13-auv-mobility-missions.md) | [Summary](../summaries/u13-auv-mobility-missions-summary.md) | U5 core; U4 for communication showcase; U9 optional. |
| U14 | [Acoustic ranging and underwater localization](u14-acoustic-ranging-localization.md) | [Summary](../summaries/u14-acoustic-ranging-localization-summary.md) | U5 coordinate convention. A reusable synthetic exchange is available as an optional feature. |
| U15 | [Underwater sensor workloads and information freshness](u15-marine-sensor-applications.md) | [Summary](../summaries/u15-marine-sensor-applications-summary.md) | U6 observation applications; U4 acoustic optional; U9 and U16 later integration. |
| U16 | [Integrated heterogeneous maritime networking](u16-heterogeneous-maritime-networking.md) | [Summary](../summaries/u16-heterogeneous-maritime-networking-summary.md) | U6 UDP and VDE-TER scenarios. U12, U9 and U15 are optional. U8 needs a separate observation adapter. U14 has no runtime consumer here. |

## Recommended integration sequence

```mermaid
flowchart TD
  B[U1-U6 existing foundation] --> U7[U7 modem profiles]
  B --> U8[U8 routing]
  IP[Existing IPv4 and UDP] --> U9[U9 DTN]
  B --> U10[U10 advanced MAC]
  B --> U11[U11 dynamic channels]
  B --> U12[U12 optical]
  B --> U13[U13 civilian survey mobility]
  B --> U14[U14 synthetic localization]
  B --> U15[U15 observation workloads]
  B --> U16[U16 integrated scenarios]
  U7 -. optional calibration .-> U11
  U9 -. optional contact example .-> U13
  U9 -. optional .-> U16
  U12 -. optional .-> U16
  U15 -. optional .-> U16
```

Solid arrows are foundation dependencies, not all-to-all prerequisites. The initial priority is U8 flooding and DBR, U10 Slotted FAMA, U15 workload/freshness, U7 documented timing and synthetic energy and evidence acquisition, and independent U9 wire/store/contact work. U11/U12/U13 can proceed in parallel when their C0 gates close. U14 is limited to synthetic civilian sensor localization. U16 core can proceed independently of all optional modalities using current U6 services. Do not wait for JANUS cargo, newer ANEP-87 text or unavailable empirical data to start unrelated work.

## Cross-package ownership and conflict prevention

| Owner | Contract | Consumers |
|---|---|---|
| U7 | Modem mode identity, timing, power and qualified error profiles | U10, U11 and research examples |
| U8 | Routing packet identity, forwarding policy and duplicate lifetime | U8 traffic fixtures. U15 integration requires a separate application handoff. |
| U9 | Bundle encoding, storage, convergence layer and contact policy | U16 adapter |
| U10 | Acoustic MAC framing/access and local timers | U15 unicast workloads; U8 broadcast overlay is incompatible with initial unicast profile |
| U11 | Trajectory-associated channel dataset and departure snapshots | U13/U16 examples |
| U12 | Optical medium, power and interface | U16 optional bearer |
| U13 | Civilian kinematic mission and movement energy | U11 offline preparation, U9 contacts |
| U14 | Synthetic measurement and estimate validity | Static tank evaluation only. U8 comparison remains an investigation. |
| U15 | Observation semantics, freshness and workload | U16 scenarios |
| U16 | Service selection and end-to-end accounting | Integrated showcases |

Use topic branches/worktrees per package; single integration owner for `.oppfeatures`, shared protocol registry and baseline pins. Re-read current rules and exact local source at start; approve each material design revision. No baseline replacement, sealed change, push or publication is authorized by this document. Keep optional feature dependencies explicit; test core with optional features disabled. C0 is a design/qualification gate, not license to make up missing protocol requirements. New files named in plans are proposed paths. Human summaries are explanatory rather than independent normative specifications. Install `plan/pending/maritime-u7-u16.md` and the ten plans at their archive-relative paths, and individual summaries under `plan/summaries/`. Add a relative link from the existing `plan/pending/README.md` to `maritime-u7-u16.md` only after approval; do not replace the U1–U6 README or repository root README. Distribution README and combined summary are not repository sources.

## Release scope and approval boundaries

| Package | Independently releasable core | Optional / blocked / deferred |
|---|---|---|
| U7 | Documented FSK Rate 0 offline timing descriptor | Fixed-duration radio composition and synthetic energy are available. Empirical PER and hardware power and turnaround require matching evidence. Mode adaptation is deferred. |
| U8 | UDP overlay flooding and DBR | Fixed-pipe VBF, HH-VBF and MANET comparisons are available. DBR can consume precomputed relay depth estimates with explicit validity. Live estimator coupling remains open. |
| U9 | Restricted BP wire/store/paced UDP contact relay | Bounded replication, TCPCLv4, status reports and single-target BPSec profiles are available. Broader protocol coverage requires separate qualification. |
| U10 | Bounded ideal-clock Slotted FAMA profile | Protected-DATA NACK and binary T-Lohi are available. General contender counting requires a different detector. |
| U11 | v2 moving track replay with threshold PHY | Opt-in interpolation, synthetic imported PER and offline motion diagnostics are available. Measured replay and motion-conditioned PER remain evidence-gated. |
| U12 | Analytical LOS optical power and packet interface | Empirical optical reception and hybrid policy optional |
| U13 | Offline civilian tracks and playback | Live mission phases and propulsion accounting are available. External 3D co-simulation and energy-constrained control remain separate. |
| U14 | Synthetic laboratory measurements and result validation | Offline solver, native observation replay and an optional reusable static packet exchange. |
| U15 | Event workload and freshness metrics | Batching, UDP deadline ordering and bounded bulk transfer are available. Each uses its configured application and gateway profile. |
| U16 | Independent UDP and VDE-TER end-to-end scenarios | The opt-in UDP/TER/SAT selector, optical source selection and bounded DTN integration are available. SAT uses configured allocated service and contact windows. |

Every C0 records concrete source paths and effective configurations, independently calculated acceptance conditions and remaining blockers. The core decisions specify the intended core; C0 may reject an infeasible composition but may not silently change the approved design. Record one outcome per gate: qualified (evidence supports proposal), revision required (material change needs approval), blocked (missing evidence/capability), or not applicable (existing implementation already satisfies requirement, with proof). Only qualified or evidenced not applicable permits dependent work under approved scope. Use per-commit reviewer artifacts and parent controls; no code approval follows from plan review alone. U7/U11 combined PER composition and U9/U16 store-admission handoff have explicit gates. Individual summaries are authoritative human explanations; `human-summaries.md` is generated for distribution, not a second maintained repository source. Keep historical pinned evidence URLs; when integrating, resolve current internal links relative to the chosen repository layout.

## Feature isolation and cross-package acceptance matrix

Proposed feature IDs (qualify actual `.oppfeatures` names/transitive dependencies at C0; no new shared feature solely for examples). Each package must build with unrelated features disabled, then full integration; examples/showcases in separate package roots and optional tests gated by effective discovery.

| Feature proposal | Required existing or accepted feature | Must be independently disabled |
|---|---|---|
| U7 offline descriptor | No C++ feature | All radio features |
| U7 runtime timing | Acoustic + GenericRadio (reuse existing feature if feasible) | Power, PER, JANUS |
| U7 energy variant | Runtime timing if used + Power; independent synthetic fixture otherwise | PER, JANUS |
| U7 empirical PER variant | Existing acoustic PER feature + qualified exact timing composition | VDES, AIS |
| UnderwaterForwarding | AcousticNetworking, IPv4, UDP, Mobility | FAMA, VDES, JANUS, DTN |
| BundleProtocolResearch | IPv4, UDP, Loopback, application infrastructure | Acoustic, optical, AIS, VDES, JANUS |
| AcousticReservationMac | AcousticNetworking, GenericRadio, Queueing | UnderwaterForwarding, DTN |
| MobileAcousticReplay | AcousticChannelImport, Mobility, GenericRadio | PER, JANUS, VDES |
| OpticalNetworking | GenericRadio if qualified, Mobility, Queueing, IPv4, UDP | Acoustic, JANUS, AIS, VDES, DTN |
| UnderwaterSurveyExamples | Mobility, existing underwater playback | Acoustic/optical/DTN/Power |
| Survey communication / energy / DTN examples | Separate discovery groups requiring respective accepted U4, Power+C3, U9 | Other unselected variants |
| SyntheticSensorEstimate | Mobility or offline fixture only as qualified | Real acoustic/ranging, VDES |
| MarineSensorWorkloads | `MaritimeObservationGateway` (`Ipv4`, `Udp`) | VDES, JANUS, BPv7, optical, AcousticNetworking, Power |
| U15-C5 comparison | Workloads and `AcousticNetworking` with the buffered U6 gateway | Power except in the energy variant, VDES, DTN |
| Marine UDP examples | `MaritimeObservationGatewayExamples` for the existing acoustic-to-wired path | VDE, DTN, optical |
| Marine UDP selector C2a | `MaritimeObservationGateway` for the application | VDES, DTN, optical |
| Marine VDE examples / selector C2 | `MaritimeVdeGatewayExamples` for the existing example. C2 adds `MaritimeVdeGateway`, which already requires the UDP observation feature and `Vdes`. Include Ethernet and `PhysicalLayerWiredCommon` for the wired fixture. | DTN, optical |
| Marine DTN / optical examples | Separate groups requiring accepted U9 / U12 and applicable U6 path | Other unselected services |

| Contract | Acceptance boundary |
|---|---|
| U7/U10 | Fixed 256-bit timing reference not a general control/data airtime model; use synthetic generic radio until qualified. |
| U7/U11 | Imported propagation and PER medium need a production decision-owner probe. Threshold replay is independent. A synthetic composition does not qualify the existing stationary-AWGN table for motion-conditioned empirical PER. |
| U8/U10 | U8 one-hop broadcast uses U4 ALOHA, not initial unicast-only FAMA. |
| U8/U15 | Existing observation applications use their own UDP payload. A separately approved adapter must carry the intact observation inside the overlay payload and count overlay bytes separately. |
| U9/U16 | U9 owns asynchronous admission result and bundle ID; U16 accounts pending and unresolved crash separately; never final delivery. |
| U11/U13 | Shared U5 frame/time convention and matching track digest. |
| U12/U13 | Fixed or qualified explicit attitude, not assumed BonnMotion orientation. |
| U14/U8 | Synthetic static observation validity only; no operational estimator-to-routing coupling in core. |
| U15/U16 | Item vs batch identity, serialized service cap and sink freshness; no implicit fragmentation. |

## Execution and integration contract


- Use the accepted maritime branch head as each package's implementation parent. Retain the historical source-review revision `6c188f9476b2d5c58122224dd3d6d5d175d6ba30` ([commit](https://github.com/mgonzalezlopezudc/inet/commit/6c188f9476b2d5c58122224dd3d6d5d175d6ba30)); re-read the actual checkout, `AGENTS.md`, applicable rules, `.oppfeatures`, existing test fixtures and relevant U1–U6 closeout evidence. Record actual HEAD, worktree status and toolchain. Do not overwrite local changes. Proposed paths/identifiers below are not claims of existing files. C0 qualifies the resolved design against actual callers and dependencies; unresolved external evidence blocks only dependent steps. Revise and seek maintainer approval when a concrete decision changes. No production work authorized by this draft.
- Follow [planning](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/doc/project/rule/planning.md), [plan procedure](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/doc/project/guide/write-an-implementation-plan.md), [architecture](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/doc/project/rule/architecture.md), [quality](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/doc/project/rule/quality.md), [test rules](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/doc/project/rule/testing.md), [commit rules](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/doc/project/rule/pull-request.md), [documentation](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/doc/project/rule/documentation.md), [release](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/doc/project/rule/release.md) and [sealing](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/doc/project/rule/sealing.md). Draft approval workflow is selected for this programme as a proposed safeguard; the current commit/test rules apply regardless. Maintain stable commit IDs. Keep this plan in `plan/pending/` and move after closeout, not duplicate old versions.
- Model changes are opt-in. Prefer existing contracts, composition, packet chunks, registered protocol dispatch, sockets, lifecycle stages and signal/statistic facilities. No new generic interface without a real substitutable consumer. Preserve packet ownership and immutable chunk semantics; no observation signal as transfer API, no GUI-dependent outcomes. Use explicit units, finite bounds, exact SimTime handling, deterministic RNG streams, bounded state and proper cancellation/deletion. For each commit confirm seal/feature/build and actual affected consumers; avoid unrelated fixes.
- Each numbered entry is a proposed buildable commit, not a phase to squash unrelated decisions into. Record parent SHA, exact changed paths, subject, rationale, classification, `Plan:`/`Change:` trailers as required by project rules, relevant `doc/whatsnew/` entry and feature declarations. If probe shows additional commits needed, revise the plan before implementing. For each protocol behavior commit write the named `.test` and reviewer `.md` together: requirement/source, prior gap, production path, stimulus, expected exchange/state and numerical assertions, before/after result and limits; draw sequence/state diagram when timing matters. For new protocol features create/update evidence catalog and claim coverage, not just tests. Tests listed here are proposed unless identified as existing.
- Verification: qualify actual commands via [run-the-gates](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/doc/project/guide/run-the-gates.md) and matching OMNeT++/INET toolchain. Existing integration report used OMNeT++ 6.5.0, debug and release, native `opp_test` and `opp_run_protocol_tests --load . -p inet --no-build` with matching mode and suite selection; confirm runner flags on local installation. For each entry build debug/release, run named focused unit/module/protocol tests and related parent controls, feature enabled-only and disabled builds as relevant, mechanical audits, examples in Cmdenv, Qtenv if presentation changes; run selected fingerprint/statistical/chart checks per repository mapping. Pin seeds, scenario duration, data hashes, and independent oracle; never download at test time or rerun until green. Baseline replacement and sealed edits require separate permission; no push or publish without authorization. Existing results are evidence, not newly executed here.
- Record test commands, outcomes, raw log/artifact references, feature matrix, source/version/licence and limits in project evidence; no claim of empirical, interoperable or full-standard compliance beyond supported clauses. Every optional gate needs a specific approved design and test plan before code. The maintained scope/approval record, not this draft alone, authorizes work.


## Implementation progress

The [follow-on qualification record](../../doc/project/evidence/model/acoustic/maritime-follow-on-qualification.md)
tracks the next U8–U11 and U13–U15 work. It records the offline channel
diagnostics, optional time interpolation, the Spray and Wait transfer
investigation and the matched workload rerun with Power disabled, along
with the remaining native-model gates.

The maintainer requested implementation of Revision 21 against parent `1c42ceef0f`. This ledger records the worktree increment and its verified scope. The numbered package plans still describe the full programme.

| Package | Implemented and checked in this increment | Evidence and remaining boundary |
|---|---|---|
| U7 | Documented timing descriptor, fixed aggregate radio interval without fabricated wire bits, synthetic electrical profile and seeded threshold sweep | [Qualification](../../doc/project/evidence/model/acoustic/modem-profile-qualification.md) · [Runtime showcase](../../showcases/acousticmodems/README.md). |
| U8 | Acoustic IPv4 UDP flooding, DBR, matched forwarding with configured relay estimate bias, and native time-varying relay depth replay | [Static estimate comparison](../../doc/project/evidence/model/acoustic/underwater-routing-design.md#static-relay-estimate-bias) · [Native replay controls](../../tests/protocol/underwaterrouting/dbr-estimate-replay.md). |
| U9 | Restricted BP wire codec, bounded store, local agent, paced UDP contacts, bounded blind replication and a disconnected-collection showcase | [Coverage](../../doc/project/evidence/model/dtn/coverage.md). The extension table lists the qualified TCPCLv4 and BP profiles and their remaining boundaries. |
| U10 | Private reservation frames, Slotted FAMA exchange and bounded retries, and native verification of T-Lohi's binary ambiguity policy | Coincident, adjacent, and one stronger tone give the same busy result. A masked-only round remains incomplete. [Matched MAC comparison](../../doc/project/evidence/model/acoustic/reservation-comparison.md) · [Native ambiguity controls](../../tests/protocol/acoustic/tone-round-ambiguity.md). |
| U11 | Offline v2 validation, verified track binding, hold-last replay, opt-in interpolation, packaged synthetic PER and offline motion diagnostics | [Synthetic imported PER feature](../../doc/project/evidence/model/acoustic/mobile-channel-design.md#synthetic-imported-per-composition) · [Motion diagnostics](../../doc/project/evidence/model/acoustic/maritime-follow-on-qualification.md#u11-diagnostic-reproduction). |
| U12 | Optical LOS model, packet radio and UDP interface, with mobile and matched-bearer showcases | [Hybrid interface availability and restoration control](../../doc/project/evidence/model/optical/optical-link-design.md#optical-and-acoustic-selection-with-changing-interface-availability). |
| U13 | Survey and current track generation, event-driven mission mobility, scheduled and live propulsion accounting, and survey and collection showcases | [Mission and playback evidence](../../doc/project/evidence/model/acoustic/auv-mission-design.md) · [Live propulsion showcase](../../showcases/underwatermobility/README.md#live-propulsion-accounting). External co-simulation remains separate. |
| U14 | Offline trace, native observation replay, static laboratory estimate, comparison across 32 seeds, and native synthetic packet timing | [Seeded tank comparison](../../doc/project/evidence/model/acoustic/ranging-measurement-design.md#seeded-tank-comparison) · [Packet timing and deadline controls](../../doc/project/evidence/model/acoustic/ranging-measurement-design.md#synthetic-packet-timing-qualification). |
| U15 | Numeric workload, freshness analysis, bounded batching and reporting comparison | [Workload evidence](../../doc/project/evidence/model/acoustic/sensor-workload-design.md) · [Bulk sink restart](../../tests/protocol/maritime/bulk-observation.md#same-instance-restart). |
| U16 | Independent UDP and VDE-TER showcase configurations, UDP admission bounds, an opt-in UDP/TER/SAT selector, dual-interface source selection, DTN handoff and matched workload benchmarks | Both separate same-tick TER shutdown orders are covered by the subsequent repair. A bound app-only crash can recover after the running MAC confirms closure of the old socket. The DTN fixture covers app-only stop and crash accounting. [Composition evidence](../../doc/project/evidence/model/acoustic/heterogeneous-gateway-design.md) · [DTN protocol evidence](../../tests/protocol/maritime/marine-dtn-gateway.md). |

[Reduced-feature verification](../../doc/project/evidence/model/acoustic/maritime-feature-isolation.md) records independent debug and release builds and fixtures for U8, U9, U10 and U12. The U16 [selector fixture](../../tests/protocol/maritime/multi-bearer-gateway.md) covers graceful lifecycle cases and [bounded app crash recovery](../../doc/project/evidence/model/acoustic/heterogeneous-gateway-design.md#bound-application-crash-recovery).

### Extension qualification

| Stage | Checked | Evidence and remaining work |
|---|---|---|
| U8-C3/C4 | Native fixed-pipe VBF and HH-VBF, matched overlay comparisons, and matched typed and raw IPv4 OLSR and AODV acoustic runs with OLSR route withdrawal. | The OLSR wire probe runs in the isolated pinned fork. [OLSR comparison](../../doc/project/evidence/model/acoustic/olsr-comparison.md) · [Showcase](../../showcases/underwaterrouting/README.md) |
| U9-C5/C6 | Native Spray-and-Wait, routable IPN, Bundle Age, Hop Count, Previous Node, whole-data CRC-16 reception, fragmentation with refragmentation and reassembly, TCPCLv4 with pinned HDTN, native mutual TLS 1.3, scoped status reports, single-payload BIB and BCB, and one BIB covering the primary block and payload. | Remaining areas include other deletion reasons, broader retention and duplicate processing, and additional BPSec targets and policy. [Previous Node](../../tests/protocol/dtn/bundle-format.md#previous-node-forwarding-controls) · [Incomplete reassembly expiry](../../tests/protocol/dtn/bundle-reassembly-expiry-reports.md) · [TCPCLv4 qualification](../../doc/project/evidence/model/dtn/tcpclv4-qualification.md#production-session-and-hdtn-interoperation) · [BPSec](../../doc/project/evidence/protocol/bpv7/bpsec-context-qualification.md) |
| U10-C3/C5 and NACK | Production tone port and synchronized binary tone MAC. Opt-in FAMA NACK and bounded retry use the protected DATA prefix for a matching receive grant. | General tone counting needs a different detector. [Tone and FAMA evidence](../../doc/project/evidence/model/acoustic/t-lohi-design.md) |
| U15-C4 | Opt-in UDP deadline ordering and bounded bulk source and sink | Wired UDP reassembles up to 65,536 B. The acoustic UDP/TER showcase reassembles 320 B and checks shore expiry and an unbound port. Reduced-feature debug and release closeout passed. [Closeout evidence](../../doc/project/evidence/model/acoustic/maritime-feature-isolation.md#bulk-and-allocated-sat-closeout) · [Bulk observatory](../../showcases/maritimegatewayvde/README.md#bulk-observatory) |
| U16-C5/C6 | Opt-in allocated-SAT uplink adapter, graceful application, vessel and satellite restart, and UDP/TER/SAT selection | The selector sends at 65 s when the window stays open one additional picosecond and expires the queued record with zero SAT attempts when the window closes at 65 s. [Closeout evidence](../../doc/project/evidence/model/acoustic/maritime-feature-isolation.md#bulk-and-allocated-sat-closeout) · [Selector fixture](../../tests/protocol/maritime/sat-multi-bearer-gateway.md) |

The [external evidence screening](../../doc/project/evidence/model/acoustic/maritime-external-evidence-screening.md)
records the remaining data needed for measured modem switching, empirical
acoustic and optical reception, moving-channel replay and allocated SAT service.

### Subsequent boundary checks

- **U8-C3** implements exact grid admission and a bounded coordinate
  domain for the fixed pipe. [VBF contract](../../doc/project/evidence/model/acoustic/vector-forwarding-qualification.md#exact-admission-boundaries).
- **U9-C5/C6** adds a bounded credit conservation probe and an independent
  TCPCLv4 message-body comparison. Native cleartext interoperation is
  verified with HDTN. An independent Python TCPCL peer verifies mutual
  TLS in both roles, including certificate and session node mismatch.
  [Credit controls](../../doc/project/evidence/model/dtn/bundle-spray-wait.md) · [TCPCL controls](../../doc/project/evidence/model/dtn/tcpclv4-qualification.md#independent-tcpclv4-wire-peer).
- **U10-C3** exercises idealized sampling, off-band rejection, half-duplex
  gaps and indistinguishable coincident arrivals. The current observable
  remains insufficient for general contender counts. [Detector evidence](../../doc/project/evidence/model/acoustic/t-lohi-design.md).
- **U15-C4** exposes a reserved oldest-first service opportunity on the
  base UDP gateway and implements the qualified bounded bulk format.
  [U15 evidence](../../doc/project/evidence/model/acoustic/sensor-workload-design.md).
- **U16** repairs both orders of the separate same-tick TER shutdown.
  A new SAT control shows that sender expiry can follow complete downlink
  receipt. [TER restart](../../doc/project/evidence/model/acoustic/heterogeneous-gateway-design.md#separate-same-tick-ter-shutdown) · [SAT qualification](../../doc/project/evidence/model/acoustic/heterogeneous-gateway-design.md#u16-c5-allocated-satellite-observation).

### Follow-up research

| Area | Qualified result | Boundary for subsequent work |
|---|---|---|
| U9 duplicates and retention | The native store treats a change to the validated Previous Node block alone as a duplicate. The whole-data profile supports Hop Count deletion reason 9, opt-in static UDP deletion reasons 6 and 7, and expiry from an opt-in residence cap with reason 10. | Default routing still waits for the original expiry. Broader duplicate and retention policy, other deletion reasons and the optional return to Previous Node remain separate. [Duplicate and routing evidence](../../doc/project/evidence/protocol/bpv7/duplicate-and-retention-research.md) · [Residence cap controls](../../tests/protocol/dtn/bundle-traffic-pared.md) |
| U9 BPSec waypoint | The opt-in native UDP waypoint advances an unprotected Hop Count and preserves the primary and payload HMACs for destination verification. | The relay uses one fixed upstream tuple, one static next hop and a bounded residence. Mutable BIB targets and broader BPSec policy remain separate. [Evidence](../../doc/project/evidence/protocol/bpv7/bpsec-waypoint-policy.md) |
| U9 TCPCL residence expiry | Production `BundleTcpCla` pins the BPA's exclusive expiry and session instance, cancels remaining segments via `SESS_TERM` on expiry, reports interrupted transfers once, preserves post-`END` final-ACK completion without forwarding reports, and ignores stale old-connection ACKs across restart. | Verified in debug and release across all 7 acceptance cases (including both exact-expiry event orders and restart recovery) alongside existing TCPCL and residence controls. Partial-message transport aborts and TLS-wrapped restarts remain separate. [Fixture report](../../tests/protocol/dtn/bundle-tcp-residence-expiry.md) · [Historical probe](../../doc/project/evidence/protocol/bpv7/tcpcl-residence-expiry.md) |
| U10 contender detection | The native fixture measures synthetic detection limits and routes complex samples through an experimental receiver module. It checks round timing, gain normalization and incomplete rounds before MAC integration. | Production samples, pilot assignment, empirical channel and clock limits, and energy remain open. [Evidence](../../doc/project/evidence/model/acoustic/t-lohi-design.md#distinct-frequency-pilot-experiment) · [Native fixture](../../tests/module/acoustic-pilot-observation.md) |
| U14 synthetic exchange and U8 depth handoff | Native radio exchanges emit typed ranges for the offline solver. It waits for actual delivery and bounds validity by the oldest contributing transmit-end timestamp. In the staggered control, native DBR discards a pending record on withdrawal, refuses records without a valid depth, and forwards after the origin exchange recovers. | This handoff uses a fixed synthetic laboratory geometry and offline replay. [Endpoint evidence](../../doc/project/evidence/model/acoustic/ranging-measurement-design.md#synthetic-endpoint-contract) · [Native depth handoff](../../tests/protocol/underwaterrouting/dbr-estimate-replay.md#native-ranging-solver-handoff) |
| U3, U7, U11 and U12 measured links | Lake Travis archive members supply known symbols and block positions. The WHOI and optical follow-ups distinguish the available measurements from the receiver inputs. | Absolute gain and transmit/receive clock calibration, exact-profile frame outcomes, switching transitions, and optical signal and background measurements remain separate dependencies. [Evidence](../../doc/project/evidence/model/acoustic/measured-link-source-qualification.md) |
| U5 datum and U16 allocated SAT | Public chart contours and an older GEBCO source tile refine the datum provenance. An archived NorSat-2 orbit qualifies geometric visibility for the published uplink interval. | GEBCO source-to-datum uncertainty and actual link allocation and ground delivery still need source records. [Evidence](../../doc/project/evidence/model/acoustic/maritime-datum-and-sat-evidence.md) |

## Review notes

Revisions 5–7 incorporate the review against `1c42ceef0f`. They resolve the VDE expiry and final sink admission contract, departure geometry and track binding, optical interface controls, FAMA deferral and receive windows, socket interface selection, BP pacing and identity lifetime, and the measurement fixtures. Revision 7 also pins DBR cancellation independent of relay eligibility, BP parsing and no-fragmentation behavior, FAMA overhearing, replay bounds, numeric optical limits, and restart and deadline boundary tests. Revision 8 adds exact synthetic PER counts, DBR range and ingress checks, UDP contact ingress and FAMA deferral controls, concrete v2 replay schema names, narrow-cone geometry, runtime energy termination, synthetic result validity, gateway pacing, and observation admission and horizon checks. Revision 9 adds BPv7 payload and CRC cases, unambiguous per-peer contact windows, a FAMA first-attempt age check, BonnMotion tick round-trip qualification, and testable batch admission and flush order. Revision 10 makes the limited-broadcast ingress and jitter rules explicit, adds independent optical and synthetic-estimator fixtures, and aligns batching and queue-expiry accounting with the planned and existing application paths. Revision 11 corrects the moving-channel receive-order fixture, resolves optical showcase and selector ownership, defines the UDP CLA send disposition, and aligns the sensor workload comparison with its numeric inputs. Revision 12 specifies reproducible calibration bins, ties FAMA receive admission to actual transmission events, and defines mission completion and timeout arbitration. Revision 13 rejects empirical interpolation across unqualified bin gaps, specifies BPv7 admission at exact expiry, identifies the limits of trajectory binding checks, and defines freshness capture validity and batch generation accounting. Revision 14 defines the receive-side UDP bundle size limit, the zero-power optical threshold boundary, and empty-cohort freshness metrics. Revision 15 checks the moving-channel arrival and retention horizons separately, keeps replay within the parent radio-lifetime contract, and verifies raw BPv7 forwarding bytes for unrecognized flag bits. Revision 16 specifies the private FAMA frame checksum and address validation, uses the IPv4 forwarding minimum in the routing MTU test, and gives the optical/acoustic source selector a checked byte limit and no-fragmentation fixture. Revision 17 fixes the DBR budget when a duplicate advances a timer, specifies how local UDP refusals affect contact scheduling, defines optical comparison windows, and separates the freshness and deadline fixtures with source-to-sink identity checks. Revision 18 verifies calibration knot coordinates, distinguishes unsupported BPv7 flags from prohibited combinations, separates the IPv4 and MAC size checks in the Slotted FAMA fixture, clarifies departure-time lookup for replay, and bounds the gateway’s UDP fixture. Revision 19 defers the unavailable OLSR comparison, qualifies AODV timers for acoustic links, aligns package dependencies with the actual feature groups, separates bundle age from observation freshness, and checks selector ingress, VDE handoff and final shore delivery independently. Revision 20 checks per-phase reception eligibility, requires track validation before BonnMotion reads the file, specifies survey time rounding and drift endpoints, and evaluates stale laboratory observations during input gaps. Revision 21 specifies the blind replication peer set and diamond test, counts reservation attempts and backoff draws, and defines batch timer precision and shutdown behavior. The plans remain proposed and implementation requires the applicable approvals. The core DBR and Slotted FAMA source mappings and BPv7 subset are now specified. Independently qualified calibration data, remaining research-paper variants, optional TCPCL/BPSec and SAT service remain gated. No clause-by-clause conformance certification or test execution is claimed. IEEE optical compliance, full BPv7 compliance and empirical underwater localization claims are not made. Verify relative paths after relocating documents. All examples are synthetic civilian environmental research scenarios.
