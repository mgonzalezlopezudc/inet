# U8 — Underwater routing protocols

> **Kind:** plan · **Status:** proposed · **Seal:** none · **Owns:** — · **Stands on:** [reviewed repository](https://github.com/mgonzalezlopezudc/inet/tree/6c188f9476b2d5c58122224dd3d6d5d175d6ba30) and existing U1–U6 programme

**Revision:** 21 · 2026-12-11. **Approval:** The maintainer requested implementation of Revision 21. See the [implementation progress](maritime-u7-u16.md#implementation-progress) for qualification and verification status. **Audience:** implementation agents and maintainers. **Human summary:** [summary](../summaries/u8-underwater-routing-summary.md).

## 1. Objective and current behavior

Enable civilian underwater sensor data collection over a shared acoustic channel using reproducible flooding and depth/geographic forwarding; do not require a separate IP stack.

**Observed repository anchors** (reviewed remote tree and evidence, not newly run tests):

- [examples/acousticnetwork/README.md](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/examples/acousticnetwork/README.md)
- [src/inet/linklayer/acoustic/AcousticInterface.ned](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/src/inet/linklayer/acoustic/AcousticInterface.ned)
- [doc/project/evidence/model/acoustic/networking-design.md](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/doc/project/evidence/model/acoustic/networking-design.md)
- [doc/project/evidence/model/acoustic/environment-coordinates.md](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/doc/project/evidence/model/acoustic/environment-coordinates.md)

**Dependencies:** U4 acoustic interface and U5 depth convention. U7 calibration is optional. The static estimate comparison uses configured constant values.

**Scope and non-goals:** Core: shared-medium forwarding baseline, duplicate suppression, DBR with an explicitly selected paper variant. Optional VBF after independent variant approval; HH-VBF deferred. Defer HydroCast/FBR/GUWMANET until independently justified source and experiment need; no guessed protocol fields. Use civilian environmental sensor scenarios only. No claims of IP MANET RFC compliance for opportunistic broadcast forwarding.

## 2. Source and compliance contract

[Yan, Shi and Cui, DBR (2008)](https://dl.ifip.org/db/conf/networking/networking2008/YanSC08.pdf); [Xie et al., Efficient Vector-Based Forwarding (2010)](https://doi.org/10.1155/2010/195910); [RFC 3561 AODV](https://www.rfc-editor.org/rfc/rfc3561) for the optional INET comparison. [RFC 3626 OLSR](https://www.rfc-editor.org/rfc/rfc3626) is background only. This checkout has no OLSR module or feature. Defer that comparison until an implementation is separately qualified. DBR/VBF are research algorithms, not interoperable wire standards. Obtain original VBF/HH-VBF, HydroCast and FBR papers before separately approving those variants.

Normative obligations and research-policy choices must be identified separately in the C0 report. Where an original source, exact variant, external reference data, wire grammar, or actual component integration remains unqualified, the dependent production step is blocked; do not fill gaps by guessing. Source links are starting points, not proof of conformance.

## 3. Design and ownership

- C0 trace existing UDP socket, `PacketProtocolTag`, dispatcher and interface registration, multicast/broadcast delivery and actual `AckingMac` serialization. Select the explicitly labelled UDP broadcast overlay (`IApp`, `UdpSocket`, one-hop TTL, real socket reception) specified below. Never call a remote forwarder or inspect future channel state. Qualify after a two-hop production probe; all later path names are proposals until confirmed. Reuse INET address and packet primitives. No global peer registry.
- Local packet identity = origin ID plus nonwrapping source sequence; mandatory hop budget, creation time, last-hop depth, immutable payload, serialized size. Use a private research header and dedicated configured UDP port; no native protocol discriminator in this series. Use actual broadcast airtime including overhead. Each receiver owns pending forwards and bounded duplicate history; cap and retention must cover declared workload or report evictions. Forwarded packet retains origin/sequence; update last-hop data only when actually forwarding. Sink unique delivery distinct from duplicates. Define maximum hops and expiry to bound loops; these are model policies, identify paper differences.
- In flooding, the first accepted relay copy schedules at receive completion plus one uniform integer-nanosecond draw in [0,J], where J is the configured nonnegative, representable integer-nanosecond jitter limit. Check overflow when adding jitter to the reception tick. Use a configured module RNG stream. J=0 schedules at the receive tick without drawing. Refused copies, pending duplicates and sink-only deliveries consume no draw. Sinks consume without forwarding unless explicitly configured as relays. Stop cancels pending timers and frees owned chunks. For DBR, take positive-down depth from configured local estimate; progress = previous depth minus local depth. Use the fixed paper-derived variant specified below, qualified by C0. Do not replace paper rule with generic duplicate suppression: a less-progress copy must not incorrectly cancel a better relay if the chosen variant requires otherwise. Candidate suppression is based on actual received duplicates and their encoded last-hop information. Use a single earliest-deadline timer where practical. Define equal-time delivery-before-forward priority and test exact boundary.
- VBF requires a source-to-sink vector, local estimated position and previous-forwarder geometry; record how these are obtained and encoded. Calculate point-to-line/segment distance as defined by selected paper (not arbitrary pipe geometry). Reject degenerate vector; document numeric tolerance. HH-VBF is deferred. Use configured static reference positions; synthetic-estimate comparison requires separate scope approval. Do not implement void recovery by querying global topology.

### Forwarding profile and independent oracle

Choose a **one-hop IPv4 UDP broadcast overlay** for the first release, not a native network-layer routing protocol. An IApp binds a `UdpSocket` to the configured UDP port and enables broadcast reception with `setBroadcast(true)`. For each send, resolve the configured acoustic interface in `InterfaceTable`, put its identifier in `InterfaceReq`, set TTL 1 and send to the IPv4 limited-broadcast address `255.255.255.255`. Each relay creates a new UDP datagram after local application delivery. This preserves the local scope of limited broadcast in [RFC 1122 §3.2.1.3](https://www.rfc-editor.org/rfc/rfc1122.html#page-30). Before decoding, require `InterfaceInd` for the selected acoustic interface and `L3AddressInd` with that limited-broadcast destination. IPv4's [local broadcast path](../../src/inet/networklayer/ipv4/Ipv4.cc#L687) uses the explicit interface; omitting it can fan out to other interfaces. Use U4 `AcousticInterface` with no ACK and homogeneous AckingMac framing. C0 checks the gate, tags, self reception, dispatcher and effective MTU in a real shared-medium three-node relay. For the no-options IPv4 profile, cap ADU bytes at min(configured ADU cap, 65507-30, effective acoustic IPv4 MTU-58). Require at least the 68-byte IPv4 forwarding minimum for this no-fragmentation interface profile ([RFC 791](https://www.rfc-editor.org/rfc/rfc791.html#page-25)). Apply the same checked limit at source and relay admission, and set `FragmentationReq.dontFragment=true` on each submission. With effective MTU 68 B and a configured ADU cap above 10 B, verify a 10 B ADU is accepted and an 11 B ADU is refused, with no emitted fragments. Give the middle node a second IP interface and verify no overlay departure there and no admission of an otherwise valid broadcast arriving there. Then send a well-formed unicast copy on the correct acoustic interface before the broadcast with the same identity and verify that only the broadcast enters forwarding state. If this path fails, stop and approve a revised design; do not quietly switch layers. Source and relay share one local forwarding engine; no remote calls. Native IP routing is deferred; VBF is optional within the same overlay only after source qualification. Proposed private payload, network byte order: version u8=1, algorithm u8 (0 flooding/1 DBR), remaining hop budget u16, origin u32, sequence u64, generation tick u64 (ns), previous depth mm u32, application length u16, followed by exactly that many bytes (30-byte header). Decode the whole datagram and require the algorithm to match the local configuration before delivery, duplicate lookup or cancellation. C1 supports flooding only. Reject invalid version, reserved values, bad lengths and expired inputs and enforce zero hop budget at the forward scheduling step after the DBR duplicate cancellation decision, do not allocate from untrusted sizes. Fixed nonzero unique origin, monotonic sequence preserved across stop or crash of the same application instance; initial boot zero, wrap fails. Reusing an origin with a replacement instance inside the same simulation is unsupported. Initial budget counts relay transmissions per path, not the source transmission. Source transmits unchanged; a relay accepts only budget >0 and sends budget-1; a sink may accept zero. Budget zero permits direct source delivery only; 1 permits one relay, 2 permits two. Flooding can use more total transmissions across branches; no global copy budget claim. Use bounded pending and forwarded-history records; reject a new pending record when full (do not evict pending). Use insertion order for bounded history; a duplicate does not refresh it. Insert at source submission and relay submission, evict the oldest insertion on full, and count evictions. This is a deliberate variant of the paper's least-recently-accessed Q2 replacement. Keep own-origin suppression for all own sequence IDs independent of bounded history. No delivery claim from submission. One pending entry per identity; keep original payload and generation timestamp immutable; update previous depth on submission. Pending state and history are distinct.

DBR variant: Yan/Shi/Cui 2008 §3.3, equation (4), Q1/Q2 and Figure 4 ([paper](https://dl.ifip.org/db/conf/networking/networking2008/YanSC08.pdf)). The first profile uses static positive-down depths in the common U5 frame. Quantize configured metres to unsigned millimetres using nearest, ties-to-even. Reject depths outside that field and subtract after promoting both integers to a signed type wide enough to hold their difference. Require absolute depth difference at most the configured range R in either direction. A valid shallower duplicate is still eligible to cancel. Use progress threshold 0 and strict `d=previousDepth-localDepth > 0` (paper prose uses strict inequality whereas pseudocode has a boundary ambiguity; explicit model choice). Configured reference range R, sound speed v, delta in (0,R], holding H=2(R/v)(R-d)/delta for 0<d<=R; reject out-of-domain progress rather than silently clamp; qualify R as an upper bound on the Euclidean length of every directed link that can deliver in the static fixture. Use a topology whose node-pair distances are all <=R or qualify an effective medium cutoff with inside/outside delivery controls. Use the effective constant sound speed of that fixture for v. A depth difference <=R alone does not establish the slant-range bound. For the 1 ns profile compute H from metre-equivalent R, delta and d with v in m/s, then quantize H once to integer nanoseconds with nearest, ties-to-even. C0 checks that the configured range and delta are representable in integer millimetres. Reject overflow before adding to the delivery tick. The hold starts at complete packet delivery. Finite packet airtime means paper's propagation-only suppression argument is not an unconditional guarantee. On a structurally valid, unexpired duplicate with a consistent identity and payload, previousDepth<=localDepth cancels Q1; invalid depth/progress, conflicting payload or unsupported length must never cancel Q1. A valid zero-budget copy may cancel only if shallower/equal-depth suppression applies; otherwise do not schedule it. On eligible copy check Q2, then insert Q1 or replace due time by min(old,new). On timer remove Q1, send once and insert Q2. Receptions at a due tick precede forwarding timer (probe actual priorities); if no eligible copy has been decoded yet, transmission may proceed. Flooding instead uses first-seen pending/history suppression with deterministic jitter; never apply DBR's cancel rule to flooding. End receiver deduplicates by origin/sequence, not transport source. For static estimates use configured depth; no localization oracle for nonideal cases.

Fixture: R=150 m, v=1500 m/s, delta=30 m. Depth gains 60 and 30 m yield H=0.6 and 0.8 s. If both complete initial receive at t=1 s, due times 1.6 and 1.8 s. Inject a valid shallower duplicate at 1.799999999 s and exactly 1.8 s; cancel slower candidate; at 1.800000001 s submission has already occurred. For actual radio fixture choose topology and rate so the first forwarded frame's completion at the slower node is demonstrably before its deadline; also increase frame airtime to defeat suppression and assert both relay timers submit. Assert unique sink delivery separately under controlled noncolliding reception. With d=0 suppress a valid pending duplicate, but never schedule new forwarding; with d=150 H=0; invalid d>R reject. Test lower eligible duplicate at earlier/later calculated deadline, Q2 eviction, budget and restart. For local depth 90 m and range 150 m, a valid duplicate from 60 m with zero budget cancels Q1. In a separate module fixture inject a duplicate with previous depth 0 m at a node at 200 m and R=150 m. It fails the signed depth-difference bound and leaves Q1 intact. Use 1 ns ticks and separate RNG for flooding; zero-jitter deterministic reference. C0 records effective serialized overhead and exact airtime before approving production fixture. VBF C3 is blocked until its original paper variant, geometry and hold/suppression table are approved; HH-VBF/HydroCast/FBR/GUWMANET are deferred. Compare AODV in a separate IP run with matched application payload, geometry and seed. Account for its actual overhead.

### Packet validation and forwarding decisions

Use `maxAge` positive representable nanoseconds; accept generation<=now and now<generation+maxAge; expiry at equality, independent of BPv7. Validate header, origin, generation, immutable payload and previous-depth domain before changing pending/history. Use overflow-checked deadline; expire pending entries at the identity deadline, even when their forwarding due time is later. Include both deadlines in the next wake-up and purge expired entries before processing capacity or forwarding at that tick. Expire history at its identity deadline and count capacity evictions separately. The source allocator persists across stop and crash of the same instance; pending and receiver history clear on stop or crash; source rejects own reflected packets regardless of history. Sink dedup has a separate bounded capacity (reject unseen at cap until expiry, no silent eviction); report this scope. A pending DBR entry keeps the first eligible copy’s hop budget, payload and generation timestamp. A later eligible copy can advance only the due time. At submission decrement the stored budget once and write the local depth. This budget rule is specific to the overlay. If conflicting immutable content arrives while pending/history content retained, reject without state change; history may retain identity only, hence no post-forward conflict claim. Capacity default 128 pending and 1024 history entries, explicitly configurable; pending record owns its packet bytes and timer scheduling; one earliest-deadline timer ordered by (due, origin, sequence). In `UdpSocket::ICallback::socketDataArrived` validate, then enqueue/cancel; service timer is later priority than delivery; send via socket, release ownership exactly once; close on stop, cancel and clear on crash, retain source sequence on restart.

| Validity / history | Pending | Action |
|---|---|---|
| malformed, expired, own origin, or immutable conflict | any | drop; do not cancel another record |
| DBR `abs(d) > R` or out-of-domain depth | any | unsupported; no state change |
| valid shallower/equal-depth DBR copy | present | cancel |
| valid shallower/equal-depth DBR copy | absent | ignore |
| eligible, positive budget, not forwarded | absent | insert if room |
| eligible, positive budget, not forwarded | present | keep earliest due |
| forwarded identity | any | no new forwarding |
| eligible but zero budget | any | no new forwarding |

C2 fixture actual shared medium: place source depth 120 m, relay A 60 m, relay B 90 m, all on same vertical line; choose high-SNIR symmetric links, homogeneous no-ACK U4 ALOHA, no unrelated transmissions. Source completion at A is 20 ms later than at B. With actual frame airtime 50 ms, A's repeat reaches B 20 ms later and completes 90 ms after B's initial receive plus A's 0.6 s hold; before B's 0.8 s due. With airtime 250 ms completion is 0.89 s after B receive, too late to cancel its 0.8 s submission. Report the forward request at the relay timer, admission at the actual MAC queue, and physical departure as separate events. In C0 trace U4 radio and MAC behavior for this overlap, pin the expected admission and departure for the tested configuration before C2, and retain the timer assertion even if a radio departure is delayed or suppressed. Sink delivery counts tested in separate noncolliding fixture. For C2 choose 5-byte ADU + 30 B overlay + 8 B UDP + 20 B IPv4 + 23 B U4 MAC + 12 B GenericRadio PHY = 98 B. Use no IP options, static addresses, computed checksums, 0.01 s preamble and 19,600 bps for 50 ms; keep the same frame and bitrate and set the preamble to 0.21 s for the 250 ms control. C0 verifies effective frame lengths, actual TX begin/end and UDP receive completion before C2; if incompatible revise the oracle. No ARP traffic (limited broadcast). C1 budget 0/1/2 line topology with intended adjacent links only (qualify sensitivity and nonadjacent reception failure in a separate connectivity probe), source always sends once; check relay counts 0/1/2 and sink delivery at each reachable depth. U8 broadcast requires U4 baseline, not U10 unicast-only FAMA.

Bounded forwarded history guarantees at-most-once forwarding only while identity is retained. C1 test capacity=1: inject valid identity X then Y, then X again before expiry; verify eviction counter increments, X may be forwarded again, sink dedup capacity independently rejects/suppresses as configured. Report history evictions in every comparison; no unconditional at-most-once claim. Sink conflict detection only while original content retained.

### Intended scenario

A seabed sensor at 100 m depth sends an observation. Two candidate relays are at 70 m and 40 m. The latter makes more upward progress, but forwarding order must use the chosen DBR holding-time rule and actual arrivals; a deeper duplicate must not automatically cancel a better candidate. A surface receiver counts one unique observation even if both relays forward.

```mermaid
flowchart BT
  S[Sensor 100 m] --> A[Relay 70 m]
  S --> B[Relay 40 m]
  A -. possible duplicate .-> B
  A --> G[Surface sink]
  B --> G
```

## Execution contract

Apply the [programme execution and integration contract](maritime-u7-u16.md#execution-and-integration-contract) to every commit, including approval, ownership, independent verification, feature isolation and repository rules. Package-specific gates below take precedence over generic examples. Proposed file paths and selectors must be confirmed at the actual checkout; no implementation approval is implied.

## 4. Commit series and verification

### U8-C0 — `plan: qualify underwater forwarding composition and DBR variant`

**Depends on:** none. **Change / ownership:** Read original DBR paper (algorithm and holding-time derivation); write `doc/project/evidence/model/acoustic/underwater-routing-design.md` with exact equations, suppress/retain table, framing and component path. Verify two-hop shared-medium socket/dispatch probe.

**Verification and expected result:** At least three nodes, only relay can hear source and sink; real RX/forward trace, serialized byte count, no separate medium per hop. If the selected UDP overlay fails, block and revise the plan; no native dispatch alternative in this series.

**Review artifact and scope:** Investigation only; no protocol change.

Qualification is of the selected U4 UDP broadcast overlay only; confirm actual socket/interface/TTL behavior and frame size. Failure blocks the overlay; no alternative native dispatch approval.

### U8-C1 — `underwater: add bounded broadcast flooding baseline`

**Depends on:** C0 composition approval. **Change / ownership:** Proposed `src/inet/applications/underwaterrouting/` for the selected UDP overlay; one forwarder, immutable header, duplicate cache, hop budget, deterministic jitter. Add proposed UnderwaterForwarding feature with U4 AcousticNetworking and IPv4/UDP dependencies; qualify exact names.

**Verification and expected result:** `tests/protocol/underwaterrouting/Flooding.test`: line A-B-C delivers once; diamond duplicate; cycle terminates; expiry and cache capacity; zero jitter with no draw, and positive jitter with a fixed RNG stream. Compare against a control that omits an intervening duplicate and a pending-full refusal and verify the next accepted frame gets the same draw. With one pending slot, schedule a forward at or after its expiry and deliver a different valid identity exactly at expiry. Verify the stale record never sends and the new record is admitted. Check stop with a pending timer and confirm delivery follows the simulated path.

**Review artifact and scope:** Write `flooding.md` in suite explaining production receive→forward timeline and exact source/relay/sink counts. Parent lacks flooding.

In the flooding protocol fixture use the zero/one/two budget and expiry cases above, verify source own-origin reflections never cause resend, pending-full rejection, FIFO history eviction and no refresh on duplicates. Follow an otherwise valid DBR-coded datagram with the same identity in flooding format and verify the DBR refusal creates no pending or deduplication state. Bind each case to actual `UdpSocket` send/receive, not synthetic remote method calls.

### U8-C2 — `underwater: implement paper-scoped depth-based forwarding`

**Depends on:** C1; C0 DBR approval. **Change / ownership:** Add DBR policy to same forwarding component or narrow replaceable policy only if necessary; encode last-hop depth; implement source-qualified thresholds, hold and suppression.

**Verification and expected result:** `Dbr.test`: shallower, equal and deeper candidate; two contenders with different progress; duplicate from shallower vs deeper; arrival before/at/after timer; void, multiple sinks, estimated depth bias. C0 supplies numerical times and expected forwarding count for chosen equation.

**Review artifact and scope:** Write `dbr.md` with paper section mapping and receiver-local timeline; compare with flooding parent.

Add the 1.6/1.8 s timer-boundary unit/module cases, 50/250 ms shared-medium completion cases above and malformed-depth duplicate that must not cancel pending; assert zero-progress valid cancellation separately. At a 90 m relay receive a copy from 120 m at 1 s with budget 1, then an eligible copy from 150 m at 1.1 s with budget 3. Expect the due time to advance from 1.8 to 1.7 s, one submission with budget 0 and previous depth 90000 mm, and no submission at 1.8 s. Reverse the budgets and expect the same timing with outgoing budget 2. Record actual effective header sizes and timer priority in `dbr.md`.

### U8-C3 — `underwater: add selected vector-based forwarding profile`

**Depends on:** C2; separate paper/geometry approval. **Change / ownership:** Implement VBF using same identity, packet and timer machinery; add coordinate fields only to VBF frames. HH-VBF is a distinct follow-up if approved, not hidden in this commit.

**Verification and expected result:** `Vbf.test`: in/out pipe, exact edge, degenerate vector, two relays, estimate error, duplicate suppression; source-grounded numeric fixture.

**Review artifact and scope:** Write `vbf.md` with geometry diagram and selected paper equations; parent has no VBF.

The fixed-pipe profile is implemented in the UDP overlay. The
[protocol fixture and review artifact](../../tests/protocol/underwaterrouting/vbf.md)
record on-wire coordinates, receiver-local timing and the boundary controls.

### U8-C4 — `underwater: compare forwarding and MANET baselines`

**Depends on:** C1,C2; C3 optional. **Change / ownership:** Compare flooding and DBR on the shared medium with `Aodv` disabled. For the optional AODV comparison enable `Aodv`, bind its `interface` to the acoustic interface and disable competing static routes to the destination. Match payload, geometry, offered traffic and seeds. In a three-node line with no direct link verify RREQ and RREP traversal, installation of the relay next hop and delivery of a queued unicast datagram. Disable the relay in a fresh control and verify no delivery. Record the effective `nodeTraversalTime` and derived discovery timers. Under [RFC 3561 §10](https://www.rfc-editor.org/rfc/rfc3561.html#section-10) qualify the one-hop estimate against propagation, serialization, processing and queueing. At 150 m and 1500 m/s even propagation alone takes 100 ms, exceeding the INET default of 40 ms. Keep that default as a separate control and document the estimate used for the acoustic run. If qualification fails, publish only the overlay comparison.

**Verification and expected result:** PDR, duplicates, latency, transmissions per delivered record (unavailable at zero deliveries), energy when Power is enabled, control bytes; low/high density and void case. Account for packet overhead differences; no unsupported MANET feature claims.

**Review artifact and scope:** No new protocol change; feature isolation, analysis and user docs.

**Executed evidence:** The optional AODV showcase confirms the two-hop
discovery and queued UDP delivery. With the default traversal estimate
the first ring times out before the original reply arrives. The acoustic
estimate avoids the retry, and moving the relay outside acoustic range
prevents delivery. Both timing configurations use the same advertised
route lifetime. [Showcase evidence](../../doc/project/evidence/model/acoustic/underwater-routing-design.md#aodv-showcase).

The static estimate follow-up isolates DBR progress and VBF pipe
admission in six matched sparse runs. It verifies live packet
forwarding with constant application estimates and fixed radio
geometry. [Static estimate evidence](../../doc/project/evidence/model/acoustic/underwater-routing-design.md#static-relay-estimate-bias).

### U8-C3 follow-up — hop-by-hop vector-based forwarding

The opt-in HH-VBF variant uses the previous forwarder-to-target pipe,
the projection score and a receiver-distance suppression threshold.
The native fixture contrasts a staggered route with the fixed-pipe
control and checks the suppression boundary at one-millimetre
resolution. [Contract and fixture](../../tests/protocol/underwaterrouting/hh-vbf.md).
The [pinned INETMANET 4.x OLSR model](https://github.com/aarizaq/inetmanet-4.x/tree/86db38c5b3a47e0c484afe4c96f5d2a4c5eab507/src/inet/routing/extras/olsr)
depends on the fork's `ManetRoutingBase`. The syntax probe against this
checkout stopped at that missing dependency. An OLSR comparison needs
a compatible model that can be configured for the same acoustic path.
The [INET model catalog](https://inet.omnetpp.org/Protocols.html)
also identifies the OLSR model as an INETMANET component. The first
probe left route installation and expiry unqualified.

A second isolated syntax probe supplied the pinned fork's
`ManetRoutingBase` and `compatibility.h` to this checkout's headers.
The base reached four calls to `INetfilter::enqueueRoutingHook`,
which this checkout does not provide. Those calls need a port if a
scenario uses the direct-injection path.

A subsequent isolated build guarded the unavailable injection API
and exercised the proactive UDP control path. The matched typed
OLSR and AODV runs exercised connected and disconnected relays. A
mobility control verified OLSR route installation and withdrawal.
An isolated IPv4 serializer then reproduced the comparison using
computed UDP checksums and raw radio bytes. The wire fixture covers
HELLO, TC and MID. [Comparison evidence](../../doc/project/evidence/model/acoustic/olsr-comparison.md).

### U8-C4 follow-up — qualify time-varying local estimates for DBR

The maintainer requested the dynamic-estimate design at `9c935f193e`
and subsequently approved the native trial. The trial uses an explicit
depth frame and prepared synthetic estimates on a dedicated relay.
[Source trace and oracle](../../doc/project/evidence/model/acoustic/underwater-routing-design.md#time-varying-dbr-estimate-qualification).

**Commit and dependencies.** The opt-in DBR relay extension after C2
binds `UnderwaterForwarder` to an explicitly configured,
prepared estimate trace for a stationary civilian sensor experiment.
This first profile uses synthetic positive-down depth updates in the
scenario frame. The trace owns timestamps, validity and frame metadata.
The forwarder owns eligibility, pending records and submission. U14's
native replay provides range observations. Its offline estimate now
carries the oldest usable observation time alongside the newest time.
The exporter uses the oldest time to determine the estimate's
exclusive expiry.
The [offline handoff control](../../doc/project/evidence/model/acoustic/ranging-measurement-design.md#observation-and-dbr-boundary)
derives 4,000 mm from the static tank result and bounds its exclusive
validity by the oldest contributing observation. The [native handoff
fixture](../../tests/protocol/underwaterrouting/dbr-estimate-replay.md#static-range-solver-handoff)
replays the generated XML and independently checks the exact expiry
tick, a one-nanosecond extension, and explicit withdrawal.

**Change surface.** The existing DBR app accepts one validated trace
per dedicated relay with strictly increasing
nanosecond ticks and at most 10,000 rows, matching the existing U14
range replay limit. Each row makes a depth in millimetres
effective until an exclusive validity tick, or withdraws all outstanding
local estimates. Validate the scenario frame and existing depth bounds
before activation. Apply updates through the current tick before ingress
and forwarding decisions. A newly admitted identity pins the current
depth and its validity boundary. Copies of that identity use the pinned
depth for comparisons, hold calculations and serialization. A replacement
affects new admissions. Withdrawal and expiry remove pending work.
Include those events in the existing earliest-event timer. Clear pending
work on stop or crash and start with the row applicable at the restart
tick. Static DBR remains the default. Radio geometry, source and sink
roles, and the on-wire record format keep their current contracts.

**Verification.** Use real UDP ingress, matched physical geometry and
the linked oracle. Check one submission at 1.7 s carrying 90000 mm
and budget zero after an update and duplicate on the same tick.
Check the 60000 mm header for a fresh identity, cancellation against
the pinned depth, exact estimate expiry and withdrawal before
submission, and cleanup followed by a fresh admission after restart.
Reject mixed frames, invalid depths, duplicate effective ticks and a
validity boundary at or before its effective tick before opening UDP.
Compare UDP submission, actual radio transmission start and unique sink
receipt separately. Native debug and release runs passed all seven
underwater protocol fixtures. The pre-change release passed the static
DBR controls and failed the new replay oracle. [Native fixture](../../tests/protocol/underwaterrouting/DbrEstimateReplay.test) · [Reviewer scenarios and observed results](../../tests/protocol/underwaterrouting/dbr-estimate-replay.md#native-results).

## 5. Acceptance and closeout

A shared-medium multihop sensor example works without static per-hop routes. Flooding terminates under a cyclic topology. DBR conforms to the documented selected algorithm, with independent holding-time and suppression oracles. Existing static routing and MAC baselines remain unchanged.

**Coverage limits / blockers:** Research algorithms require paper-specific fidelity, not RFC certification. The equation and frame contract are specified; C0 verifies production timing and the overlay composition. Additional routing protocols need new commit entries and sources.

Before approval, review each commit against the design review map and PLR-GROUNDED/SCOPE/DESIGN/VERIFICATION. C0 results must be incorporated into this plan, not held only in chat. Mark core/optional gates completed, blocked or deferred; link actual test and source evidence. Do not declare the entire package complete merely because one scenario runs.
