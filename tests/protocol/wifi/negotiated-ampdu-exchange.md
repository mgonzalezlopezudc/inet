# Negotiated VHT aggregate recovery

Two stations associate with the AP on the primary channel. A burst of sixty UDP datagrams causes the production originator to negotiate Compressed Block Ack and forward data in A-MPDUs. The test records the format, width, checksums and sequences in the first multi-member aggregate from the AP. Feedback and retransmission assertions use those same sequence numbers.

Twelve runs combine VHT20, VHT80, and fallback HT20 or HT40 with three reception outcomes. The AP stays on its 80 MHz block in both mixed-peer cases.

| Reception outcome | First feedback | Subsequent DATA |
|---|---|---|
| Clean | Immediate bitmap acknowledges all measured sequences. | The receiver delivers all sixty datagrams. |
| Damage inside the second MPDU | Immediate bitmap acknowledges the other measured sequences. | The next aggregate retries the damaged member and the receiver delivers all sixty datagrams. |
| SIG failure | The AP sends a BAR and receives an all-clear bitmap for the measured sequences. | The next aggregate retries all measured sequences and the receiver delivers all sixty datagrams. |

The error model targets the received aggregate addressed to the second station. The DATA fault uses the second member's delimiter-derived bounds. The header fault checks the SIG decision interval from 20 to 28 µs.

The thirteenth run puts a signal on the secondary 20 MHz channel. The AP receives a primary-20 aggregate while the signal is present. It waits to forward DATA at 80 MHz, then delivers all sixty datagrams. A post-run check requires a passing protocol verdict from every run.
