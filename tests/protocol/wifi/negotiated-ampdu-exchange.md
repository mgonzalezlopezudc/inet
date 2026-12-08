# Negotiated VHT aggregate recovery

Two stations associate with the AP on the primary channel. A burst of sixty UDP datagrams causes the production originator to negotiate an immediate 64-entry Compressed Block Ack agreement and forward data in A-MPDUs. The first aggregate from the AP carries three members. The fixture matches feedback to the same addresses, TID and sequence numbers, checks the response bandwidth against the measured exchange and checks delivery of every offered payload identity exactly once.

Twelve runs combine VHT20, VHT80, and fallback HT20 or HT40 with three reception outcomes. The AP stays on its 80 MHz block in both mixed-peer cases.

| Reception outcome | First feedback | Subsequent DATA |
|---|---|---|
| Clean | Immediate bitmap acknowledges all measured sequences. | The receiver delivers all sixty datagrams. |
| Damage inside the second MPDU | Immediate bitmap acknowledges the other measured sequences. | The next aggregate retries the damaged member and the receiver delivers all sixty datagrams. |
| SIG failure | The AP sends a BAR and receives an all-clear bitmap for the measured sequences. | The next aggregate retries all measured sequences and the receiver delivers all sixty datagrams. |

The error model targets the received aggregate addressed to the second station. The DATA fault uses the second member's delimiter-derived bounds. The header fault checks the SIG decision interval from 20 to 28 µs. At VHT80, the AP queues another wide DATA frame on a different TID in the same access category while the measured PPDU is on air. A secondary-channel pulse starts after the measured PPDU. The BAR and explicit bitmap still complete on the primary channel during the pulse. The wide retry and competing DATA wait for the secondary to clear.

Five runs vary where a pulse lands relative to the operating channel. With the VHT80 secondary 20 MHz or secondary 40 MHz occupied, the AP receives a primary-20 aggregate and waits to forward at 80 MHz. HT40 does the same with its secondary occupied. The primary-channel control prevents AP transmission during the pulse. In the VHT20 control, the AP begins its measured aggregate and receives its bitmap while the out-of-channel pulse is still active.

After the clean VHT80 unicast exchange, the first station sends a broadcast. The AP forwards the broadcast as group DATA and the second station receives it in legacy OFDM on primary 20 MHz.

Two further runs repeat the damaged-member case with an HT-only STA at 20 or 40 MHz. After recovery, the STA sends a Normal Ack HT probe on TID 5. The AP receives it at the corresponding width, and the UDP sink on the other station receives the probe.

Two isolated runs offer exactly four datagrams. The destination receives the first datagram before the AP transmits the other three together. In the VHT80 damaged-member run, the retry is a one-member A-MPDU containing only the missing sequence, with Retry set and EOF/Tag clear. In the HT40 failed-header run, the AP sends a primary-20 BAR with an empty pending queue and only the three measured MPDUs retained in progress. The retry contains all three. Both runs verify the bitmap and delivery of each of the four datagrams exactly once. A post-run check requires a passing protocol verdict from all 21 runs.
