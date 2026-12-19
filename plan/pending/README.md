# INET Maritime — underwater communications development programme

Revision 21 · 2026-12-11 · Implementation underway.

Repository: `mgonzalezlopezudc/inet`, branch `inet-maritime`, reviewed base [`6e6b1a48fca53759d58172ec5a28666baebd36f4`](https://github.com/mgonzalezlopezudc/inet/commit/6e6b1a48fca53759d58172ec5a28666baebd36f4). The local HEAD and upstream-tracking ref matched the pin during the source review. Revision 21 incorporates a fourteenth independent review of the six package plans.

Approval record · 2026-12-11 · Maintainer instruction “Start implementation” following the proposed first batch. Scope is U2-T and U6-C0.

Continuation record · 2026-12-11 · Maintainer instruction “continue” following the completed first batch. Scope is U4-C0 and U6-C1.

Continuation record · 2026-12-11 · Maintainer instruction “proceed” following the U4-C0 and U6-C1 results. Scope is U4-C1 and its dependent U6-C2.

Continuation record · 2026-12-11 · Maintainer instruction “proceed with all the steps in the plans.” Begin independent investigations and implementation where the stated prerequisites are met. The package plans identify the decisions that require evidence and a separate approval before dependent implementation.

Approval record · 2026-12-11 · Maintainer approved the U1-C1 opt-in JANUS estimator, the U3 scoped JSON dependency, the U5-M3 BonnMotion-only repair, and the U4-C3/C3b slotted ALOHA and TDMA design. The subsequent “yes” approves the proposed stationary U6-C3 VDE-TER Message 92 adapter and the U6-C4 single baseline JANUS observation mapping, within their respective handoffs.

Approval record · 2026-12-11 · Maintainer approved the generic U2-C3 table receiver with the paired radio and medium, the U3-C1 pinned BELLHOP ASCII conversion and the U3-C4 Watermark NOF1 relative-delay diagnostic. The same approval covers the single `MobileNodes` `tplx` fingerprint replacement. A separate approval covers one local first reference for the VDE gateway chart in an isolated media checkout.

Approval record · 2026-12-11 · Maintainer approved the U2-C4 opt-in synthetic JANUS baseline PER binding, including the narrowly scoped transmitter factory hook and explicit framing phases. Empirical reception remains gated by matching reference data.

Approval record · 2026-12-11 · Maintainer approved U1-C4 as specified by the [single-repeat sender contract](../../doc/project/evidence/model/janus/scheduling-design.md), including exact-slot expiration and cancellation for a FIFO-head emergency.

Continuation record · 2026-12-11 · Maintainer authorized the U1-C5 closeout for the implemented 2017 baseline, adaptive sensing and single-repeat subset. Cargo and Version 2 remain separate investigations.

## Programme and integration order

The [U7–U16 follow-on programme](maritime-u7-u16.md) lists the ten proposed packages, their dependencies and their individual summaries. Revision 21 incorporates the plan review against `1c42ceef0f`.

| Package | File | Dependencies / integration boundary |
|---|---|---|
| U1 | [JANUS completion](u1-janus.md) | Independent of U2–U6; uses baseline threshold PHY. Independently verify requirement groups; 2017-only extensions may proceed without revised edition. |
| U2 | [Acoustic PHY](u2-acoustic-phy.md) | Independent; shares JANUS PHY configuration with U1; merge after reconciling timing and reception contracts. |
| U3 | [External channels](u3-channel-integration.md) | Offline adapter work independent; synthetic runtime uses existing equivalent-power convention; calibrated variant consumes U2 convention. |
| U4 | [Acoustic networking](u4-acoustic-networking.md) | The U4-C0 runnable composition probe requires the existing direct-path medium and U2-T threshold receiver. U2 calibration is optional. |
| U5 | [Underwater environment](u5-environment.md) | Independent. U3 and U6 consume its coordinate/depth convention when using geographic datasets. |
| U6 | [Maritime integration](u6-maritime-integration.md) | Wired UDP gateway C0/C1 independent; acoustic C2 requires U4-C1; geographic showcase requires U5; the optional VDES adapter requires the existing VDES service independently of U1. The optional JANUS adapter can use a baseline event verified in U6-C0J, and requires verified U1-C3 only for cargo; U3 optional channel variant. |

```mermaid
flowchart LR
    B[inet-maritime pinned base] --> U1[U1 JANUS]
    B --> U2[U2 PHY]
    B --> U5[U5 environment]
    B --> U3[U3 external channels]
    U2 --> T[U2-T threshold receiver]
    T --> P[U4-C0 composition probe]
    P --> U4[U4-C1 acoustic IP interface]
    U2 -. calibrated variant .-> U3
    U2 -. calibrated variant .-> U4
    B --> W[U6-C0/C1 wired gateway]
    W --> U6[U6-C2 acoustic UDP gateway]
    U4 --> U6
    U6 --> S[Charted showcase]
    U5 --> S
    U1 -. optional service adapter .-> U6
    U3 -. optional channel variant .-> U6
```

The first end-to-end milestone has been verified. A sensor sends a UDP observation over the direct-path acoustic link to a buoy, which forwards it over wired UDP to shore. U6-C2 joins the U4-C1 acoustic IP interface and the U6-C1 wired gateway. The [examples](../../examples/maritimegateway/README.md) also demonstrate an independent surface radio hop.

U2 analytical noise and attenuation (C0 → C1 → C2 → C5) are a separate milestone. U1 standards investigation, U3 synthetic schema work and U5 coordinate work can start independently. Reconcile U1 timing and packet changes with U2 on a common integration checkout before finalizing the optional JANUS calibration.

Keep separate topic branches or worktrees (suggested names `inet-maritime-u1` through `inet-maritime-u6`). Coordinate changes to shared baselines and `.oppfeatures` entries with the integration owner. Record the actual parent SHA for each integrated package and re-review affected tests after rebasing. Published history and pushes require separate instruction.

## Release gates and contract ownership

### Execution evidence

| Package | Implementation and evidence | Remaining dependency |
|---|---|---|
| U1 | [Adaptive sensing](../../doc/project/evidence/model/janus/estimator-design.md), [single-repeat sender service](../../tests/protocol/janus/scheduled-service.md) and [2017 subset examples](../../examples/janus/README.md). | [Cargo format and vectors](../../doc/project/evidence/model/janus/cargo-design.md), [2024 edition text](../../doc/project/evidence/model/janus/edition-comparison.md) and independently comparable estimator measurements |
| U2 | [Analytical link budget and noise](../../doc/project/evidence/model/acoustic/results.md), [generic PER receiver](../../doc/project/evidence/model/acoustic/per-receiver.md) and [synthetic JANUS PER binding](../../tests/protocol/janus/per-reception.md) | Independently matched calibration data |
| U3 | [Normalized channel dataset and loader](../../doc/project/evidence/model/acoustic/channel-dataset-v1.md), [fixed-endpoint and frequency-resolved replay](../../doc/project/evidence/model/acoustic/imported-channel-runtime.md), [external-format qualification](../../doc/project/evidence/model/acoustic/external-channel-formats.md) and [Watermark diagnostics](../../doc/project/evidence/model/acoustic/measured-channel-diagnostic.md) | Measured replay needs absolute power and timing evidence. |
| U4 | [CSMA](../../tests/protocol/acoustic/csma.md), [slotted ALOHA](../../tests/protocol/acoustic/slotted-access.md), [TDMA](../../tests/protocol/acoustic/tdma.md), [electrical energy](../../examples/acousticenergy/README.md) and [MAC load comparison](../../showcases/acousticnetwork/README.md) | The planned static access and energy fixtures passed the scoped [integration checks](../../doc/project/evidence/model/acoustic/integration-verification.md). |
| U5 | [Depth-aware track preparation, playback and environment](../../doc/project/evidence/model/acoustic/environment-results.md) | Independent physical vertical-datum evidence for real-data claims |
| U6 | [Charted UDP gateway](../../doc/project/evidence/model/acoustic/gateway-results.md), [VDE-TER forwarding](../../tests/protocol/maritime/vde-ter-gateway.md), [baseline JANUS forwarding](../../tests/protocol/maritime/janus-gateway.md) and [synthetic imported-channel comparison](../../showcases/maritimegatewayimport/README.md) | Matching calibration evidence for the optional PER comparison |

The [integration verification](../../doc/project/evidence/model/acoustic/integration-verification.md) records the scoped build, test and baseline results. Each package still applies its release gates below.

The [external evidence follow-up](../../doc/project/evidence/model/acoustic/maritime-external-evidence-screening.md#follow-up-source-checks)
records the catalogue and data-access checks, candidate survey records and
the measurement fields still needed for qualification.

The dated ANEP-87 listing points to the 2024 version. Its full text and
the class-16/application-0 cargo vectors still need to be sourced.
The Askö field logs are for a published class-66 consensus application.
They report delivery and measurements from decoded packets, which do
not establish matched SNIR and outcomes for every eligible baseline
attempt. The public acoustic channel library normalizes its responses
to unit average squared norm. A measured replay therefore still needs
independent absolute power and timing evidence. The Portuguese SEAMAP
2030 release is a candidate for checking the GEBCO crop. The source
survey and local datum relationship for that window remain unresolved.
[ANEP-87 listing](https://www.intertekinform.com/en-gb/standards/nato-anep-87-ed-a-ver-2-2024-737592_saig_nato_nato_3378714/) ·
[Askö data](https://data.mendeley.com/datasets/8sbvv443wk/1) ·
[Askö experiment report](https://www.research.unipd.it/retrieve/e2ba11af-c6a9-44df-bb07-5617f5f3171c/1-s2.0-S1389128624001774-main.pdf) ·
[Channel library processing](https://arxiv.org/html/2609.03207v1#S3) ·
[SEAMAP 2030 data](https://dados.gov.pt/pt/datasets/seamap-2030-mapeamento-do-mar-portugues)

The approval record above defines the authorized implementation scope. **Ready** means a concrete proposed behavior can be submitted for approval; **investigation** means a probe and a design/evidence revision may be approved; **blocked** means production work awaits the stated decision. A blocked optional release never blocks an independent core release. See the package entries for executed evidence.

| Owner | Authoritative contract | Consumers | Merge gate |
|---|---|---|---|
| U1 | JANUS edition, frame/profile, access and scheduling | U2 JANUS binding when timing or format changes; U6 JANUS cargo adapter | U1 timing/packet changes precede optional U2 binding; re-run baseline and cargo tests |
| U2 | Reference factor, threshold receiver and calibrated PER table | U3 calibrated channel; U4 optional PHY | No implicit conversion of legacy W values; U2 owns PER and calibration evidence |
| U3 | Channel manifest, endpoint mapping and effective-path lookup | U6 optional channel case | Synthetic core independent; geographic datasets consume U5 frame |
| U4 | Acoustic IP interface, MAC and electrical state accounting | U6 UDP gateway | U2-T threshold receiver sufficient; U4 owns MAC queues, not application buffers |
| U5 | Local coordinate frame/datum/trajectory convention | U3 geographic inputs; U6 charted scenario | Same frame ID and explicit transform, no separate depth convention |
| U6 | Application record, gateway queue and adapter service accounting | Showcases | UDP core independent of external calibration and adapters |

Use a single integration owner for `.oppfeatures` and baseline pin reconciliation. Each branch adds only its own feature declarations, tests and uniquely named example/evidence paths; the integration owner checks dependencies and discovery after every merge. Build matrix: base with all new features off; acoustic medium without JANUS; U1 with AIS/VDES off; U2 with JANUS off plus optional JANUS binding; U3 importer with GenericRadio off, then synthetic runtime with GenericRadio enabled and JANUS/VDES off. Check U2 analytical and U3 imported example discovery in both independent on/off combinations. Their NED package roots must be siblings because package exclusions apply recursively. Select the imported JANUS fixture only with the importer and JanusTests enabled; U4 IP with JANUS/VDES/U3 off; U5 playback and offline preparation without Acoustic, with a separate Acoustic-enabled propagation control; U6 UDP with JANUS/VDES off; optional VDES and JANUS adapters independently enabled with required parents. Existing identifiers inspected at pinned HEAD: `Acoustic`, `Janus`, `JanusTests`, `JanusExamples`, `GenericRadio`, `AckingMac`, `CsmaCaMac`, `Mobility`, `Queueing`, `Ipv4`, `Udp`, `Power`, `Vdes`, `VdesTests`, `VdesExamples`. Proposed `AcousticThreshold` requires `Acoustic GenericRadio`; proposed `AcousticNetworking` requires `AcousticThreshold AckingMac CsmaCaMac GenericRadio Mobility Queueing Ipv4 Udp Loopback` for the default StandardHost fixture. Keep existing Acoustic independently buildable without GenericRadio; examples with energy require Power; U5 scripts rely on Mobility for example playback, no Acoustic dependency for offline conversion. Verify exact transitive dependencies, feature-off example discovery and the scoped unit, module and protocol selections below before landing. New names are proposals. If a matrix entry conflicts with an existing dependency, document the concrete cause and revise the plan. No concurrent baseline replacements.

This index and the six linked package files are the working plans under `plan/pending/`. Use the filenames in the programme table and retain stable IDs. Move completed plans according to the project's closeout procedure. Include this index with each package handoff. For each commit list actual files, parent SHA, expected change, precise test filters and reviewer document. A gate that changes public behavior or files requires a material plan revision before the dependent commit. Record the human approval source and scope. Obtain baseline and sealed-path approval separately where required.


### Commit ancestry and package release matrix

IDs are stable; written order is dependency order within each branch, not necessarily numerical. Each optional branch starts at its named core parent, not the preceding optional branch in the document. Investigation gates produce a concrete approved plan revision before production implementation; they are not permission to choose new contracts autonomously.

| Package | Core order | Independent optional work |
|---|---|---|
| U1 | C0E→C1; C0F→C2→C3; C0S→C4; C0P independent edition investigation (C3 only when cargo needed); C5 after selected subset | New edition/profile and wake-up only after verified requirements and approved revision |
| U2 | T→C0→C1→C2→C5 | C0R investigation from T; C3 joins C0R and analytical core, then C4→C4b; C4b empirical gate |
| U3 | C0→C2→C3→C5 | C1 BELLHOP and C4 measured diagnostics from C0, source-format investigations may start at base; runtime replay requires C3 |
| U4 | U2-T→C0→C1→C2→C4→C5 (C4 energy can start from C1) | C0S→C3→C3b from C2 after approved slotted-access handoff |
| U5 | C0 and M2 start from base; M3 only if M2 shows a repair is needed; C1 joins C0 and the mobility gate; C2 after C0; C3 joins C1 and C2, then C4→C5 | C6 real geographic dataset validation from C5; no mandatory runtime terrain model |
| U6 | C0→C1 wired independent; C2 joins C1 and U4-C1; C5 additionally needs U5 | C0V→C3→C6 VDE and C0J→C4→C7 JANUS from C2, with U1-C3 required only for the cargo variant; C8 higher fidelity from C5; if core charted case unavailable, C2 is an independent UDP deliverable |

Protocol-specific changes still owe exact tests and reviewer documents per applicable commit. The U2, U4 and U6 plans record the build, probe and fixture results for executed stages. Do not silently convert a failed reuse probe into a new implementation. U1 normative and U2 empirical claims remain separately gated. Store only current plan versions in the working package; use repository history for any retained historical context, not duplicate version files.

### Cross-package correction contracts

U4 uses a 23 B AckingMac header and a 17 B CSMA header plus 4 B computed FCS. U4 and U6 share the acoustic ARP timing contract, and every configuration using computed CSMA FCS or serializing complete IPv4/UDP frames uses computed IPv4 and UDP checksums. Do not modify shared defaults. U5-M2 probes playback initialization and final hold from the pinned base. U5-M3 is conditional on the probe and repair approval. U3 and U5 normalized times declare `simulationTimeScaleExponent` (initial fixture -9), use exact simulation ticks (offline nearest, ties-to-even; reject collapsed distinct points); U3 manifest time values are decimal strings, CSV times exact decimal text. Accept a different runtime resolution only when every normalized time is representable without further rounding. U5 also preflights the existing BonnMotion double-to-SimTime playback path before launching a prepared track. U2 owns the single numerical validation matrix and fixed reference convention; U3 synthetic data does not require PER. The first U6 UDP milestone uses the U4-proven direct-path fixture and one acoustic link framing profile per decodable domain. The charted U6-C5 case consumes U5's verified Cartesian overlay. U6 adapter branches originate at C2, not the charted C5; stationary adapter showcases need no U5. Each investigation commit delivers evidence and an approved concrete specification before dependent production work; planned tests remain unexecuted.

## Shared execution rules (apply to every plan)

1. Read `AGENTS.md` in the active checkout and applicable nested instructions; inspect `git status --short`, branch, HEAD, configured features and local changes. Preserve unrelated work. Read `doc/project/README.md`, `guide/write-an-implementation-plan.md`, `guide/contribute-a-change.md`, `guide/run-the-gates.md`, `rule/{architecture,quality,testing,pull-request,sealing,release,documentation,planning}.md`, and for standards work `guide/derive-tests-from-a-standard.md`. These repository documents are authoritative. Record any differences from the pin before coding. The draft planning approval process is adopted for these plans as a proposed workflow; the plan request is not implementation approval. Obtain approval for material revisions, baseline replacements and sealed-path edits separately where required.
2. Each enumerated commit is proposed, in dependency order, relative to its immediate proposed parent. Buildable commits include directly related tests, docs and feature declarations. Follow actual commit subject/trailer syntax and classification from the checkout; suggested subjects are semantic descriptions, not an override of commit lint. Do not edit sealed core paths or broaden generic contracts without explicit approval and a failing concrete reuse probe. No drive-by refactoring. New functionality stays optional and no existing default is silently altered.
3. Set up OMNeT++, INET and opp_repl environments as in `doc/project/evidence/model/janus/results.md`. Record toolchain, revision, effective features, test map/pins, working directory, exact commands, modes, seed/run and exit status; retain relevant logs. From repository root, existing commands recorded for the branch include:

   ```sh
   make -j6 MODE=debug
   make -j6 MODE=release
   opp_run_unit_tests --load . -p inet -m debug --no-build -f '(AcousticPathLoss|JanusBaselineFormat|JanusIntervals|JanusContentionProbability)_1\.test$'
   opp_run_module_tests --load . -p inet -m debug --no-build -f '(AcousticMedium(DurationInvalid)?|JanusNode(InvalidApplication)?|JanusMacDestruction)_1\.test$'
   opp_run_protocol_tests --load . -p inet -m debug --no-build -w '^tests/protocol/janus$' --keep-output all
   opp_run_fingerprint_tests --load . -p inet -m release --no-build -w '^examples/janus$' --ingredients tplx --ingredients '~tND'
   opp_run_smoke_tests --load . -p inet -m release --no-build -w '^(examples|showcases)/janus$'
   ```

   These are recorded commands, not newly executed here. Confirm installed CLI and filters, including proposed selectors in each plan, with dry-run/listing before execution. Use `-f` or exact case selector supported by the installed version. Rebuild matching mode before tests. Run directly affected existing cases, new cases, and selected integration tests. Run feature-off and independent-feature builds. Verify disabled examples and showcases are absent from discovery where their feature registration supports it. The module and protocol runners discover .test files by path and apply path filters. For each matrix row record enabled features, exact include/exclude selectors and dry-run counts, and run only cases whose prerequisites are available. Demonstrate exclusion of incompatible tests in the scoped selection. Those files may remain visible in an unfiltered discovery run. Run relevant AIS/VDES controls, especially shared dimensional medium, scheduling, mobility and feature changes. `.oppfeatures` changes may select full suites under R11: report actual selected universe and matching environment, never infer pass from map size. Existing fingerprints/statistical/chart pins stay unchanged unless approved; follow baseline provenance and attribution procedure. Do not claim CI passed if only local tests or selection previews ran.
4. Protocol behavior commits require exact `.test` paths and companion reviewer `.md` tasks in the same commit (`TR-PLAN-PROTOCOL`). Each plan supplies scenarios, state, stimulus, observed path, before/after expectation and selector. Reviewer explains requirement, cause, correction, each case and limits, links stable commit ID, and renders diagrams where useful. Tests drive production components, confirm stimulus before asserting absence, and use deterministic RNG streams and explicit time resolution. Claimed behavior gets a test even if it fails; only the project's narrow expected-failure rules apply. Test categories: unit for math/serialization, module for composition, protocol for interactions, validation for external claims, statistical for distributions, fingerprints for regression. No synthetic fixture is presented as external validation.
5. Every implementation ends with feature dependencies, documentation, release-note classification, evidence and examples as applicable; record unresolved limits. For standards work pin edition/hash/source locator in `evidence/standard`, derive features/checks from normative texts only in `evidence/protocol`, keep model observations in `evidence/model`. Do not redistribute normative texts or datasets without permission. For research models pin publication/dataset revision, units, licence, preprocessing, uncertainty, applicable domain and independent oracle. Distinguish verified, proposed, unsupported. No external network service at simulation runtime by default.
6. Use NED typed parameters, explicit units and replaceable slots where there is an actual alternative. Use existing radio, queue, mobility, packet, energy and dispatcher contracts; avoid new general frameworks, parallel schedulers, global registries or core edits. Keep PHY truth, networking state, instrumentation and visualization separate; only use simulation RNGs, never wall time. Test ownership/destruction and same-time event ordering wherever changed. Do not claim lifecycle support until start/stop/crash/restart is verified. For each commit record actual implementation paths, code-to-test mapping, deviations and limitations. Review under `PLR-GROUNDED`, `PLR-SCOPE`, `PLR-DESIGN`, `PLR-VERIFICATION`, `PR-SERIES-PLAN`, `TR-PLAN-PROTOCOL`, `TR-VALIDATE-EXTERNAL` and `AR-EXT-REUSE`.

## Completed follow-on integration milestones (2026-12-19)

The following cross-package capabilities from `maritime-u7-u16.md` and `maritime-next-five.md` are now implemented, tested, and documented on `inet-maritime` (external-data/standards gates in U1–U6 above remain tracked separately):

| Milestone | Key Implementation & Verification |
|---|---|
| Live 3D position estimates for VBF/HH-VBF (U8 + U14) | `UnderwaterForwarder`, `RuntimePositionAdapter`, `RuntimePositionAdapter_1.test`, `RuntimeVbfEstimate.test` |
| Physically grounded radio energy across hybrid legs (U4 + U12 + U16) | `VdesVessel.ned`, `showcases/maritimegatewayvde/adaptive/energy.ini`, `MaritimeHybridEnergy_1.test` |
| Unified DTN + adaptive/exact-record multi-bearer gateway (U9 + U16) | `MarineBearerSelection.h`, `MarineDtnMultiBearerGateway`, `MarineDtnGateway.test`, `MarineAdaptiveDtn.test` |
| Mobile AUV ranging & dead-reckoning fusion (U13 + U14) | `SyntheticRangingEndpoint`, `RuntimeRangePositionEstimator`, `RuntimeMobileRangePosition_1.test`, `RuntimeMobileAuvRanging_1.test` |
| T-Lohi orthogonal pilot contender detector & FAMA broadcast for U8 (U8 + U10) | `AcousticToneAccessMac`, `AcousticToneObserver`, `AcousticFamaMac`, `TLohiPilotContenderCount.test`, `DbrOverReservationMac.test` |
| TCPCL residence-time expiry (U9) | `BundleProtocolAgent`, `BundleTcpCla`, `BundleTcpResidenceExpiry.test` |
| Multi-satellite LEO VDE-SAT constellation pass handover | `VdeSatMac`, `VdesOsgVisualizer`, `VdeSatConstellationHandover.test`, `showcases/vdes/constellation/` |
| 3D OSG optical cones, DTN custody arcs & HUD color legend | `MaritimeOsgVisualizer`, `VdesOsgVisualizer`, `showcases/maritime-osg-underwater/` |
| Onboarding tutorial, learning map, interactive physics explorer & capstone showcase | `tutorials/maritime/`, `showcases/maritimecapstone/` |

## Sources and review boundaries

Repository paths in plans are relative to the repository root; the pinned checkout is the source of truth. Current code/evidence consulted: `plan/done/janus.md`, `doc/src/users-guide/ch-janus.rst`, `doc/project/evidence/model/janus/{coverage,conformance,results}.md`, `doc/project/evidence/protocol/janus/{standards,checks}.md`, JANUS MAC/transmitter/receiver/application, acoustic medium/path loss, dimensional medium/noise, generic radio and wireless interface, GNSS mobility, geographic coordinate system, VDES vessel composition, energy consumer NED. The package entries distinguish executed checks from proposed acceptance scenarios. Newer normative JANUS text, actual cargo vectors, modem calibration and channel datasets remain evidence gates. Use civilian scientific monitoring examples and synthetic fixtures, not deployment-specific underwater communications predictions.
