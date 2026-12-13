# U9 — Delay-tolerant networking and BPv7

> **Kind:** plan · **Status:** proposed · **Seal:** none · **Owns:** — · **Stands on:** [reviewed repository](https://github.com/mgonzalezlopezudc/inet/tree/6c188f9476b2d5c58122224dd3d6d5d175d6ba30) and existing U1–U6 programme

**Revision:** 21 · 2026-12-11. **Approval:** The maintainer requested implementation of Revision 21. See the [implementation progress](maritime-u7-u16.md#implementation-progress) for qualification and verification status. **Audience:** implementation agents and maintainers. **Human summary:** [summary](../summaries/u9-delay-tolerant-networking-summary.md).

## 1. Objective and current behavior

Implement a reusable INET DTN feature, first as a clearly bounded BPv7 research subset, then extend only against explicit RFC requirements and external vectors.

**Observed repository anchors** (reviewed remote tree and evidence, not newly run tests):

- [src/inet/applications/maritime/MarineObservationGateway.h](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/src/inet/applications/maritime/MarineObservationGateway.h)
- [doc/project/evidence/model/acoustic/gateway-design.md](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/doc/project/evidence/model/acoustic/gateway-design.md)
- [doc/project/design/protocol-anatomy.md](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/doc/project/design/protocol-anatomy.md)
- [doc/project/design/packet-anatomy.md](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/doc/project/design/packet-anatomy.md)

**Dependencies:** Independent of maritime. Uses existing IPv4/UDP. U16-C4 provides the proposed observation integration.

**Scope and non-goals:** Core: bounded store-carry-forward, nonfragmented BPv7 encoding subset, local endpoint delivery, explicitly configured opportunistic contacts, direct and configured next-hop policies. Optional bounded blind replication and Spray and Wait investigation, TCPCLv4, fragmentation/reassembly, security, full administrative records, time-uncertain nodes and additional EID schemes only after own approval. No BPv6 custody transfer or priority flag reuse. No deployment/security guarantees.

## 2. Source and compliance contract

Normative: [RFC 9171 BPv7](https://www.rfc-editor.org/rfc/rfc9171), [RFC 9758 ipn update](https://www.rfc-editor.org/rfc/rfc9758), [RFC 8949 CBOR](https://www.rfc-editor.org/rfc/rfc8949), [RFC 9172 BPSec](https://www.rfc-editor.org/rfc/rfc9172), [RFC 9173 default security contexts](https://www.rfc-editor.org/rfc/rfc9173), [RFC 9174 TCPCLv4](https://www.rfc-editor.org/rfc/rfc9174). [RFC 4838](https://www.rfc-editor.org/rfc/rfc4838) informational architecture, [RFC 6693](https://www.rfc-editor.org/rfc/rfc6693) experimental PRoPHET (not automatically BPv7 compatible). Check RFC Editor updates/errata and IANA registries at C0. RFC 9171 §8 requires BPSec support for applicable BPAs even though individual bundles need not use it; do not call the initial subset a fully compliant BPA.

Normative obligations and research-policy choices must be identified separately in the C0 report. Where an original source, exact variant, external reference data, wire grammar, or actual component integration remains unqualified, the dependent production step is blocked; do not fill gaps by guessing. Source links are starting points, not proof of conformance.

## 3. Design and ownership

- Proposed `src/inet/applications/dtn/`: `BundleProtocolAgent` owns registration, lifecycle, processing and bounded store; bundle header/block chunks and serializer own wire representation; CLA module owns transport callbacks and local submission accounting (no peer acceptance feedback in UDP core); routing policy chooses among locally observed contacts, never sends directly. Reuse `ApplicationBase`, `UdpSocket`, `TcpSocket`, Packet/Chunk serialization, timers and existing queue/storage patterns; `MarineObservationGateway` remains a consumer, not a generic store. Start with one concrete agent and CLA; introduce a narrow replaceable interface only with a second implementation.
- C0 build requirement matrix by RFC section: primary and canonical block fields/flags; CBOR definite/indefinite forms as required by BP grammar; CRC types and verification with zeroed CRC field during computation; bundle identity (source EID, creation timestamp and fragment components where applicable); exactly one payload block; extension block handling and processing flags; endpoint syntax and DTN epoch; lifetime/age; forwarding and deletion; reports default disabled. Qualify the selected restricted `dtn` EIDs and known-clock nodes, then gate `ipn` on RFC 9758 encoding and registry handling. Use correct UTC/DTN time mapping via scenario epoch; simulation-relative time is not UTC. Refuse out-of-scope forms with documented reasons, not claim full receiver compliance. Never invent IANA code points. Independent CBOR/CRC vectors from separate implementation or published fixtures; inspect license.
- Store owns immutable bundle plus mutable forwarding metadata, capacity in serialized bytes and records, per-bundle expiry, duplicate state bounded by declared retention. Process BP expiry only after age exceeds lifetime, with the integer-ms profile below; expiry before new submission at first expired tick; handle no contact without polling. Agent distinguishes transfer submitted, completed by CLA, peer acceptance if actually signaled, and end destination delivery. Do not infer custody or delivery from TCP/UDP success. Stop/start policy explicit: default volatile storage cleared on stop/crash unless separately modelled persistent storage; cancel timers and close sockets.
- Initial CLA is project-local UDP research framing with one complete serialized bundle per datagram, no fragmentation by CLA; configure MTU and reject oversize, record actual UDP/IP/MAC overhead. Contact windows are local submission windows `[start,end)` with paced capacity; no physical availability claim and no requirement to predict completion. End window does not revoke already submitted packet. Initial replication is bounded blind replication; modeled inventory and ideal oracle excluded.
- TCPCLv4 is a separate standards-oriented series: qualify contact header, session initiation, segment flags/IDs, ACK/refusal/termination, MRU, extensions, keepalive and TLS negotiation per RFC 9174. Use TCP byte stream with partial/coalesced chunks, not one socket callback per message. TLS/security not simulated as compliant by a boolean. Either implement required features and verify or label subset with limitations. BPSec must have actual validated semantics and independent vectors before compliance claim; no custom crypto.

### Wire, lifetime, store and local CLA contract

Normative anchors: RFC 9171 §§4.1–4.4, 5.2–5.10, 7.2, 8 and Appendix B; [RFC 9713](https://www.rfc-editor.org/rfc/rfc9713) updates administrative record registry; RFC 9758 updates `ipn`. The first deliverable is an intentionally restricted **research BPv7 subset**, not a conformant general BPA. Encode definite-length block arrays within mandatory indefinite outer array (0x9f, primary, canonical blocks, 0xff); deterministic shortest CBOR integers/lengths; selected sender emits untagged definite byte strings. Primary `[7,4,2,dest,source,reportTo,[creationMs,seq],lifetimeMs,crc]` (flag 4=must not fragment, CRC32C); `dtn` EID `[1,ssp]`, non-null singleton textual SSP such as `//sensor/` for source node or `//sink/app` for destination service, report-to `[1,0]`. Payload `[1,1,0,2,bstr,crc]`. Each CRC is a four-byte network-order byte string over its own complete block with CRC value bytes zeroed; not over outer array. Payload is last, exactly once; block numbers unique, primary implicit 0; malformed syntax rejected with distinct reason; unrecognized control flags ignored as described below; core emits no extension blocks. The decoder accepts only the selected encoding and does not normalize or rewrite received bytes. Under [RFC 9171 §4.1](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.1), the outer array is indefinite and core deterministic rules apply to block fields with the indefinite-item exception. A definite outer array or a non-minimal integer is malformed under this profile. A legal indefinite block array, a legal CRC16 or a canonical block with valid CRC type 0 can be refused as unsupported. The general indefinite-item exception does not override the explicit definite-length requirement for block-type-specific data in RFC 9171 §4.3.2. An indefinite-length payload byte string is malformed. Under §4.3.1 a primary block with CRC type 0 requires a BIB targeting that block. Check the malformed case in the bounded no-extension fixture. BIB-bearing input remains outside the accepted profile. Check bounded CBOR syntax, mandatory block order and numbers, and CRC consistency for the supported CRC32C syntax before applying feature-policy refusal. If an unsupported encoding lies outside the implemented validator, report it as unsupported and unvalidated rather than as a confirmed valid bundle. A truncated indefinite item is malformed. No private flags or guessed IANA codes. Bound length/depth before allocation, require full input consumed; opaque ADU preserved. Golden source-independent CRC check `123456789` -> CRC32C 0xe3069283; generate whole-bundle vectors with independent CBOR library and CRC implementation, verify mutation of CRC, flags, version, order, length, truncation, duplicate numbers, trailing bytes, non-minimal encoding, unsupported valid structure. No security claim.

Independent byte fixture (fixed CBOR fields constructed independently of the proposed INET serializer; bitwise CRC-32C, checked against standard check value): source `dtn://sensor/`, destination `dtn://sink/app`, report-to `dtn:none`, creation 1000 ms, sequence 0, lifetime 2000 ms, ADU `aa`. Expected wire hex `9f8907040282016a2f2f73696e6b2f6170708201692f2f73656e736f722f820100821903e8001907d044c1dee542860101000241aa446c831d64ff` (59 bytes). Primary CRC `c1dee542`, payload CRC `6c831d64`. Test this exact vector, then mutate one byte of payload without changing CRC and require rejection. Two malformed controls derived from the same fields are CRC-type-0 primary without BIB (`9f8807040082016a2f2f73696e6b2f6170708201692f2f73656e736f722f820100821903e8001907d0860101000241aa446c831d64ff`) and indefinite payload byte string with recomputed payload CRC-32C `3bbf0752` (`9f8907040282016a2f2f73696e6b2f6170708201692f2f73656e736f722f820100821903e8001907d044c1dee54286010100025f41aaff443bbf0752ff`). C0 must still qualify these computed vectors against an independent reference implementation before any interoperability claim.

The known-clock profile shares one positive DTN epoch offset in integer milliseconds since 2000-01-01 UTC across all participating BPAs. Allocate creation time as floor(request reception time in ms)+offset under [RFC 9171 §4.2.7](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.2.7). The sequence increases within equal timestamps and survives stop and crash of the same BPA instance, without wrap. Source node ID non-null, empty demux; no fragment identity. RFC expiry condition age > lifetime (not >=). In this millisecond profile age is floor(now ms)+offset minus creationMs; schedule first representable tick at which integer age exceeds lifetime, not at equality. Reject creationMs=0 (requires Bundle Age in RFC 9171 §§4.4.2, 5.5; absent block malformed, present block valid but unsupported in this profile), overflow and future timestamps before allocation. Example creationMs=1000, lifetime=2000: at epoch-relative 3000 ms eligible, first expired at 3001 ms; a separate application deadline can disallow forwarding at 3000 ms independently. At the first expired tick purge records, tombstones and submission markers before duplicate and capacity checks for any new admission, and before any send or local delivery. Previously submitted datagrams remain in flight and the receiving agent validates age on receipt. Tests cover 2999,3000,3001 ms and a coarse tick configuration that cannot represent one millisecond exactly (reject at initialization). Reject any expiry calculation that would overflow an encoded time or the runtime SimTime. No wall clock. Store bytes counted as actual serialized size, cap records and bytes, reject new on overflow (no eviction in core); duplicate ID=source+creation timestamp. Identical immutable primary/payload duplicates suppressed, differing immutable content reported conflict; valid future extension changes are not conflicts. Reserve one tombstone atomically on admission, retain ID and expiry until expiration, cap tombstones separately and reject new identities on full. Compare immutable bytes only while bundle contents retained; after release, identical identity is suppressed without claiming conflict detection. Tombstones count entries separately; record allocated byte bounds with bounded EID length. No eviction. Volatile storage and tombstones clear on stop/crash; source sequence retained across stop and crash within the same instance; scope excludes restart-spanning dedup unless persistence approved.

**Extension matrix:** Previous Node, Bundle Age, Hop Count (§4.4) are required recognition/processing for full BPv7; all three deferred in core, known-clock only, no hop-count claim. Future forwarding must update/add blocks as required, rebuild CRC for modified blocks, and keep original ADU immutable; unknown-block delete/remove/report handling (§5.6), admin status report registry (9713), RFC9758 EIDs, fragmentation/reassembly, BPSec and reports each require independent series; no blanket reject-all conformance claim. Core rejects valid unsupported extension-bearing bundles as profile refusal, not normative deletion. Keep a clause-by-clause matrix in evidence with statuses supported, deliberately unsupported, not verified; full compliance not an acceptance criterion here.

**Project-local UDP CLA:** one complete serialized bundle per datagram, no extra wire header in direct mode, configured peer IPv4 address/port tuples and local directed outgoing windows [open,close). Each CLA sends from its bound listening port. On ingress read `L3AddressInd` and `L4PortInd` and admit configured source tuples before invoking the BPA. A receive-only peer can have an empty outgoing schedule. Reject missing or mismatched tuples, non-octet payload lengths and datagrams above the configured service cap before invoking the BPA parser or changing store state. This ingress bound applies to the serialized bundle bytes after UDP removes its header. Each egress additionally enforces its own MTU limit. This tuple check defines the private fixture's peer set. A receive callback checks bundle lifetime at arrival and can accept a valid unexpired datagram after the sender's window has closed. Use UdpSocket through ApplicationBase; enforce UDP payload <= min(configured service cap, effective IPv4 MTU minus 28 bytes) with IPv4 no options, and set `FragmentationReq.dontFragment=true` on each submitted datagram. In the wired fixture set the common UDP payload cap to the smaller path MTU minus 28 B unless a control specifies a tighter cap. Report the result of the CLA's local send procedure once per BPA handoff. A local size or configuration refusal produces no submission. Handing off a datagram to UDP produces one `submitted` disposition and consumes pacing and the contact marker. An unexpected lower MTU then causes a downstream IPv4 drop, as verified at IPv4 in the fixture. The CLA keeps its local submission count and infers neither successful forwarding nor peer receipt. Do not retry within the same contact after an ambiguous lower-layer outcome. C3 tests exact fit, one byte over the local cap, and an injected path-MTU mismatch with no fragments. The CLA has a global pacing period >0, each submission starts a hold of one full pacing period during which no peer can submit. Before the first submission, use the earliest eligible contact opening. Opening a new window does not reset the pacing clock. The byte cap B per submission gives a sustained bound B/period; an interval of exactly one pacing period uses half-open endpoints. schedule only open eligible instants; no immediate retry/spin, no inference of remote acceptance, no global inventory. Baseline direct + configured static next hop for disconnected relay (local mapping to next contact), sender retains immutable bundle until expiry or explicit local storage policy; per-peer attempted set suppresses repeat submissions in same contact, may resubmit once in the next window, retaining the same bundle identity. Epidemic optional bounded local replication: no remote oracle; initially blind forwarding once per peer per contact, label as bounded blind replication rather than full epidemic inventory protocol, or qualify modeled inventory before calling it Epidemic. **Spray-and-Wait** uses the opt-in C5 credit envelope on dedicated ports. Bare UDP submission carries no transferable credits. A debit survives an uncertain outcome. TCPCLv4, security and full compliance remain separate work.

Concrete contact test (wired IPv4 first): creation at 1 s, A→B [5,10), B→C [25,30), pacing 1 s, no direct A→C route; send at first eligible 5 and 25 s; assert exactly one sink delivery after second hop, no delivery with lifetime 15 s, equality boundary separate unit/module case. Actual hop delays from independent serialization/propagation values recorded at C0; check no submit at 10 or 30, no queue busy loop when all closed, oversize and lost datagram no peer success. Separate counters source-created, stored, submitted, peer acceptance if observed, destination unique; in-flight residual not inferred loss.

### BPA admission, scheduling and supported requirements

One BPA owns identity allocation for all local applications. Allow restricted canonical ASCII node IDs `dtn://node/` and destination service EIDs `dtn://node/service`; node and service (when present) use nonempty lower-case letters, digits and hyphens, no escapes, aliases, queries, fragments or additional slashes; maximum 127 ASCII bytes per EID. This is a deliberately narrower subset of the RFC URI grammar. Exact string comparison after validation. `dtn:none` only for report-to. Source EID is the configured BPA node ID with empty demux (RFC 9171 §§4.2.5.1.1–4.2.5.2); local producer registration is separate and cannot override this ID; sequence allocator per source with last creation millisecond and sequence. A single BPA instance retains that allocator across modeled stop and crash, and it never wraps. Restart at the same tick allocates a different sequence even though the volatile store was cleared. Replacing the BPA instance and reusing its EID within the same simulation is outside this profile. No claims about anonymous or multi-member EIDs. Use a simple local application request/response path (existing dispatcher/socket contract if compatible; otherwise narrow typed messages with request ID and result, not a second store). Request contains local registered producer identity, destination service EID, nonnegative lifetimeMs, opaque ADU and request ID; BPA supplies source node ID. Before allocation of serialized output, compute checked exact encoded size (CBOR headers, EIDs, payload and CRC included); reject ADU >65507 B or encoded size >65507 B and reject size above available store capacity. Reserve record, byte and tombstone capacity atomically, serialize once, commit identity/store, then return `accepted(bundleId)` or `invalid`, `unsupported`, `full`, `down`. Acceptance means stored locally, not transferred or delivered. Failed admission must not expose accepted identity. C2 verifies two producers at same tick cannot allocate same bundle ID; C0 qualifies concrete gate/callback and cancellation on stop. Select asynchronous typed request/result messages: application transfers request and immutable ADU ownership at send; BPA owns received request until disposition, stored value after acceptance, response contains metadata only. One pending request per producer, unique IDs throughout producer lifetime; no implicit retry. On graceful stop drain the outstanding result before closing registration; on crash account unresolved requests as unknown, never infer rejection or retry. BPA admission checks current operational state and registration. C0 qualifies concrete message path and lifecycle; if impossible obtain revised approval. Local receive delivery via registered destination; no signals as data handoff. U16 consumes this exact admission result.

Registration policy: one active consumer per canonical local destination service EID; reject duplicate registration and unknown producer requests. Maintain configured local service EIDs independently of active consumers. Locally addressed bundles for configured but inactive service remain stored until registration or expiry; never forward them as remote. Unconfigured service at the local node is refused with explicit local disposition (research policy); no fabricated status report. Delivery commits once when handing the owned ADU to the active registered consumer; it is not proof of application processing. Deregistration prevents later handoffs, does not retract already handed-off ADUs. If only the consumer deregisters and later re-registers while the BPA stays up, deliver each still-stored valid bundle once. An ordinary BPA stop clears records, tombstones and timers. After BPA start the store is empty and the source allocator continues without reusing an identity. On modeled crash, clear the same volatile store and retain the allocator in the same instance. C2 module tests exercise inactive registration, later registration without BPA stop, duplicate registration, unknown service, BPA stop/start with an empty store and preserved allocator, and expiry; test cap rejection before serialization and no leaked reservations on failure.

Flag contract: RFC 9171 §§4.2.3–4.2.4 ignore unrecognized bundle and block flags. Preserve received raw flags and validated original bytes for forwarding; mask only for decisions, never rewrite primary block. Emit only selected known flags. Known unsupported features cause profile refusal; prohibited combinations or malformed encoding/CRC are invalid. For the independent flag control use bundle flag bit 21 and payload-block flag bit 7, unassigned in the [IANA registries](https://www.iana.org/assignments/bundle/bundle.xhtml#bundle-processing-control-flags). Retain the must-not-fragment mask 0x04 and the golden ADU, and recompute both CRCs. The 64-byte vector is `9f89071a002000040282016a2f2f73696e6b2f6170708201692f2f73656e736f722f820100821903e8001907d044cd6d19cb86010118800241aa44b8a6d9cfff`. Expect unchanged ADU at delivery. Classify fragments as unsupported in this subset, including fragments marked against further fragmentation. Do not infer a malformed primary block from those two bits alone. For the primary-block flag checks in [RFC 9171 §4.2.3](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.2.3), change only the golden primary flags and recompute its CRC-32C. With flags `0x24` (CBOR `1824`, CRC `99bea203`) the application acknowledgement request is known but unsupported. With flags `0x4006` (CBOR `194006`, CRC `399b5a82`) the administrative-record bit and reception status report request violate an explicit rule. Reject as invalid before applying the unsupported-feature policy. Exercise both at primary-block validation so the payload cannot determine either result. C0 rechecks current registries and errata. Full unknown-extension-block processing is still deferred. Bound temporary input and output buffers by explicit per-bundle cap; 1 MiB is retained serialized bundle data only, not RSS. Include flag/EID/registration rows in the supported-requirements matrix.

Store no eviction. Default configurable caps 128 records, 128 tombstones and 1 MiB serialized bytes. Reserve tombstone before enqueue even if delivered locally immediately. At expiry delete record, tombstone and associated peer submission markers; ordinary stop/crash clears volatile data and cancels timer; identity allocator survives stop and crash within the same instance. Delivery retains tombstone; subsequent same ID after release suppressed with unknown conflict status. Count local delivery, admission failure, expired and residual separately. Test exact caps with 1-record/1-tombstone fixture; reject second identity after first local delivery until expiry.

CLA scheduling: at each eligible pacing tick purge expired records. Among open, routed, unattempted bundle/peer/window combinations select by oldest local admission time, then canonical source EID in ascending ASCII order, then creation milliseconds and sequence in ascending numeric order; choose first eligible configured peer in declared order, only one submit per period; ignore records with no eligible contact. On a definitive local refusal, return the reason once and exclude that combination for the rest of the window. Keep this refusal state separate from submissions, with the same bounds and cleanup. Immediately consider the next eligible combination at the same tick without consuming pacing time. If none remain, wait for a new admission, eligible window or expiry. This is a local scheduling policy. Mark a submission once per (bundleId,peer,configured window index) only upon local submission; validate a finite schedule of nonempty windows with exactly representable endpoints. For one peer tuple reject overlapping windows and duplicate entries. Consecutive windows may touch, with their common boundary belonging only to the latter. Windows for different peers may overlap and still share the global pace. Bound marker count by the configured schedule and purge with bundle expiry or stop. C3 direct/static next hop; C4 bounded blind replication, never label it Epidemic without inventory protocol. Keep stored bytes until expiry/local delivery; do not restore copy credits on ambiguous UDP loss. Contact is a **submission window**, not physical availability; later actual network transmission can occur outside it. Use [open,close) and positive global pace; schedule earliest known next eligibility/expiry without spin. Test two simultaneous bundles and peers, tie order, repeated window, loss, expiration while waiting and spacing across windows. With one-second pacing, a submission at 5.9 s prevents a different peer opening at 6 s from submitting before 6.9 s, provided its window remains open. Send nothing at the closing boundary unless another window is then open. Record actual transmission separately from submission. Require exact configured MTU and no-fragmentation validation. The pace and byte cap address the rate-limit rule in [RFC 9171 §7.2](https://www.rfc-editor.org/rfc/rfc9171.html#section-7.2). The cited section also calls for a local send-procedure disposition. Full forwarding procedures and the TCP CLA required for Internet forwarding under §5.4 remain outside the research profile. §8 BPSec support, fragmentation, reports, RFC 9758 EIDs, Bundle Age, Previous Node/Hop Count, unknown block handling and full BPA retention/deletion processing remain explicitly deferred; selected encoding is not full conformance.

C1 unit serializer/parser tests own wire golden vectors only; C3 adds the actual UDP receive-path `BundleFormat.test`, using C1 parser and C2 BPA. C2 module tests inject local admission/registration messages through actual proposed BPA gates. No earlier commit depends on a later receiver.

### Intended scenario

A sensor's observation is collected by a vehicle at 5 s; the vehicle contacts a shore station at 25 s. With lifetime 40 s the bundle can arrive at shore; with lifetime 15 s it expires before the second contact. No simultaneous end-to-end route is necessary.

```mermaid
sequenceDiagram
  participant S as Sensor BPA
  participant V as Vehicle BPA
  participant G as Shore BPA
  S->>V: Bundle during contact 5-10 s
  Note over V: Store and carry
  V->>G: Bundle during contact 25-30 s
  Note over G: Deliver to local endpoint
```

## Execution contract

Apply the [programme execution and integration contract](maritime-u7-u16.md#execution-and-integration-contract) to every commit, including approval, ownership, independent verification, feature isolation and repository rules. Package-specific gates below take precedence over generic examples. Proposed file paths and selectors must be confirmed at the actual checkout; no implementation approval is implied.

## 4. Commit series and verification

### U9-C0 — `plan: map BPv7 requirements and qualify INET CLA`

**Depends on:** none. **Change / ownership:** Write `doc/project/evidence/protocol/bpv7/standards.md` and `model/dtn/coverage.md` with supported/unsupported matrix, RFC updates and errata, source paths, wire grammar, lifecycle and exact fixtures. Probe UDP/TCP socket API and MTU.

**Verification and expected result:** Independent golden primary/payload CBOR and CRC bytes; malformed/unsupported examples; two nodes transfer bytes via real UDP. Approval gates C1 and future optional scope.

**Review artifact and scope:** Investigation, no protocol change.

### U9-C1 — `dtn: encode selected nonfragmented BPv7 bundles`

**Depends on:** C0 grammar approval. **Change / ownership:** Implement typed chunks and serializer/parser, structural validation, supported EIDs and timestamp/CRC checks; preserve opaque payload bytes.

**Verification and expected result:** `tests/unit/BundleEncoding_1.test` vectors/CRC. Parser negative vectors cover malformed CRC, duplicate block numbers, the unsupported `0x24` and invalid `0x4006` primary-block controls, ignored unrecognized flags with valid CRC, wrong payload count, zero creation without age, a CRC-type-0 primary without its required BIB, and an indefinite-length payload byte string despite its valid CRC. Verify that an otherwise valid indefinite-length block array can be classified as unsupported and check the exact accepted golden bytes. Actual UDP receive path belongs to C3.

**Review artifact and scope:** Record format mapping and independent vectors in `doc/project/evidence/protocol/bpv7/`; no production receive protocol exists yet, so unit evidence only. C3 writes `bundle-format.md` with real receive tests. Parent lacks BPv7.

### U9-C2a — `dtn: add bounded volatile bundle storage and expiry`

**Depends on:** C1. **Change / ownership:** Add concrete store owned by the forthcoming BPA (no NED module or generic interface), records and tombstones with separate fixed capacity, byte counting and millisecond expiry semantics. Keep local delivery and socket integration out of this commit. `tests/unit/BundleStore_1.test` checks exact capacity, identity conflict, duplicate suppression, first expired tick, expiration releases both storage and tombstone accounting, and rejection when either cap is reached. In a separate one-record/one-tombstone control keep an identity whose first expired tick is 3001 ms. Submit a different valid identity at 3000 ms and expect refusal, then at 3001 ms process admission before a separate expiry callback and expect success. Repeat with the old identity reduced to a tombstone before 3000 ms to isolate tombstone capacity. No protocol behavior exposed yet. Record evidence in `doc/project/evidence/model/dtn/coverage.md`.

### U9-C2 — `dtn: add bounded bundle agent and local delivery`

**Depends on:** C2a. **Change / ownership:** Integrate C2a store into BPA registration, local delivery and lifecycle. Define rejected/expired/delivered/stored residual accounting; no eviction.

**Verification and expected result:** `tests/module/BundleAgent_1.test`: actual local request/response path, two producers same tick, invalid/unknown local EID, exact atomic capacity, expiry boundary 2999/3000/3001 ms, duplicate identity, conflicting bytes while retained, tombstone-only duplicate, consumer re-registration with the BPA up and preserved record, and BPA stop/start with that record gone. Crash and restart at the same creation tick, then confirm the newly admitted identity differs from the pre-crash one; no fabricated status report. If protocol harness can exercise these local gates, `tests/protocol/dtn/BundleAgent.test` may use a local test application, never later CLA.

**Review artifact and scope:** Write `bundle-agent.md`; cite RFC processing clauses and local resource policies.

### U9-C3 — `dtn: transfer bundles over configured UDP contacts`

**Depends on:** C2; C0 CLA approval. **Change / ownership:** Implement local UDP research CLA and contact timer; direct delivery to available destination; add one scheduled relay with store-carry-forward.

**Verification and expected result:** `BundleContacts.test`: A-B 5–10 s, B-C 25–30 s, no contemporaneous path, successful delivery only after second contact; absent/expired/oversize controls, boundary close, failed transfer and no premature delivery.

**Review artifact and scope:** Write `bundle-contacts.md`, sequence chart and explicit nonstandard CLA semantics.

Add `tests/protocol/dtn/BundleFormat.test` and `bundle-format.md`: peer sends the 59-byte golden datagram then one mutated payload with original CRC, zero-time missing-age, a CRC-type-0 primary block with no BIB, an indefinite-length payload byte string with a correct block CRC, and valid-but-unsupported extension vectors; actual decoder rejects negatives and delivers only valid unique ADU. Run the unrecognized-flag vector through a separate two-hop configuration with epoch offset 1000 ms, windows [0.2,0.4) s and [0.7,0.9) s, and independently verified wired hop delays under 0.1 s. The vector is stamped at simulation time 0 and expires at 2.001 s, so both contacts fit its lifetime. Compare the entire serialized bundle at relay ingress and egress with the 64-byte vector and assert the unchanged ADU is delivered once. This checks both ignore-on-processing and preservation of the immutable wire fields. Add the simultaneous eligibility and submission-window cases to `BundleContacts.test`; use exact independently measured UDP path delay, and assert post-close on-air TX does not imply a new local submission. Admit a valid unexpired datagram after the sender window closes. In a separate control send valid bytes from a wrong source tuple first, then from the configured tuple, and verify one CLA refusal, no store or tombstone change on refusal and one accepted delivery. In a separate run use a 65 B sender cap, 64 B receiver cap and path MTU of at least 93 B. Derive two well-formed bundles from the golden fixture with 7 B and 6 B ADUs, distinct one-byte sequence fields, and recomputed CRCs. The serialized bundles are 65 B and 64 B. Send them in that order from the same authorized peer. Assert one oversize CLA refusal before parsing, one normal admission, and only the latter identity in the store or tombstones. For a separate sender test, generate the 65 B and 64 B bundles locally at 0 and 0.0005 s respectively, with sequence 0 then 1 in the same creation millisecond, before a single [0.2,0.4) s contact. Use epoch offset 1000 ms, service cap 64 B, path MTU 93 B and pacing period 1 s. At 0.2 s expect one local oversize refusal and one submission of the smaller bundle. Assert no submission marker for the refusal, no repeated refusal and no further send in the window. Refuse same-peer overlapping windows at initialization. With adjacent same-peer windows [5,6) and [6,7) and a 1 s pace, verify submissions of the retained identity at 5 and 6 s, one for each window.

### U9-C4 — `dtn: add bounded blind replication over observed contacts`

**Depends on:** C3. **Change / ownership:** In the opt-in blind policy every configured outgoing peer is a candidate for each stored nonlocal bundle, including the previous sender if a reverse window exists. Replace only C3’s static next-hop filter. Keep C3’s peer order, shared pacing, per-window submission and refusal state, expiry and tombstones. No preference for the destination or presumed knowledge of another store. A later window may carry the same bundle again even after unobserved remote delivery. Do not replicate local-service bundles or allocate a second stored copy per peer. This is a local research policy, with full [RFC 9171 forwarding procedures](https://www.rfc-editor.org/rfc/rfc9171.html#section-5.4) still deferred.

**Verification and expected result:** `BundleBlindReplication.test` uses the 59 B golden bundle at A (`dtn://sensor/`) at simulation time 0 with epoch offset 1000 ms, destination D (`dtn://sink/app`), pace 0.1 s per node and wired hop delays strictly between 0 and 0.05 s. Configure only A→B and A→C in [0.2,0.5) s in that order, A→B again in [0.6,0.8) s, B→D in [1,1.2) s and C→D in [1.3,1.5) s. Expect submissions at 0.2, 0.3, 0.6, 1 and 1.3 s respectively, five identical datagrams carrying 295 B of bundle bytes before UDP/IP overhead. B suppresses the second copy. D hands off once, retains the tombstone and suppresses C’s copy. Confirm C still submits even when D already delivered. Add an A→C window opening at 2.001 s and expect no further submission because expiry wins. In a separate run add only B→A in [0.35,0.4) s with A configured to accept that tuple. B submits at 0.35 s even though A sent the original. A receives the duplicate before 0.4 s, retains its submission markers and sends nothing at 0.4 s when pacing would permit a new submission in the still-open windows. Expect six submissions, 354 B of bundle bytes and still one delivery. In another control using the original windows occupy B’s sole store slot with an unexpired local bundle for an inactive service throughout the run. Expect both B admissions refused, no B→D submission, unchanged A and C submissions (four total, 236 B) and one delivery through C.

**Review artifact and scope:** Write `bundle-blind-replication.md`; research policy, not normative BP routing.

### U9-C5 — `plan: qualify bounded-copy Spray and Wait transfer semantics`

**Change / ownership:** The opt-in UDP credit profile uses a dedicated
port on each endpoint. The bundle agent owns spendable credits. The
convergence layer owns offer identity, the retry ledger and acceptance
messages. A locally produced bundle starts with the configured budget.
A sender debits once before submission and retains no claim over those
credits after a lost acceptance.

**Verification:** The [native fixture](../../tests/protocol/dtn/BundleSprayWait.test)
exercises loss, reordering, exact replay, a conflicting replay,
receiver capacity and exclusive expiry over UDP and PPP.

**Review artifact and scope:** [Spray-and-Wait design and wire contract](../../doc/project/evidence/model/dtn/bundle-spray-wait.md#native-qualification-contract).
The initial profile requires a shared simulation time domain and a
single startup per instance.

### U9-C6 — `plan: qualify optional TCPCLv4 and BP compliance completion`

**Depends on:** C3. **Change / ownership:** Produce independent commit series for TCPCLv4, RFC 9758 ipn, age blocks, fragmentation/reassembly, reports, BPSec and remaining mandatory conditions; enumerate exact requirements, vectors, interoperability and dependencies before implementation.

**Verification and expected result:** Gate report lists every unsupported mandatory condition, reference stack and license; verify candidate TCP stream split/merge and golden framing.

**Review artifact and scope:** Investigation only; no claim that C1–C5 complete RFCs.

**Executed follow-up:** The routable IPN endpoint profile implements
both definite-length wire forms and normalized endpoint matching.
Independent vectors and the real UDP relay fixture passed in debug
and release. The CRC-32C Bundle Age profile accepts zero creation time,
applies the lifetime boundary and updates local residence on actual UDP
handoff. Local reassembly now supports a bounded CRC-32C profile with
independently encoded out-of-order and overlapping fragments. The
source can originate a complete bounded fragment set atomically, and a
configured relay forwards each fragment byte for byte. The bounded
cleartext TCPCLv4 session runs over INET TCP and exchanged bundles
with the pinned HDTN peer in both roles and supports negotiated
keepalive, idle termination, bounded serial outbound transfers, and
opt-in carriage of BPv7 fragments with final acknowledgment after admission.
The optional native TCPCL profile supports mutually authenticated
TLS 1.3 and is verified against an independent Python peer in both
roles. The pinned passive HDTN peer completed a separate TLS transfer
with server authentication. The bounded whole-bundle report profiles
return reception after admission, forwarding after final TCPCL
acknowledgment, delivery, and deletion on lifetime expiry. An opt-in
relay can refragment an incoming plain fragment. The optional
BPSec profile adds configured-peer integrity or confidentiality
for one payload target. The fragment profile reports reception,
confirmed TCPCL forwarding and retained-record lifetime expiry by
subject offset and payload length.
Opt-in static forwarding advances one CRC-32C Hop Count block on
each outgoing whole data bundle and coexists with the Age block.
The profile keeps remote hop exhaustion as an admission refusal
and preserves local delivery at the limit.
The receive-only X-25 CRC-16 extension covers primary and payload
blocks of unprotected whole data bundles. Native UDP verifies intact
forwarding and refusal of corrupt primary and payload blocks.
Incomplete local assemblies can report lifetime expiry for contributing
fragments within a separate metadata cap. Completed assemblies and
lifecycle clears release those subjects. Static forwarding accepts one
CRC-32C Previous Node block on unprotected whole data bundles. The relay
removes it by default and can opt in to inserting or replacing it with
its own node ID alongside Bundle Age and Hop Count processing. The
optional native BPSec provider supports one HMAC-SHA384 BIB covering the
primary block and payload. The primary integrity input follows RFC 9173
§3.7 and the correction in erratum 9192. Other deletion reasons, broader
retention and duplicate policies, and general BPSec target and policy
processing remain open.
[BPv7 endpoint evidence](../../doc/project/evidence/protocol/bpv7/standards.md#ipn-endpoint-profile).
[Hop Count evidence](../../doc/project/evidence/protocol/bpv7/standards.md#hop-count-forwarding-profile).
[Hop Count reviewer fixture and comparison](../../tests/protocol/dtn/bundle-format.md#hop-count-forwarding-controls).
[Native TCPCL Hop Count control](../../tests/protocol/dtn/bundle-tcp-hop-count.md).
[CRC-16 receive controls](../../tests/protocol/dtn/bundle-format.md#x-25-crc-16-receive-controls).
[Local reassembly evidence](../../doc/project/evidence/protocol/bpv7/fragment-reassembly.md).
[Native TCPCLv4 evidence](../../doc/project/evidence/model/dtn/tcpclv4-qualification.md#production-session-and-hdtn-interoperation).
[Delivery status reports](../../doc/project/evidence/protocol/bpv7/delivery-status-reports.md).
[BPSec qualification and native profile](../../doc/project/evidence/protocol/bpv7/bpsec-context-qualification.md).
[Bounded incomplete reassembly reports](../../tests/protocol/dtn/bundle-reassembly-expiry-reports.md).
[Previous Node forwarding controls](../../tests/protocol/dtn/bundle-format.md#previous-node-forwarding-controls).
[Native primary and payload BPSec qualification](../../doc/project/evidence/protocol/bpv7/bpsec-context-qualification.md#primary-block-and-payload-integrity).

The native duplicate follow-up implements the qualified Previous Node
comparison while preserving CRC validation, the original record and
expiry. The default retention controls wait for actual expiry across
missing routes, empty contact schedules and contacts opening too late.
Separate static UDP policies can declare no known route (reason 6) or
no timely contact with the configured next hop (reason 7) for a
retained whole data bundle. The store records a routing deletion
separately from transfer completion. The native controls cover
reporting, replay, pacing, exact expiry and CLA-only restart.
[TCPCL duplicate and conflict controls](../../tests/protocol/dtn/bundle-tcp-previous-node.md).
[Duplicate and retention research](../../doc/project/evidence/protocol/bpv7/duplicate-and-retention-research.md).
[Native no-route controls](../../tests/protocol/dtn/bundle-no-route-report.md) ·
[Native no-timely-contact controls](../../tests/protocol/dtn/bundle-no-timely-contact-report.md).

The opt-in BPA data residence cap implements a local lifetime override
for admitted unprotected whole data bundles. The store uses the earlier
of the cap and the original expiry, without rewriting the primary
block. Earlier expiry produces reason 10 and reserves the identity
through its original expiry. A tie uses reason 1.
[Native traffic-paring controls](../../tests/protocol/dtn/bundle-traffic-pared.md) ·
[RFC 9171 §5.5](https://www.rfc-editor.org/rfc/rfc9171.html#section-5.5).

The isolated TCPCL expiry probe shows that an ACK of the first segment
can trigger a new segment after the BPA has deleted its retained copy.
The cap remains unavailable with TCPCL. Qualification for that
combination requires a sender-side deadline that stops new segments,
handles session termination and restart, and distinguishes a late
intermediate ACK from final completion of bytes already submitted.
[TCPCL residence expiry evidence](../../doc/project/evidence/protocol/bpv7/tcpcl-residence-expiry.md).

The native waypoint profile enables a dedicated keyless static UDP
relay to advance an unprotected Hop Count while preserving a
primary-plus-payload BIB. The opt-in destination validates both HMACs
before delivery. The receiver rejects a BIB covering Hop Count. Mutable
targets, unknown extensions and additional BPSec policy need separate
qualification.
[Waypoint policy research](../../doc/project/evidence/protocol/bpv7/bpsec-waypoint-policy.md).

The Hop Count follow-up implements deletion reason 9 for a validated
plain whole bundle strictly above its limit. The existing reporting
option controls generation. A separate bounded subject reservation
suppresses repeat reporting while allowing a valid copy to be
admitted. The fixture checks local delivery at equality and the
static relay's equal-limit refusal separately.
[Hop Count report evidence](../../doc/project/evidence/protocol/bpv7/delivery-status-reports.md#hop-count-deletion) ·
[Native acceptance cases](../../tests/protocol/dtn/bundle-hop-limit-report.md).

### U9-C7 — `dtn: demonstrate disconnected ocean sensor collection`

**Depends on:** C3; C4 and C5 optional. **Change / ownership:** Use a local synthetic producer and registered consumer with opaque ADUs in the wired showcase. Keep observation adaptation in U16-C4.

**Verification and expected result:** Track unique delivery, overhead, bytes at expiry and store occupancy in matched runs without maritime or acoustic features. Preserve the freshness comparison for this synthetic producer by making the generation tick equal to its local transmission request tick. Record that tick and the producer ID against the local request ID. Join the acceptance result to that pair and then join by bundle ID to first consumer handoffs offline. The [BP creation timestamp](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.2.7) identifies the request at millisecond precision. Use the original simulation tick for freshness. For each producer integrate time since the newest delivered generation over the defined interval, starting at first delivery. Ignore stale and duplicate updates. For one generation at 1 s delivered at 25.1 s in a hand trace ending at 30 s, expect coverage 4.9 s, mean age 26.55 s and area 130.095 s². With no delivery expect zero coverage and no numeric mean. Use actual measured delivery ticks in the two-hop simulation.

**Review artifact and scope:** No new protocol; documentation and benchmark.

## 5. Acceptance and closeout

A real packet traverses two disjoint contact windows through a local store. No bundle is delivered before reception, after expiration or twice within supported duplicate retention. Independent wire vectors pass; unsupported mandatory features listed prominently. RFC-compliant claim is withheld until separate full matrix closes.

**Coverage limits / blockers:** Initial subset intentionally does not meet all BPv7 mandatory requirements. Security, full TCPCL and full RFC compliance are gated investigations, not promised implementations. PRoPHET and contact-plan algorithms need independent specification and are deferred.

Before approval, review each commit against the design review map and PLR-GROUNDED/SCOPE/DESIGN/VERIFICATION. C0 results must be incorporated into this plan, not held only in chat. Mark core/optional gates completed, blocked or deferred; link actual test and source evidence. Do not declare the entire package complete merely because one scenario runs.
