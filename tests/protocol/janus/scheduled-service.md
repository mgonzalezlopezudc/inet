# JANUS single-repeat sender scheduling

U1-C4 · `JanusMac: implement supported sender scheduling service` · [Protocol fixture](JanusScheduledService.test)

Set `singleRepeatService=true` on a `JanusMac` with fixed background sensing and the original JANUS band. Queue a valid 64-bit baseline carrying `JanusScheduleReq` and Annex C repeat index 35. Give it a new nonzero ID. Queue a second baseline with the same ID, the follow-up role, the schedule flag cleared, and the same observation fields. The [approved service contract](../../../doc/project/evidence/model/janus/scheduling-design.md) specifies the local metadata, field values and radio timing. The request tag is local to the MAC. The default configuration uses the existing access path.

Edition A Version 1 supplies the repeat field and interval table. A decoded announcement makes the corresponding slot busy at a peer. The simulator service supplies the application lifetime and exact departure policy. On the parent, a peer could already predict this occupancy. The originating MAC did not arm a future departure. C4 starts the appointment from the underlying radio's confirmed announcement start and shares the existing sensing rules and observation timer. A second timer handles preparation and the deadline. The MAC consumes the appointment after one terminal outcome. [ANEP-87 Table I](https://jedi-sec.us/downloads/MISC_PDF/ANEP-87%20EDA%20V1%20E.pdf#page=17), [§2.2](https://jedi-sec.us/downloads/MISC_PDF/ANEP-87%20EDA%20V1%20E.pdf#page=24), [Annex C](https://jedi-sec.us/downloads/MISC_PDF/ANEP-87%20EDA%20V1%20E.pdf#page=35)

```mermaid
sequenceDiagram
    participant Q as Sender FIFO
    participant M as Sender MAC
    participant R as Sender radio
    participant P as Peer 150 m away
    Q->>M: Announcement queued at 0 s
    M->>R: Ordinary access starts TX at 2.2 s
    R-->>P: Announcement arrives at 2.3–3.4 s
    Note over P: Predict occupancy over [12.3, 13.4) s
    Q-->>M: Follow-up available at head
    Note over M: Sense from 10.0 s through 12.2 s
    Note over M: Final +1 observation precedes the +2 deadline
    M->>R: Send once at 12.2 s if eligible
    R-->>P: Follow-up arrives at 12.3–13.4 s
```

In the fixture, seed 0, a 1 ns clock and fixed geometry give an exact 100 ms propagation delay between the sender and peer. The fixture injects full packets into the real FIFO and asserts radio departure times, reception start timestamps carried by delivered packets, on-air schedule bits and CRC, and MAC terminal outcomes. Case numbers below are OMNeT++ run numbers.

| Runs | Stimulus and expected result |
|---|---|
| 0, 1, 22 | The follow-up reaches the FIFO early, at ordinary event priority on the deadline, or 1 ns before it. Each departs at 12.2 s and arrives at 12.3 s. It carries the same 26-bit observation and clears the schedule fields. Only the original announces an interval. |
| 2, 3, 9 | Late, absent and wrong-ID follow-ups produce one missing outcome at 12.2 s. The late and wrong-ID packets drop, as does a reused announcement ID. In run 3 a peer queues an ordinary packet and departs at 22.3 s with no inherited second occupancy interval. |
| 4, 17–19 | Interference in the last sensing window causes expiration. A separate interferer ends at 11.1 s or 1 ns later, so the final busy observation ends at 11.1 s or 11.2 s. The first leaves exactly the 1.1 s guard and permits departure. The second expires. A below-threshold reservation decoded at 12.2 s still blocks the prospective departure interval. |
| 5–8 | A visible emergency before or at the deadline cancels the follow-up. An emergency queued 1 ns after a successful departure waits until 13.3 s. One queued early behind the held follow-up also waits until 13.3 s. |
| 10, 11 | An ordinary transmission ends at the 10 s preparation instant. Sensing starts when the head is the held follow-up. When the TX-end callback takes another ordinary packet synchronously, the appointment expires as unavailable and that ordinary packet retains access. |
| 12–14 | Drive a peer access attempt whose candidate ends at the predicted interval start, starts at its start, or reaches the interval end. The first candidate can depart at 11.2 s. The other cases retain busy observations through the window ending at 13.4 s, show a clear window ending at 13.5 s, and depart later under ordinary contention. |
| 15, 16, 20, 21, 23 | Reject invalid CRC, protocol, interval encoding, orphan follow-up and unrepresentable deadline without emitting an announcement. With the opt-in disabled a tagged announcement goes through ordinary access with no local outcome. Teardown runs with deadline and observation pending. Loss of RX during preparation expires the appointment and releases the stale follower when reception mode resumes. |

The existing [access fixture](JanusIdleAccess.test) verifies receiver occupancy and emergency bypass on the parent. The sender fixture needs the new request metadata, outcome signal and opt-in parameter, so the full test requires C4. Its default-off case verifies the ordinary path on the child. The service models awake stations, a fixed band and a FIFO provider. Annex B sender reservations, cargo and other PHY profiles have separate requirements.

All 24 runs passed with the debug build. The release fixture completed the same 24 runs, including a direct run with signal validation enabled. An additional startup probe set the sender's background estimation to adaptive and verified rejection by the production configuration check. The [verification record](../../../doc/project/evidence/model/janus/results.md#single-repeat-sender-service) lists the controls.

```sh
opp_run_protocol_tests --load . -p inet --no-build -m debug -w '^tests/protocol/janus$'
```
