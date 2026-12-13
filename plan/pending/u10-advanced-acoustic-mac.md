# U10 — Advanced acoustic MAC protocols

> **Kind:** plan · **Status:** proposed · **Seal:** none · **Owns:** — · **Stands on:** [reviewed repository](https://github.com/mgonzalezlopezudc/inet/tree/6c188f9476b2d5c58122224dd3d6d5d175d6ba30) and existing U1–U6 programme

**Revision:** 21 · 2026-12-11. **Approval:** The maintainer requested implementation of Revision 21. See the [implementation progress](maritime-u7-u16.md#implementation-progress) for qualification and verification status. **Audience:** implementation agents and maintainers. **Human summary:** [summary](../summaries/u10-advanced-acoustic-mac-summary.md).

## 1. Objective and current behavior

Add research-grade reservation and contention MACs for civilian sensor networks, using actual packet arrivals and half-duplex behavior; compare against U4 baselines.

**Observed repository anchors** (reviewed remote tree and evidence, not newly run tests):

- [src/inet/linklayer/acoustic/AcousticTdmaMac.h](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/src/inet/linklayer/acoustic/AcousticTdmaMac.h)
- [src/inet/linklayer/acoustic/AcousticInterface.ned](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/src/inet/linklayer/acoustic/AcousticInterface.ned)
- [doc/project/evidence/model/acoustic/slotted-access-design.md](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/doc/project/evidence/model/acoustic/slotted-access-design.md)
- [examples/acousticnetwork/README.md](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/examples/acousticnetwork/README.md)

**Dependencies:** U4 core, U2 threshold; U7 optional. No dependency on routing or DTN.

**Scope and non-goals:** Core: bounded unicast ACK-only Slotted FAMA research profile and comparison with U4. Ideal common clock and zero modeled turnaround time in the initial fixture; guard provides configured slack. T-Lohi optional after detector qualification; nonideal clocks deferred. Defer DACAP, UWAN-MAC, DOTS and adaptive TDMA to separate research justification. Do not alter AckingMac's out-of-band ACK semantics or claim standards compliance.

## 2. Source and compliance contract

Molins and Stojanovic, Slotted FAMA: a MAC protocol for underwater acoustic networks (OCEANS 2006); [Syed, Ye, Heidemann, T-Lohi (2008)](https://ant.isi.edu/~johnh/PAPERS/Syed08a.html) and [journal follow-up](https://ant.isi.edu/~johnh/PAPERS/Syed08b.html). Obtain complete selected papers and cite exact algorithms at C0. Neither is an IEEE/IETF interoperability standard. Do not mix unslotted FAMA, slotted FAMA and modified research variants.

Normative obligations and research-policy choices must be identified separately in the C0 report. Where an original source, exact variant, external reference data, wire grammar, or actual component integration remains unqualified, the dependent production step is blocked; do not fill gaps by guessing. Source links are starting points, not proof of conformance.

## 3. Design and ownership

- Reuse `WirelessInterface`, `MacProtocolBase` or existing acoustic MAC substrate after C0 call trace. `AcousticTdmaMac` inherits `AckingMac` whose receive path expects matching peer framing; do not extend it blindly for new control frames. Use new concrete MAC if frame demultiplexing and state differ; reuse queue pull, radio mode/state notifications and `InterfaceTable`. Homogeneous decodable framing per medium; distinct protocol identifiers with registered serializers. Data/control header and trailer sizes must be explicit, including physical preamble. No zero-time ACK, tone or RTS/CTS.
- Slotted FAMA owner: one pending upper packet, one earliest-event timer covering access/response deadlines, current reservation and retry state, using radio callbacks. C0 qualifies the state/event and timing profile specified below against the selected paper and production path; include arrival vs departure timing and clock origin. Each ordinary sender acts on local observations only. Control transmissions occupy physical channel, are subject to RX eligibility, collisions, loss and half-duplex constraints. Reserve and defer only for decoded controls or justified local sensing; do not use global network state. Define simultaneous events and queue callback ordering to avoid double send; radio busy defers or drops only as specified. Bound retry and pending memory.
- T-Lohi requires an independently qualified tone detector/observation contract. A contender's transmission cannot be decoded by a half-duplex data radio during own TX. C3 selects the variant (synchronized or unsynchronized), exact round duration and counting rule. If separate low-power detector is used, model its capabilities, overlap resolution, energy and local observation; count only distinguishable arrivals; unresolved tones follow selected model. Do not implement omniscient contender counting. A tone is non-payload physical occupancy, not a fake successful data frame. Demonstrate detector vs data receiver isolation and no cross-protocol delivery before MAC work.
- Reuse INET clock when nonideal clocks actually affect selected slot policy. Set ideal clock as opt-in research default, not synchronized by magic in nonideal mode. Scope explicit guard and propagation bounds. Existing U4 defaults/fixtures must not change.

### Slotted FAMA reference and bounded implementation

Reference [Molins and Stojanovic 2006 §II](https://web.mit.edu/millitsa/www/resources/pdfs/marcal.pdf). Select ideal synchronized, single-data-frame, unicast research profile; packet trains and receive-priority extension deferred. Original has ACK/NACK, overhearer deferral and non-resetting backoff timer. The selected profile uses ACK and timeout only. NACK requires a separate plan and a trustworthy corrupt-frame identity. C0 pins that exclusion and the remaining differences from the paper. Use `WirelessInterface` + new concrete `MacProtocolBase` derivative (not AckingMac receive parser); reuse existing interface registration, queue pull, radio mode/state callbacks and generic dimensional PHY. C0 inspect `AckingMac`/`AcousticTdmaMac` callback ownership and existing computed FCS serializer; do not inherit out-of-band ACK logic. Private protocol discriminator via registered INET protocol (not IANA); wire header 22 B: version u8=1, type u8 (1 RTS, 2 CTS, 3 DATA, 4 ACK), src/dst MAC 6 B each, exchange sequence u32, data length u16, EtherType u16; network byte order. Append a four-byte network-order CRC-32/ISO-HDLC over the serialized MAC header and DATA payload, excluding the trailer and PHY fields. Reuse INET's `crc32_iso_hdlc`; the Ethernet helper reverses the returned byte order. This encoding is a choice for the private fixture. RTS/CTS/ACK carry no payload and both data length/EtherType zero; DATA length exact and EtherType registered. No padding. Reject unknown versions or types, all-zero, multicast or broadcast addresses, self-addressed frames, impossible lengths and invalid FCS before state changes. C0 qualifies the selected CRC helper and actual radio serialization. C0 verifies actual dispatch/serializer, exact length and radio overhead; no guessed IANA code. Duplicate cache per sender/exchange; upper packet delivered at most once despite ACK loss. Initial broadcast/ARP limitation: use static ARP/unicast fixtures, reject unsupported broadcast explicitly or qualify separate broadcast service before IP claim.

Let slot S >= max control airtime + configured maximum propagation + turnaround guard. Use equal control lengths and ideal common epoch. Data may span slots, fixed maximum data airtime Dmax; ACK starts at the first slot boundary at or after complete data reception under the zero-turnaround fixture, with receive completion processed before the timer at equality; use one conservative exchange deadline: with RTS at slot k, CTS at k+1, DATA at k+2, latest permitted complete DATA arrival at k+2+ceil((Dmax+tau_max)/S); latest ACK starts at that boundary, terminal sender timeout at next boundary. Control airtime+tau_max+guard<=S, Dmax includes all PHY overhead. RX completion exactly at latest DATA boundary is accepted before ACK timer; later DATA cannot earn ACK. Keep the receiver grant open to one matching valid DATA frame through the latest permitted DATA completion, including equality. After accepting it, close DATA admission and retain the scheduled ACK and receiver reservation until the terminal boundary. If no valid DATA arrives, close the empty grant after the last eligible completion and retain the reservation until the same terminal boundary. A decoded foreign CTS also defers to the terminal boundary. Never shorten an unrelated later reservation. Local states Idle/WaitCTS/WaitData/WaitACK/Defer/Backoff with TX/RX ownership orthogonal. Idle: at slot boundary and local clear channel send RTS; after RTS wait through next slot for matching CTS, timeout at second boundary. Matching addressed RTS while idle grants CTS next boundary; grant expires after data window. Matching CTS -> DATA next slot; receiver sends ACK after valid DATA; sender consumes pending only on matching ACK; missing CTS/ACK -> bounded retry; ACK loss repeats same DATA identity after new handshake. Wrong/late control never grants access. Foreign RTS received for slot k closes access through slots k+1 and k+2, with k+3 the first eligible boundary if no other reservation or busy condition applies. A foreign CTS received for slot j uses k=j-1 to compute the same terminal boundary as the addressed exchange; foreign DATA protects through conservative ACK slot (derive from observed aligned DATA departure slot only when unambiguous; otherwise defer from local completion through one full slot plus propagation guard); foreign ACK does not shorten any existing reservation; no NACK supported. Treat a completed undecodable in-band busy episode as a conservative local deferral, following the paper's interference treatment. Keep access closed while the episode is active. At its end, use the first slot boundary at or after the observed end as a conservative CTS-slot anchor. End the deferral at the anchor plus 2 + ceil((Dmax+tau_max)/S) slots, merging with any existing later deferral. The terminal boundary itself is eligible if the ordinary access conditions hold. No peer identity is inferred. C0 qualifies the local busy/idle and decode-result signals, coalesces them once per episode after same-tick receive completion, and blocks C1 if the required observation is unavailable. Only local carrier/decoded controls; merge overlapping deferrals by max deadline, never clear unrelated reservation with ACK. In profile without NACK, keep conservative foreign rules; document departures from paper. C2 counts a scheduled RTS attempt once when the MAC commits to the slot, including an RTS that subsequently misses its departure. Waiting for an eligible slot consumes no attempt. At CTS or ACK timeout first resolve any timely success, then terminate on age expiry or retry exhaustion without drawing. If both apply at the same tick, count one age failure. Otherwise choose a uniform integer b in [1,W] once for that retry, with positive integer W. For W=1 use b=1 without drawing. The earliest retry slot is the timeout boundary plus b slots. Apply the same terminal-boundary fit check to that candidate and every later eligible slot. The absolute backoff deadline keeps running through receive and deferral. These retry limits and sampling choices are specific to this profile. C0 verifies tie priority, slot origin, radio switching and exact header/CRC, including cases with multiple controls and priority for CTS. If actual local sensing cannot distinguish required events, block affected release.

Timing oracle with synthetic effective airtimes (not hardware claims): S=1 s, tau_max=.5 s, each control .25 s, actual path .2 s, DATA .8 s, guard .25 s; RTS starts 1 ends 1.25, receiver complete 1.45; CTS starts 2 complete at sender 2.45; DATA starts 3 receiver complete 4.0; ACK starts 4 complete at sender 4.45; timeout boundary 6 (ceil((.8+.5)/1)=2; latest DATA completion/ACK start at 5). For DATA completion at 4-1 tick or exactly 4 assert ACK at 4; at 4+1 tick assert ACK at 5, arrival 5.450000001 when propagation .200000001 s, accepted before timeout at 6. DATA admission closes after the valid frame or, if absent, after the 5 s receive boundary. The receiver reservation and foreign CTS deferral end at 6 s. A DATA completing after 5 is unsupported/late and never acknowledged; with valid bounds it cannot complete after 4.3 s (3+.8+.5). Test late DATA through module event injection, not a valid over-the-air exchange; use real control loss to exercise timeout at 6 and wrong/early/late ACK. For the reference S=1 s exchange reject matching ACK start 3.9 s and accept eligible arrival starts at 4.0 s and 5.5 s, with completion by the terminal boundary. Reject arrival start one tick after 5.5 s. Preserve missing CTS as no DATA at 3. Use deterministic W=1 control (no random draw required), then W>1 fixed seed and record independent first draw; foreign energy during backoff extends deferral but does not reset deadline. Actual fixture uses chosen frame lengths and bitrate to realize airtimes or recalculates a separately approved exact oracle from them; no fake radio delays. Test wrong exchange ID, two simultaneous RTS at sink, half-duplex, late ACK and duplicate suppression. C1a introduces frame format and serializer only with unit vectors; C1 adds reservation behavior with one attempt and terminal failure on timeout; C2 adds retries and backoff. NACK is outside this proposed series. C3–C5 qualify and implement a separate conservative binary tone profile. No nonideal synchronization, packet trains, DACAP or DOTS implied.

### Event arbitration and executable timing fixture

Use `MacProtocolBase` derivative owning one pending upper packet and one received grant, retry counter, current attempt slot and immutable DATA identity. Exchange sequence is DATA identity retained across retries (same src/seq); accept control only in corresponding expected state, receive window and slot. Qualify [`SignalTimeInd` from the receiver](../../src/inet/physicallayer/wireless/common/base/packetlevel/ReceiverBase.cc#L102) at the MAC input. For slot start T, an eligible arrival starts in the closed interval [T,T+tau_max]; completion and half-duplex checks still apply. Determine an RTS slot by that start window, then accept CTS only for slot k+1 and DATA only for slot k+2. ACK arrival start must belong to a slot between k+2+ceil(Dactual/S) and k+2+ceil((Dmax+tau_max)/S), inclusive, where Dactual is the measured duration of the sender's active DATA transmission. Its completed reception must occur by the terminal boundary and before the timer callback there. Check valid start/end tags and refuse phase-inconsistent controls even if addresses and sequence match. With bounded propagation and no deferred control transmission, controls from a completed attempt cannot fall in a later attempt's window. C0 verifies these bounds and requires qualified production timestamps before C1; retain the sequence allocator across stop and crash of the same MAC instance, since peers can still retain its previous transmissions. Refuse wrap and keep reuse of the same address with a replacement MAC outside this profile. At each slot: process completed receive events before timer, addressed matching CTS/DATA/ACK before local send; idle addressed RTS may reserve CTS if no incompatible local/foreign reservation, otherwise ignore. While waiting CTS/ACK or retaining a receiver reservation, do not grant other RTS. Radio must be idle and in the required TX-ready state for each scheduled departure. Transition to WaitCTS only after the actual RTS begins. Arm the receiver's DATA admission window only after its CTS actually begins. Transition the sender to WaitACK only after its DATA actually begins, retaining its on-air duration. A missed slot invalidates that attempt's corresponding receive admission and cannot be made up later. Report a missed RTS once at the CTS deadline and a missed DATA once at the conservative terminal deadline. A missed ACK cannot retract an already accepted delivery. A missed CTS also releases the local grant without admitting DATA. Independent foreign deferral remains in force. Foreign decoded CTS extends deferral by max(existing, foreign conservative end); local busy pauses access but does not reset absolute backoff. At TX end switch RX using existing radio callbacks; no direct remote callbacks. A valid DATA frame with a matching grant is ACKed on first admission. Store the immutable service data unit and EtherType with each bounded history entry keyed by `(sender MAC, exchange sequence)`. With a matching current grant, ACK an exact retained duplicate without a second delivery or expiry refresh. Reject conflicting content under a retained identity without ACK, upper delivery or history change. The cache is not a last-sequence watermark. Retain each entry for maxExchangeAge+tau_max+Dmax after first acceptance, covering all supported retries. Do not refresh on duplicate. Proposed profile `maxExchangeAge=60s`, `maxRetries=3` after the initial attempt, 128 duplicate entries, refuse new DATA delivery/ACK if cache full rather than violate once-only; expire at equality, ordinary stop clears and explicitly limits dedup to lifecycle epoch. Apply the same fit check to the first RTS and every retry. A sender may launch only if that slot's conservative terminal boundary is at or before initial admission + maxExchangeAge. If that boundary would exceed the limit, no later slot can fit and the packet terminates as an age failure. The age limit starts when the MAC takes ownership of the upper packet. Arm its absolute deadline even if continued busy or deferral prevents a launch. At equality, process an eligible ACK before terminal failure on an active exchange. For an unsent packet, release it at the age deadline if the fit check has not already released it.

Executable numerical PHY control: 26 B control MAC incl FCS, 12 B GenericRadio PHY header, bitrate 3200 bps, preamble .155 s gives .25 s control. DATA with 220 B MAC service data unit (IPv4 total length; UDP payload 192 B with 20 B IP and 8 B UDP headers) gives .8 s total (258 B MAC+PHY). Configure the IPv4 interface MTU to 220 B and set `FragmentationReq.dontFragment=true` on each UDP test packet. A 193 B UDP payload then reaches [IPv4 fragmentation handling](../../src/inet/networklayer/ipv4/Ipv4.cc#L983) as a 221 B datagram and must be dropped there without fragmentation ([RFC 791 §3.2](https://www.rfc-editor.org/rfc/rfc791.html#section-3.2)). At the MAC reject an upper service data unit larger than 220 B before requesting a reservation. On reception require DATA to fit both the configured service limit and Dmax before consuming a grant, updating history, delivering or scheduling an ACK. C0 verifies the actual generic transmitter uses these serialized lengths; if not, revise numerical fixture before production. With 300 m path at 1500 m/s use 0.2 s, tau_max=.5 s, S=1 s, guard=.25 s. Use one-tick-adjusted synthetic path delay for edge cases or a separately qualified module timing fixture if exact physical geometry cannot represent the tick. Verify no packet departure during local busy; W=1 no RNG, W>1 fixed stream; when foreign busy overlaps backoff expiry, first eligible slot is later but no redraw. C1a owns format unit vectors only; C1 owns real MAC exchange; C2 adds retry only. Unicast profile/static ARP: broadcast DBR/flooding U8 cannot use this MAC without new separate qualification.

Transition summary (completed RX precedes slot timer): Idle accepts addressed RTS only when no incompatible reservation; otherwise local pending waits. WaitCTS accepts matching CTS in its window, ignores other addressed controls and grants, timeout ends attempt. WaitData opens after CTS departure, accepts matching valid DATA and schedules ACK at the permitted slot for a new frame or exact retained duplicate; wrong DATA ignored, grant expiry releases receiver. WaitACK accepts only matching timely ACK; timeout fails attempt. Backoff uses one sampled deadline, busy defers without redraw, age expiry discards pending. Defer retains reservation until expiry, then reevaluates local work. Radio unavailable at a scheduled departure misses the slot; no unscheduled replacement. Set `macAddressFilter=false` in the qualified acoustic medium fixture so an observer can decode foreign addressed controls. The MAC may use those controls for deferral only and must never deliver their payload. Add a third-radio control where the observer can decode a foreign CTS and verify its local deferral without a remote callback. Isolate a foreign RTS from slot 1 with no later activity and assert no local send at 2 or 3 s and the first eligible send at 4 s. If multiple addressed RTS receptions complete at the same tick, the first valid delivery in simulator event order may claim the one grant; later deliveries cannot replace it. Repeat with reversed insertion order and assert one grant in both cases. Test each event with the real radio path or a labelled module injection.

### Intended scenario

Two environmental sensors want to report through the same buoy. Instead of transmitting immediately as ALOHA would, a reservation MAC first exchanges control packets and sends data when the modeled exchange allows. The cost is extra control airtime; the benefit can be reduced data collisions under contention.

```mermaid
sequenceDiagram
  participant A as Sensor
  participant B as Buoy
  A->>B: Reservation request
  B->>A: Reservation response
  A->>B: Data frame
  Note over A,B: Each arrow has airtime and propagation delay
  B-->>A: ACK at slot 4 or 5
  Note over A: Timeout at slot 6 if no eligible ACK
```

## Execution contract

Apply the [programme execution and integration contract](maritime-u7-u16.md#execution-and-integration-contract) to every commit, including approval, ownership, independent verification, feature isolation and repository rules. Package-specific gates below take precedence over generic examples. Proposed file paths and selectors must be confirmed at the actual checkout; no implementation approval is implied.

## 4. Commit series and verification

### U10-C0 — `plan: qualify Slotted FAMA framing and timing`

**Depends on:** none. **Change / ownership:** Trace queue/radio ownership and MacProtocolBase registration; qualify the specified profile, all actual control frame lengths, slot rules, timers, retry, ACK and failure semantics. Write `doc/project/evidence/model/acoustic/slotted-fama-design.md`.

**Verification and expected result:** Probe serialized control/data packets over actual acoustic radio; independently compute local arrival/departure timeline for a positive exchange and a collision; choose exact seed and event priority.

**Review artifact and scope:** Investigation only; no protocol change.

### U10-C1a — `acoustic: define private reservation frame representation`

**Depends on:** C0 approval. **Change / ownership:** Add typed message fields, registered serializer and unit byte-vector/CRC tests `tests/unit/AcousticFamaFrame_1.test`. No MAC behavior yet; verify round trip, truncation, invalid type or length, and unchanged U4 framing. Independent RTS vector for source 02:00:00:00:00:01, destination 02:00:00:00:00:02 and sequence 1 is `01010200000000010200000000020000000100000000a1163e41` (26 B). Assert FCS 0xa1163e41. Reject a byte-reversed trailer and a header mutation retaining the original trailer. Recompute valid trailers for zero-source and self-addressed negatives so those tests reach address validation. Document frame format in the C0 evidence and reviewer document; no protocol capability claimed until C1. Feature isolated and buildable.

### U10-C1 — `acoustic: add Slotted FAMA reservation exchange`

**Depends on:** C1a. **Change / ownership:** Proposed `src/inet/linklayer/acousticfama/`: MAC, interface and opt-in feature using C1a frame representation. Implement one selected paper exchange with state and timeout.

**Verification and expected result:** `tests/protocol/acousticfama/SlottedFama.test`: successful sender/receiver exchange; control lost, timeout, overlapping control at receiver, overhearer deferral, half-duplex and guard boundaries. Use the numerical oracle above with the 192 B UDP payload. In a separate 193 B run check the IPv4 `PACKET_TOO_BIG` disposition, no fragments and no RTS for that datagram. In a module test bypass IPv4 and offer a 221 B service data unit directly to the MAC. Expect one local size refusal, no pending exchange and no RTS. Follow immediately with a valid 220 B unit and check that it can acquire the next available slot. In a separate receiver module control with a valid grant inject a matching 221 B DATA payload with consistent length and FCS, arrival start at 3.2 s and duration 0.8025 s. Although reception ends before 5 s, expect no ACK, delivery or history insertion. Repeat with 220 B and 0.8 s as the positive control. To isolate the duration guard, keep 220 B and inject a duration one tick above 0.8 s. To isolate the size guard, use 221 B and a duration of 0.8 s. These two synthetic module inputs must both fail admission and are outside the fixed-rate radio fixture. C0 qualifies exact radio representation. Late DATA injection is a module defensive check, not a valid protocol run.

**Review artifact and scope:** Write `slotted-fama.md` with state diagram, before/after, frame overhead and paper mapping.

In the named reservation protocol fixture assert actual control/data lengths and departures 1,2,3, ACK 4 or 5 per boundary fixture, timeout 6, foreign deferral, no ACK after latest DATA arrival, wrong ID and busy/multiple RTS. Force the receiver to miss its CTS slot, then make its radio receive-ready and inject otherwise matching DATA with a valid FCS at the DATA slot. Assert the frame reaches MAC admission and produces no ACK, delivery or history entry. Independently force the sender to miss the DATA slot after receiving CTS, restore receive eligibility, and verify a matching ACK reaches the MAC but cannot complete the attempt. For a packet admitted at t=1 s, hold access until t=56 s in the 1 s slot profile and confirm the attempt ending conservatively at 61 s may start. In a separate fixture hold access through that slot and verify the first candidate at 57 s produces one terminal age failure and no RTS. In a separate real-radio fixture the observer senses a CTS-length in-band episode but cannot decode it. With observed end 2.45 s under the stated 1 s slot profile, assert no new RTS before 7 s and one eligible RTS at 7 s when no other reservation is present. Use a decoded foreign CTS as the control. Reviewer diagrams must use the same deadline oracle.

### U10-C2 — `acoustic: implement Slotted FAMA retry and contention policy`

**Depends on:** C1; C0 retry mapping. **Change / ownership:** Add selected seeded backoff/retry and pending queue handling; do not change unrelated U4 policies.

**Verification and expected result:** `SlottedFamaRetry.test`: first draw and exact resumed slot; retry exhaustion; ACK loss; late control not applied to new exchange; stop/start pending packet and no duplicate transmission.

**Review artifact and scope:** Write `slotted-fama-retry.md` with exact per-attempt state and events.

With no CTS, no unrelated activity, W=1 and first RTS at 1 s, expect RTS starts at 1, 4, 7 and 10 s, CTS timeouts at 3, 6, 9 and 12 s, one retry-exhaustion failure at 12 s and no fifth RTS. With `maxRetries=0` and W>1 expect one failure at 3 s and no backoff draw. With W=4, three retries and the 60 s age limit, force all four CTS timeouts without other activity and assert exactly three backoff draws. Use ACK loss at first valid DATA delivery, same DATA identity on retry, only one sink delivery and two ACK attempts when second exchange succeeds; test expiry of the 60 s packet lifetime, cache full refusal, and keyed-history tests using identities 7 and 8 from the same sender (both delivered once, then retry 7 ACKed without delivery if injected with a valid grant; test that this consumes no new cache slot). Also inject identity 7 with one changed service-data byte and valid FCS after a new valid grant and verify no ACK or delivery and the original history entry remains. Test late ACK completion one tick after the terminal boundary, an ACK starting at that boundary, and a valid ACK that completes exactly at the boundary in a separate control with guard=0, tau_max=0.75 s and control airtime 0.25 s. In that case the last ACK starts at slot 5, arrives at 5.75 s and completes at 6 s. Process that eligible same-tick completion before timeout, backoff while busy and no extra draw. Do not mix optional NACK or T-Lohi.

### U10-C3 — `plan: qualify T-Lohi tone observation model`

**Depends on:** Existing U4 acoustic baseline, independent of FAMA. **Change / ownership:** Read selected T-Lohi paper variant; probe physical observation and independent detector; write `t-lohi-design.md` under acoustic model evidence.

**Verification and expected result:** Two and three tones with known offsets; partially overlapping/unresolved controls, own TX and propagation delay. Define what detector can observe and energy cost.

**Review artifact and scope:** Investigation only; block C4/C5 if required observable cannot be represented.

**Executed evidence:** The native listening fixture checks the
conservative quiet, busy and incomplete round policy at both delay
bounds, with coincident signals, off-band signals and own-transmit
masking. [Detector evidence](../../doc/project/evidence/model/acoustic/t-lohi-design.md#conservative-synchronized-round-policy).

### U10-C4 — `acoustic: add scoped tone observation support`

**Depends on:** C3 approved. **Change / ownership:** Add smallest concrete signal/detector representation; no changes to generic radio API unless independently approved.

**Verification and expected result:** `tests/module/AcousticToneObservation_1.test`: actual arrivals, coincident tones under selected detector rule, off-band, own transmit and data decode isolation; electrical power accounting.

**Review artifact and scope:** Module test; no MAC algorithm yet.

**Executed follow-up:** The production tone port uses independent
dimensional tone and data radios. The [production fixture](../../tests/module/AcousticTonePort_1.test)
checks isolation, observation bounds, own-transmission masking and
synthetic electrical accounting.

### U10-C5 — `acoustic: add selected T-Lohi access protocol`

**Depends on:** C4. **Change / ownership:** Implement approved contender round state, backoff and data transfer; retain one owner of pending packet and timer.

**Verification and expected result:** `tests/protocol/acoustictlohi/TLohi.test`: single contender, competing arrivals, unresolved tones, timeout, fairness/control and lifecycle; exact timings/seed from C3.

**Review artifact and scope:** Write `t-lohi.md` with selected variant, timeline and limitations.

**Implemented variant:** The synchronized binary detector profile
uses the slotted AckingMac framing and sends after a quiet contention
phase. Simultaneous contenders independently back off. The
[design evidence](../../doc/project/evidence/model/acoustic/t-lohi-design.md#production-acoustic-tone-access)
records timing and limitations.

### U10-C6 — `acoustic: compare advanced and baseline MACs`

**Depends on:** C2; C5 optional. **Change / ownership:** Extend showcase using equivalent offered application traffic, geometry, payload, explicit overhead; optional nonideal-clock series only with separate design.

**Verification and expected result:** Run matched seeds over offered load and range; PDR, delay, goodput, airtime, energy and Jain fairness (undefined when denominator zero).

**Review artifact and scope:** No protocol change; docs and analysis.

**Executed follow-up:** The [short-range showcase](../../showcases/acousticfama/README.md#short-range-tone-access)
compares ALOHA, Slotted FAMA and binary tone access with matched
workloads. All 36 runs completed in each build mode. The per-run
summary matched across modes. The original ALOHA and FAMA summary
also reproduced in release.

## 5. Acceptance and closeout

The separate opt-in NACK extension is implemented and verified through
the native radio path. The protected DATA prefix must match an active
grant. The NACK reuses the ACK slot, and sender retries consume the
existing budget with backoff anchored at the original reservation end.
[NACK evidence](../../doc/project/evidence/model/acoustic/t-lohi-design.md).

A modeled reservation uses actual on-air control and data; timeout/retry and receiver-local observations match the explicitly bounded research profile, not full paper ARQ. T-Lohi is added only after tone semantics qualified. U4 MAC configurations remain identical.

**Coverage limits / blockers:** The bounded profile and timing are specified; implementation qualification remains gated; no hidden assumptions about globally synchronized clocks, tone counting or instantaneous controls.

The general detector qualification now includes a same-tick handoff of
two equal-power bursts. One starts as the other ends, with no change in
the observed aggregate power. Counting rising edges therefore misses
one arrival. Future detector work needs an observable that distinguishes
the handoff. The current binary access profile uses busy and incomplete
outcomes to defer without deriving a count. The follow-up fixtures
independently drive coincident, adjacent and stronger single tones
through the production port and MAC. They also compare a masked-only
window with a window that later contains an observable tone.
[Native ambiguity controls](../../tests/protocol/acoustic/tone-round-ambiguity.md) · [Local policy](../../doc/project/evidence/model/acoustic/t-lohi-design.md#ambiguous-rounds-in-the-production-policy).

The offline pilot experiment resolved distinct configured frequencies
in 56 deterministic runs and reproduced ambiguity even with ideal
complex samples when the contenders used the same frequency. A
native fixture now drives a test-local complex mixer with production
radio arrival events and transmit state. The 33 controls at two seed
sets verify bounded detection and ambiguity and locate misses under
frequency offset and a delayed second path in debug and release.
A production detector needs receiver-local complex samples with a
missing-sample mask, epoch, cadence and gain reference, plus pilot
assignment and measured channel, clock, near–far and energy bounds.
[Pilot experiment](../../doc/project/evidence/model/acoustic/t-lohi-design.md#distinct-frequency-pilot-experiment) ·
[Native pilot fixture](../../tests/module/acoustic-pilot-observation.md).

The opt-in native test prototype forwards receiver-local samples to a
separate round consumer. It qualifies timestamps, cadence and gain
normalization, and completes an incomplete round when a sample is
unavailable, invalid or missing. The existing detector reads only
normalized samples. The prototype covers one simulated round before
any MAC integration.

Before approval, review each commit against the design review map and PLR-GROUNDED/SCOPE/DESIGN/VERIFICATION. C0 results must be incorporated into this plan, not held only in chat. Mark core/optional gates completed, blocked or deferred; link actual test and source evidence. Do not declare the entire package complete merely because one scenario runs.
