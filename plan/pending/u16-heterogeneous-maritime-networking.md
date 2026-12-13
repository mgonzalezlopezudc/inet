# U16 — Integrated heterogeneous maritime networking

> **Kind:** plan · **Status:** proposed · **Seal:** none · **Owns:** — · **Stands on:** [reviewed repository](https://github.com/mgonzalezlopezudc/inet/tree/6c188f9476b2d5c58122224dd3d6d5d175d6ba30) and existing U1–U6 programme

**Revision:** 21 · 2026-12-11. **Approval:** The maintainer requested implementation of Revision 21. See the [implementation progress](maritime-u7-u16.md#implementation-progress) for qualification and verification status. **Audience:** implementation agents and maintainers. **Human summary:** [summary](../summaries/u16-heterogeneous-maritime-networking-summary.md).

## 1. Objective and current behavior

Compose the existing and new research models into civilian seabed-to-shore network scenarios with explicit application service boundaries, real packet transfers and reproducible end-to-end results.

**Observed repository anchors** (reviewed remote tree and evidence, not newly run tests):

- [src/inet/applications/maritime/MarineObservationGateway.h](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/src/inet/applications/maritime/MarineObservationGateway.h)
- [doc/project/evidence/model/acoustic/vde-gateway-design.md](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/doc/project/evidence/model/acoustic/vde-gateway-design.md)
- [doc/project/evidence/model/acoustic/janus-gateway-design.md](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/doc/project/evidence/model/acoustic/janus-gateway-design.md)
- [doc/project/evidence/model/acoustic/gateway-results.md](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/doc/project/evidence/model/acoustic/gateway-results.md)
- [doc/project/evidence/model/vdes/coverage.md](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/doc/project/evidence/model/vdes/coverage.md)

**Dependencies:** U6 UDP and VDE-TER scenarios. U12, U9 and U15 are optional. U8 needs a separate observation adapter. U14 has no runtime consumer here.

**Scope and non-goals:** Independent core: reusable civilian observation scenarios with existing acoustic UDP and VDE-TER service, alternate surface IP bearer in independent configurations using existing buffering. Optional local selector and optical link, DTN and VDE-SAT service only after independent readiness and standards/service qualification. No single omniscient controller, invented satellite coverage/throughput or generic arbitrary payload through AIS/JANUS. No operational military scenarios.

## 2. Source and compliance contract

[ITU-R M.1371-6 AIS](https://www.itu.int/rec/R-REC-M.1371/en), [ITU-R M.2092 VDES](https://www.itu.int/rec/R-REC-M.2092/en) (pin M.2092-2 against existing VDES evidence; do not silently switch editions), RFC 768/791 carrier stack, [RFC 9171](https://www.rfc-editor.org/rfc/rfc9171) for U9 subset and explicit gaps. JANUS U1 selected edition and U6 event mapping only. AIS is situational-awareness traffic, not a general observation bearer. VDES service success does not prove end application delivery.

Normative obligations and research-policy choices must be identified separately in the C0 report. Where an original source, exact variant, external reference data, wire grammar, or actual component integration remains unqualified, the dependent production step is blocked; do not fill gaps by guessing. Source links are starting points, not proof of conformance.

## 3. Design and ownership

- Keep observation format and gateway queue ownership from U6. `MarineObservationGateway` owns one FIFO and expiration; `MarineVdeTerGateway` uses actual `VdeSocket` completion. VDE-TER initial acknowledged short-data Message 92 profile uses the documented 217 B service payload, 23 B observation header, hence 194 B observation payload; verify actual current service and configuration. Do not reuse this limit for SAT or another Link ID. Keep station ID distinct from record source ID. For UDP, submission is not delivery; for VDES, local completion is not sink delivery. One record has one immutable source/sequence/timestamp, duplication by explicit policy only. Separate radio domains avoid foreign decoding. JANUS adapter maps a specific baseline event, not arbitrary measurement data.
- C0 trace existing gateway adapters and socket callbacks. First use existing host/interface composition and configurable routing/availability; if a single application must select different service APIs, introduce the opt-in application-local owner and concrete adapters specified below, only after proving existing queue and completion contracts. Do not create a universal network manager. Selector sees locally configured windows, local interface state or service result with declared staleness; never queries future radio success or global topology. Initial deterministic policy: ordered service list, select first eligible service for FIFO head with valid size/deadline; if none eligible retain until next local opportunity/expiry. Explicit policy for oversize records, in-flight status, retries and duplicate delivery. No silent loss, truncation or success synthesis. Allow one outstanding VDE request; UDP submission may proceed independently; separate queued/in-flight counts and terminal disposition. Keep existing service variants unchanged by default.
- Optical optional U12: distinct interface and medium; local contact availability; select actual transport route/socket, not sendDirect to remote node. DTN optional U9: explicit ownership handoff into bundle agent, EID mapping and TTL/lifetime consistent with observation age; count accepted bundle separately from delivered record. Do not build a parallel bundle store in gateway. For the satellite investigation, C5 verifies actual `VdeSat` service API, on-air payload/overhead, direction, link and coverage profile, completion callbacks, applicable M.2092-2 annex clauses; use actual available scenario schedule and record assumptions. If no suitable service, do not implement forwarding; use a labeled abstract IP satellite link with independently configured delay/loss instead, separately approved.
- Accounting at every boundary: generated unique records, accepted, queued, in flight, expired/overflow/local failures, submitted/completed and shore unique/duplicate/conflicting; per-interface bytes and airtime, latency and queue wait. Report AoI in the U15-C2 variant. Avoid summing delivery counters across hops. End-of-run residual and right censoring explicit. Use identical input workloads, independent seeds and controls for comparison. No unapproved edits to AIS/VDES/JANUS defaults, sealed paths, fingerprints or baseline repositories.

### Service ownership, dispositions and integration boundaries

Core C1 composes existing UDP and VDE-TER paths as separate configurations before adding selection. `MarineObservationGateway` owns `QueuedRecord`, `serviceTimer`, `expireDueRecords`, `getNextServiceTime`, `submitHead`, UDP callbacks; it is not already a polymorphic multi-service queue. Existing VDE handoff uses `VdeSocket::bind`, `sendShortData`, `sendCompleted`, one outstanding request; VDE completion != shore sink delivery. C0 trace `MarineVdeTerGateway`, ingress/egress and actual queue ownership. For C2 propose a **new opt-in application-local queue owner** only if a single application must select different service APIs; reuse existing observation codec/timing helpers, do not route through a second U6 observation queue. Lower network/protocol queues are allowed and counted separately. Use concrete UDP socket and VDE adapter within this app or narrow adapter callbacks if actual substitution required; no universal manager. Existing gateways unchanged by default. C2a qualify/implement owner with UDP-only path and one FIFO, C2 adds VDE selector; if reusing the existing queue implementation requires extracting shared logic, submit a separate reusable change with old regression proof, not duplicate by default.

Per record: queued -> local submission (UDP terminal at handoff, no delivery proof) OR outstanding (VDE, one request correlated by actual socket/request identity (generation only if transport preserves it)) -> completed success/failure; a previously admitted record rejected before submission -> localDrop. An admission refusal increments admissionRefused and never enters accepted or the conservation equation. Retain immutable source/seq/timestamp and serialized byte size; remove only on accepted submission, expire queued at application deadline per U6 semantics; do not cancel outstanding after handoff or relabel late completion as queued expiry. First release **no retries/fallback after submission**, even on failure/timeout; no duplicate from service ambiguity. Select first locally eligible service from ordered configured list at pacing tick; eligibility bound/size/window/socket-bound status, not predicted receiver success. If none eligible, retain FIFO until next known eligibility/expiry; if no service ever fits, reject at admission; no head skipping. Availability [start,end), expiry at U6 age boundary before new submission, service pace positive, one timer earliest expiry/eligible event, receive before service at same tick; no busy loops. Stop cancels queued work and counts terminal disposition; late outstanding callbacks after restart ignored/count separately only if actual socket/request identity establishes generation; otherwise prevent restart until old socket drained/destroyed with proven no late callback, or block C2 pending a scoped fix. Never infer generation from current local counter alone; close sockets per actual lifecycle contract. Conservation accepted = queued + outstanding + UDPsubmitted + VDEcompletedSuccess + VDEcompletedFailure + queuedExpired + localDrop + stoppedDiscards (count outstanding aborted once, then ignore callback). Separate counters for submission attempts, completion and destination unique delivery, never sum hop deliveries.

Fixture: FIFO payloads 194 B and 195 B; VDE Message 92 selected [Link ID 17 profile](../../tests/protocol/vdes/vde-ter-rac.md) only (217 B service minus 23 B observation header). For the new selector’s UDP egress use IPv4 without options, set `FragmentationReq.dontFragment=true`, and check the serialized observation plus 28 B against the configured path MTU before declaring UDP eligible. Use a 246 B path MTU in this fixture. Both payloads fit (245 and 246 B total). Use two single-record sources with distinct IDs and fixed ASCII payloads. For this selector test use a controlled wired UDP ingress with static addressing. Derive each generation tick from the independently calculated ingress delay so arrivals at the selector are at 1 and 1.5 s. Swap sizes and recalculate those ticks for the reversed FIFO run. Assert the observed ingress times and order before checking selection. Use a 30 s age limit so neither record expires during the service windows. C1 retains the acoustic end-to-end control. Allow at least 196 B at the sources and selector parser, at least 247 B of IPv4 ingress MTU and at least 195 B at the common shore sink. The [existing VDE example](../../examples/maritimegatewayvde/omnetpp.ini#L72) caps the sink at 194 B. Override that cap only in this mixed fixture. Keep VDE service limits unchanged. Check the 195 B record reaches the shore sink once via UDP in the loss-free control. A separate 196 B payload requires 247 B and exceeds both service limits. With just these two bearers configured expect one admission refusal, no queued record and no submission. Windows VDE [2,4), UDP [4,8); first record at 1 goes to VDE at 2 only if bound, second waits for UDP at 4 (UDP may submit while the separate single VDE request remains outstanding; no second VDE request until terminal callback); VDE completion may occur without sink delivery and must not retry. Both closed -> age expiry; no eligible service due to size -> admission refusal. Assert actual VDE request ID, socket submission and independent sink counters, exact service pacing, same-time expiry and callback, late completion and restart. C0 records effective service deadlines, real overhead and actual arrival oracle; no fake success callback as only positive fixture. Optical U12 optional: use actual interface-bound UDP path and local configured contact window; geometry not a global eligibility oracle. DTN U9 optional: adapter transfers once through U9 asynchronous admission request/result; admission is not delivery; application deadline != BP expiry; map remaining application lifetime using the explicit last-valid-millisecond bucket rule and check at sink, no parallel bundle store. C5 SAT remains investigation only; no general 194 B limit or assumed VDE-SAT service. C6 core benchmarks require C1 only; dynamic selector and optional modalities add separate configurations after acceptance.

### Queue/service handoff and independent fixtures

C0 trace `MarineObservationGateway::expireDueRecords`, `getNextServiceTime`, `submitHead`, UDP callbacks and VDE adapter from actual `VdeSocket::sendShortData` to `sendCompleted`. Compare two options: reuse/extract the existing bounded FIFO and timing code if actual ownership can be shared without changing its public behavior; otherwise new concrete app with one FIFO and same helpers, explicitly justify duplication. Do not authorize both implementations. C2a is blocked until C0 records a single choice, source paths and parent regression; no new abstract queue interface without two real consumers. Separate lower protocol queues from application queue. Purge queued records whose application deadline is at or before now before both admission capacity checks and service eligibility. Process receive and completion callbacks before the service timer at a shared tick. Outstanding records are outside the queued capacity. In a one-record queue hold the first record without service until its deadline, then receive a second valid record at that tick. Assert one queued expiry, acceptance of the new record, no overflow, and only the new record eligible for service. Strict FIFO blocking is intentional: enqueue 195 B first and 194 B second, VDE only [2,4), UDP [4,8); neither submits before 4, first UDP at 4, second next pace tick 5 (1 s pace). Reverse order positive fixture: 194 B VDE at 2; 195 B UDP at 4; compare with same offer. If VDE request is still outstanding, UDP can submit but no second VDE. Size alone never skips head. At admission reject permanently unsupported payload; temporarily unavailable retain to expiry. VDE deadline mapping: pass the U6 absolute simulation-time deadline unchanged as the `simtime_t expiry` argument of `VdeSocket::sendShortData()`. The [existing gateway](../../src/inet/applications/maritimevde/MarineVdeTerGateway.cc#L190) uses `SIMTIME_ZERO` only for an absent deadline. Purge expired records before submission. At 2.1 s with deadline 4.6 s, assert expiry 4.6 s in the real service request and exercise a service event after 2.5 s but before 4.6 s. At exactly 4.6 s an unsubmitted record expires without a request. Successful completion is not sink delivery; retain late completion as a service result. The ordinary observation sink validates syntax and rejects future timestamps. It accepts a well-formed older arrival for delivery accounting, and U15 may classify it as late. C4's final DTN adapter has its own exclusive deadline check. Stop accounts outstanding exactly once; C2 must prove actual socket identity/callback lifetime before implementing restart, or gate it; no invented callback generation.

DTN C4 consumes U9-C2 local admission response and U9-C3 contact CLA. Map observation absolute deadline T (ns) to BP creation floor(now ms)+offset. C4 uses asynchronous OMNeT++ delivery with a zero-delay local request path. The adapter computes lifetime using the submission tick and the BPA must allocate creation time in that same simulation tick. Qualify this with the real gate and outcome trace, including a request one ns before a millisecond boundary. A delay-capable path needs a revised deadline handoff so the BPA derives lifetime from its own creation tick. Because BP age uses floored integer ms and strict greater-than lifetime, choose last fully valid millisecond bucket: `lastBucket=floor(T/1ms)-1`; lifetime=lastBucket-floor(now/1ms), reject if negative (zero lifetime supported by restricted U9 profile). This ensures BP eligibility ends at or before T; document early expiration <1 ms and preserve the encoded generation timestamp and configure the same positive, finite `maxRecordAge` at ingress and at the final adapter. This reconstructs the original ns deadline without changing the observation format. Example now=2.1 s, T=4.5 s -> life 2399 ms; age equality at 4.499999999 valid, first expired at 4.5. If T=4.5005, same life, expires 0.5 ms early. Admission response accepted -> terminal DTNadmitted at gateway, not delivery; rejected -> localDrop under no-retry baseline. Preserve same observation identity through bundle ADU; distinct BP identity. Test source accepted but no contact, expired before second contact, valid two-contact sink and duplicates. No fabricated custody.

Optical C3 is a distinct source-side interface policy (locally configured submission opportunities; never peek at remote geometry or global channel). Surface gateway policy remains UDP/VDE; do not combine underwater source and surface selector responsibilities. C3 requires U12 qualified attitude or fixed orientation, power-only receiver and single-sender scenario. U15 batches only if serialized payload fits selected service; VDE 194 B selected profile limit, no gateway fragmentation. In C6 report generated unique records, unique delivered payload bytes over the whole interval, residual queued/outstanding/submitted-not-observed; never count unseen submission as confirmed failure. U8 broadcast is evaluated on U4, not U10 unicast FAMA.

C4 ownership: U9 asynchronous typed request/result is the selected interface. Gateway removes head on request handoff, retains only request ID, byte size and record metadata as `DTNpending` (one pending admission per gateway); U9 owns transferred ADU. On accepted result count DTNadmitted once; rejection counts localDrop once. On graceful stop stop admission and drain pending result before closing; on crash count unresolved handoff as DTNunknown, never retry or assert rejection. Late callback must not change terminal counts; qualify U9 request/result identity and destruction before C4. Extend conservation: accepted = queued + VDEoutstanding + DTNpending + UDPsubmitted + VDEcompletedSuccess + VDEcompletedFailure + DTNadmitted + DTNunknown + queuedExpired + localDrop + stoppedDiscards. Base C2 sets DTN terms to zero. Queue record/byte caps cover queued records only; outstanding VDE and DTN each separately capped at one record with admission byte bound, retained metadata separately bounded; report combined residual. C4 applies the same global service pace to UDP, VDE and DTN handoffs. DTN pending makes only DTN ineligible. Keep the real request and BPA creation path at the same tick. In a separate module control, defer result delivery past the next pacing tick and verify the next FIFO record can submit via UDP at that tick, then resolve the original pending request exactly once. Cover terminal acceptance, rejection and unknown, same-time expiry and result, and no retry. If now and deadline fall in the same millisecond bucket, DTN is ineligible for that record even with positive remaining nanoseconds (e.g. now=2.1001 s, T=2.1009 s). The selector may still use another eligible service. Without one, the record remains queued until the next opportunity or application expiry. C4 adds an opt-in acceptance check at the final bundle-to-observation sink adapter. Before passing the ADU to the existing observation sink, reconstruct the original exclusive deadline from its creation timestamp and the same `maxRecordAge` as ingress. C4 requires this positive, finite age limit and a representable sum with the record creation time. Reject locally at now >= deadline and count the event as expired at destination, before updating unique-delivery or freshness counters. The existing UDP and VDE sinks retain their behavior. Test direct adapter handoffs at T-1 ns and T on distinct identities to isolate the application boundary from the BP expiry control.

### Intended scenario

A coastal ocean observatory collects salinity and temperature records acoustically at a buoy. When the buoy has a local IP connection, it forwards via UDP; another configuration uses the acknowledged VDE-TER short-data service. If neither is available, a bounded queue holds records until a service opportunity or expiry. The shore sink, not the gateway, counts delivery.

```mermaid
flowchart LR
  S[Seabed sensors] -->|Acoustic UDP| B[Buoy observation queue]
  B --> L[Local service selection]
  L -->|IP bearer| H[Shore sink]
  L -->|VDE-TER service| H
  L -. optional DTN .-> C[Mobile relay]
  C -. later contact .-> H
  S -. optional optical .-> B
```

## Execution contract

Apply the [programme execution and integration contract](maritime-u7-u16.md#execution-and-integration-contract) to every commit, including approval, ownership, independent verification, feature isolation and repository rules. Package-specific gates below take precedence over generic examples. Proposed file paths and selectors must be confirmed at the actual checkout; no implementation approval is implied.

## 4. Commit series and verification

### U16-C0 — `plan: qualify maritime service composition and selection contracts`

**Depends on:** none. **Change / ownership:** Trace U6 UDP and VDE adapter production paths and existing service timing; write `doc/project/evidence/model/acoustic/heterogeneous-gateway-design.md` with size bounds, ownership, callbacks, selector timing and accounting.

**Verification and expected result:** Two end-to-end actual paths deliver same record independently; wrong/oversized payload refused; VDE completion and sink delivery independently observed.

**Review artifact and scope:** Investigation only.

### U16-C1 — `maritime: add reusable civilian multi-bearer scenario`

**Depends on:** C0 basic composition approval. **Change / ownership:** Compose existing acoustic source, buoy and alternative wired/radio IP plus VDE-TER surface path using existing apps; separate configurations before dynamic selection.

**Verification and expected result:** Extend gateway showcase; verify unique IDs, byte sizes, actual on-air transfer, delivery and queue residuals; legacy MarineVdeTerGateway.test and MarineUdpGateway.test.

**Review artifact and scope:** No protocol change if pure composition.

### U16-C2a — `maritime: add opt-in single-owner UDP observation service`

**Depends on:** C1 and C0 queue/ownership approval. **Change / ownership:** Implement proposed opt-in owner with UDP-only adapter, one FIFO and existing timing/codec helpers; test `tests/module/MarineMultiBearerQueue_1.test` exact capacity, pacing, expiry and lifecycle; if wire or protocol behavior changes add `tests/protocol/maritime/MarineMultiBearerUdp.test` and `multi-bearer-udp.md` in same commit. Compare legacy UDP path output and counters. No VDE callback or selection yet; C2 adds the new service.

### U16-C2 — `maritime: select locally available observation forwarding service`

**Depends on:** C2a; C0 selection approval. **Change / ownership:** Add VDE selector atop C2a opt-in owner; define ordered service eligibility and one terminal disposition, callbacks and expiry.

**Verification and expected result:** `tests/protocol/maritime/MarineMultiBearerGateway.test`: path A unavailable then B available; both unavailable until expiry; exact size boundary 194/195 B for selected VDE profile; completion without sink delivery; late callback, stop/restart, no double send.

**Review artifact and scope:** Write `multi-bearer-gateway.md` with service state diagram, scenario contract and protocol limitations.

Add reversed FIFO fixture 195 then 194 B and 1 s pace, verify head blocking at 2, sends 4 and 5, distinct completion vs delivery and exact outstanding accounting. Assert the absolute-expiry request above and compare its path with the existing gateway; an unsupported record refused at admission changes neither accepted nor localDrop. In a separate loss control let the base station receive a valid record, then drop its UDP forwarding datagram before shore. Verify one [TER handoff](../../src/inet/applications/maritimevde/MarineVdeTerReceiver.cc#L72), zero final deliveries and no retry. Only the designated shore `MarineObservationSink` can supply final receipt events, even though both modules emit `packetReceived`. Actual socket lifecycle probe gates restart; test same request ID reused only if provenance distinguishes old callback.

#### C2 follow-up — recover a bound TER session after an app-only crash

The selector owns cleanup and restart eligibility. An explicit crash of
the bound application aborts the outstanding request once and sends a
TER close through the old socket. The running MAC must confirm successful
closure for that socket before startup can bind a replacement. Old
request outcomes do not alter terminal accounting. A missing
confirmation, a crash while binding, a stop timeout and a crash
operation targeting the MAC as well as the app leave restart guarded.

The [selector protocol fixture](../../tests/protocol/maritime/multi-bearer-gateway.md)
checks recovery and shore delivery after confirmation, plus four
startup refusal cases and late outcomes from the old socket.

### U16-C3 — `maritime: integrate optical observation transfer`

**Depends on:** C0 source-interface qualification, accepted U12-C2, and existing U4 acoustic UDP. **Change / ownership:** Add opt-in per-record choice at the dual-interface observation source. In each configured half-open optical window choose optical if the configured interface is operational and the record fits its effective IPv4 MTU. Otherwise choose acoustic when that interface is operational and the record fits. This IPv4 UDP profile has no IPv4 options. Compare the checked total of 20 B IPv4, 8 B UDP, 23 B observation header and the observation payload against the MTU. Set `FragmentationReq.dontFragment=true` on the selected datagram. If neither is eligible, record one source-side refusal. This source policy does not queue for a future opportunity. Resolve explicit interface and destination addresses for each bearer and bind the actual egress using the qualified UDP/IP path. Carry the original record identity and timestamp. One source submission per record, with no second send when an eligible optical link later fails to deliver. Reuse the static U12-C4 topology if available.

**Verification and expected result:** Add `MarineMultiBearerOptical.test` with optical window [2,4) s. Exercise an aligned send at 2 s on optical only, sends just before 2 s and at 4 s on acoustic only, and an in-window misaligned send that produces zero sink deliveries and no acoustic retry. In a separate in-window control use an 80 B optical MTU and an acoustic MTU of at least 81 B. Verify 29 B of observation payload uses optical, and 30 B uses acoustic with no emitted fragments. Prove the actual per-interface egress and sink observation identity with the surface selector disabled. Record realized bytes and link overhead per bearer.

**Review artifact and scope:** Write `multi-bearer-optical.md`; distinguish service availability input from physical success.

### U16-C4 — `maritime: integrate delay-tolerant observation delivery`

**Depends on:** C2 and accepted U9-C2 and U9-C3. **Change / ownership:** Add adapter into actual bundle agent; preserve record identity and lifetime, map destination EID, use existing CLA; no fabricated custody.

**Verification and expected result:** `MarineDtnGateway.test`: two disconnected contacts, expired record, duplicate bundle delivery, bundle accepted but not delivered, exact accounting.

**Review artifact and scope:** Write `marine-dtn-gateway.md`; explicitly state BP subset and supported service.

Requires U9-C2 admission API and C3 CLA accepted, not mere encoding. Use 2.1 s/4.5 s and 4.5005 s deadline conversion above, test exact bucket boundary, same-tick BPA creation from the real local path, rejected capacity and admitted-but-undelivered. Use the extended conservation invariant above and test pending admission, rejection, stop and crash.

### U16-C5 — `plan: qualify VDE satellite observation service`

**Depends on:** C0; existing VDES SAT model. **Change / ownership:** Read actual service API, standards clauses, existing SAT verification and scenario parameters; separate commit plan for any missing required behavior.

**Verification and expected result:** Independent payload/airtime/coverage controls, actual callback trace, loss vs completion, supported directions. No implementation if unsupported.

**Review artifact and scope:** Qualification covers the configured allocated
SAT service, fixed ground-path model and opt-in observation integration.

**Executed evidence:** An allocated segment carried a complete 34 B observation
in both directions. The 93 s uplink expiry control completed with expiration
and no socket receipt. The opt-in SAT-to-shore adapter now also checks
visibility loss, the unbound-port control, exact final expiry and
graceful restart of the sender application, vessel and satellite. The
approved opt-in selector adds allocated SAT behind the existing UDP/TER
policy. It uses explicit local contact windows, the original observation
deadline and one outstanding SAT request. A terminal SAT outcome never
requeues a record. The selector suppresses a replay under that record's
live identity even if a terrestrial window subsequently opens.
[Route qualification](../../tests/protocol/maritime/sat-shore-observation.md).
[Selector qualification](../../tests/protocol/maritime/sat-multi-bearer-gateway.md).
[Satellite qualification](../../doc/project/evidence/model/acoustic/heterogeneous-gateway-design.md#u16-c5-allocated-satellite-observation).
The published profile passed reduced-feature debug and release closeout,
including the existing terrestrial chart reference.
Paired selector runs also verify service at the exact 65 s pacing
tick. Closing the SAT window at that tick causes queue expiry.
Closing it 1 ps later allows SAT submission and shore delivery.
[Contact-boundary controls](../../tests/protocol/maritime/sat-multi-bearer-gateway.md).
[Release evidence](../../doc/project/evidence/model/acoustic/maritime-feature-isolation.md#bulk-and-allocated-sat-closeout).

### U16-C6 — `maritime: publish integrated civilian sensor-network benchmarks`

**Depends on:** C1; C2/C3/C4 and qualified SAT optional. **Change / ownership:** Add reusable configurations for aquaculture, ocean observatory and offshore environmental survey. Use the existing finite observation source by default. Trace workloads require U15-C1. Deadline and AoI metrics require the accepted U15-C2 analyzer and complete capture for the relevant metric. Keep scenario dependencies explicit and isolated.

**Verification and expected result:** Matched runs with independent scalar/vector accounting, goodput, delay, runtime, memory and event count. Report energy only with enabled electrical consumers and name the components measured. Run the core without U15 and Power. In a separate U15-C2 run report matured deadline counts and AoI coverage. Verify the feature matrix and run the applicable chart and fingerprint checks under repository rules.

**Review artifact and scope:** No new protocol; documentation and validation.

**Executed evidence:** Three matched wired and TER workload pairs and the
unbound-shore control reproduced their freshness reports with full debug,
full release and Power-disabled debug builds. [Benchmark and freshness evidence](../../doc/project/evidence/model/acoustic/heterogeneous-gateway-design.md#matched-workload-benchmarks).

## 5. Acceptance and closeout

At least two actual surface bearer alternatives carry the same civilian observation format end to end. If optional C2 is accepted, a local selector makes reproducible decisions without omniscience; queue/in-flight/delivery accounting reconciles. C1 alone closes the independent composition core. Optional modalities are enabled only with verified dependency and explicit scope.

**Coverage limits / blockers:** The selected SAT service uses configured local contacts and a fixed ground feed. Actual satellite availability, JANUS cargo and edition updates, and empirical PHY require independent evidence.

Before approval, review each commit against the design review map and PLR-GROUNDED/SCOPE/DESIGN/VERIFICATION. C0 results must be incorporated into this plan, not held only in chat. Mark core/optional gates completed, blocked or deferred; link actual test and source evidence. Do not declare the entire package complete merely because one scenario runs.
