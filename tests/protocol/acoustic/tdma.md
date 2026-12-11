# Static ideal-clock acoustic TDMA

[U4-C3b](../../../plan/pending/u4-acoustic-networking.md#u4-c3b--acoustic-add-static-ideal-clock-tdma)
adds `AcousticTdmaMac` and `AcousticTdmaInterface`.
[AcousticTdma.test](AcousticTdma.test) exercises them with the production
acoustic IPv4/UDP stack.

Slotted ALOHA offers every global boundary to every interface. Static TDMA
requires each interface to use its assigned residue in the repeating cycle.
The TDMA MAC advances a pending packet's candidate index to the next
assigned slot. An interface keeps at most one candidate timer and pulls a
new packet after radio completion and receiver-mode restoration. The MAC
checks the configured airtime bound at initialization and drops a queued
MAC input above the declared MTU before sending it to the radio.

The test uses 2 s slots and a 2 s epoch. Each transmitter sends a 49-byte
UDP payload that fills the 77-byte IPv4 MTU. The radio transmits 112 bytes
plus the 0.1 s preamble for 0.996 s of airtime. The guard is 0.5 s.

```text
symmetric geometry       2 s              4 s              6 s
sender A, slot 0         TX ── 2.996                       TX ── 6.996
sender B, slot 1                          TX ── 4.996
sink receipt                  3.096            5.096            7.096

asymmetric geometry    A TX 2 s                             B TX 4 s
A at sink                              [3.600 ─────────────── 4.596)
B at sink                                         [4.100 ─────────────── 5.096)
overlap                                           [4.100 ──── 4.596)
```

| Runs | Stimulus | Observations |
|---|---|---|
| 0, 1 | Queue two datagrams at A and one at B before their assigned slots or exactly at the assigned boundaries | A departs at 2 and 6 s. B departs at 4 s. At 150 m each reception starts 0.1 s after departure. All three UDP payloads reach the sink at the times shown. |
| 2 | Move A to 2400 m from the sink and leave B at 150 m | A and B retain their assigned departure times. The medium reports both arrival intervals. The sink records an incorrectly received frame at 4.596 s and delivers zero UDP payloads. |
| 3, 4 | In the asymmetric geometry, send A's datagram to B and let B start receiving at 3.7 s | With pending output, B transmits in its 4 s slot and the inbound datagram fails to reach its UDP sink. With B's queue empty, B delivers the same inbound datagram at 4.696 s. |
| 5 | Place a 78-byte MAC input in A's queue between two valid UDP datagrams | A drops the oversized input with `PACKET_TOO_BIG` at 2.996 s. A still sends the two valid datagrams at 2 and 6 s, and all three valid datagrams across both senders reach the sink. |

The asymmetric case shows where the source slot guard stops providing
separation. Propagation shifts the signals by 1.6 s and 0.1 s respectively.
The receive threshold acts on their actual overlap. B's transmitter power
in the fixture is 10 nW, compared with A's 1 µW.

The TDMA cases in
[AcousticSlotConfiguration_1.test](../../module/AcousticSlotConfiguration_1.test)
reject an out-of-range slot index and a configured maximum frame that would
exceed the allotted airtime. The slot unit test checks adjacent ticks and
assigned-index overflow. The implemented profile models static assignment and
an ideal clock. Its verification covers normal operation in these fixed
geometries. See the [verification record](../../../doc/project/evidence/model/acoustic/slotted-access-design.md#implementation-verification)
for build and run details.
