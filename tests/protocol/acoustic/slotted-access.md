# Ideal-clock slotted ALOHA

[U4-C3](../../../plan/pending/u4-acoustic-networking.md#u4-c3--acoustic-add-ideal-clock-slotted-aloha) adds
`AcousticSlottedAlohaMac` and `AcousticSlottedAlohaInterface`.
[AcousticSlottedAccess.test](AcousticSlottedAccess.test) drives them through
real IPv4 and UDP hosts on the dimensional acoustic medium.

The existing no-ACK AckingMac acquires and transmits a frame as soon as the
queue supplies it and the radio is free. The earlier
[callback probes](../../../doc/project/evidence/model/acoustic/slotted-access-design.md#queue-and-completion-probe)
recorded immediate transmission after a synchronous pull from both queue and
radio-completion events. A common time-slot comparison needs a different
decision point even though it can use the same frame and receive path.

The slotted MAC holds one acquired packet and arms an access timer for the next
eligible integer-tick boundary. The timer follows ordinary priority-zero
events and records the evaluated slot before accessing the radio or drawing a
random value. A later same-tick callback cannot reopen that slot. A completed
transmission releases the acquired packet and restores receiver mode before
acquiring another. The queue retains the backlog. The diagram shows the
priority-sensitive case at the first opportunity with a second packet queued at
the same time.

```text
At 2.000 s, ordinary queue priority     push #2 → slot #0 → TX #1
At 2.000 s, late queue priority         slot #0 → TX #1 → push #2

Both orders                            2.732 s TX #1 completes and MAC pulls #2
                                       4.000 s slot #1 → TX #2
```

In the completion-tie cases the slot is 0.732 s and guard is zero. The first
TX ends exactly at the next boundary. One run queues the second datagram one
tick before completion. The other injects the second datagram at that
timestamp through a priority-two application event after completion. The
test observes one pull and one departure at 2.732 s in each case.

| Runs | Stimulus | Observations |
|---|---|---|
| 0, 2 | Queue before the epoch or at an unevaluated boundary, with probability 1 | Run 0 departs at 2 and 4 s. Run 2 pushes and departs at 2 s. The sink delivers each datagram 0.832 s after departure. Both runs use zero MAC RNG draws. |
| 1 | Queue two datagrams with probability 0 | One MAC pull leaves a retained packet and one in the queue. The access timer stays disarmed. There are no evaluated slots, RNG draws, transmissions or deliveries. |
| 3 | Queue before the epoch with probability 0.5 and seed 4 on MAC RNG 1 | The first three draws reject slots at 2, 4 and 6 s. The fourth draw accepts the 8 s slot. The sink receives one datagram at 8.832 s. |
| 4, 5 | Queue a second datagram at 2 s before or after the first slot decision | The observer records opposite push/TX orderings. Both runs depart once at 2 s and once at 4 s with no RNG draws. |
| 6, 7 | Queue a second datagram before or after the 2.732 s completion event | Both runs depart at 2 and 2.732 s, complete at 2.732 and 3.464 s and deliver at 2.832 and 3.564 s. |
| 8, 9 | A peer transmits at 1.6 s and the source starts receiving at 1.7 s | Run 8 transmits at 2 s and interrupts the local reception. Run 9 sets probability 0 and delivers the peer datagram locally at 2.432 s. |
| 10 | The radio probe starts a valid frame at 1.8 s ahead of the source's 2 s access decision | The channel-independent local TX-state check skips the occupied boundary without a draw. Seed 1 supplies one accepted draw at 4 s. The pending datagram reaches the sink at 4.832 s. |

The tests serialize the 79-byte radio frame. They check its 0.732 s airtime
and check the delivered 16-byte UDP payload at the application. The local
test MAC subclass exposes retained packet and timer state. The local test
application changes only self-message priority. The radio probe occupies
the radio through its existing transmission path solely to reach the busy
decision check.

[AcousticSlotTiming_1.test](../../unit/AcousticSlotTiming_1.test) checks
integer tick arithmetic, exact and adjacent ticks, used slots, TDMA
congruence, invalid input and overflow. The slotted cases in
[AcousticSlotConfiguration_1.test](../../module/AcousticSlotConfiguration_1.test)
exercise parameter rejection through production initialization.

These are ideal simulation-clock access semantics for a half-duplex modem.
Synchronization, acknowledgements, retry, and lifecycle restart remain
outside the demonstrated contract. See the [verification record](../../../doc/project/evidence/model/acoustic/slotted-access-design.md#implementation-verification)
for build and run details.
