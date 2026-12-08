# Negotiated VHT aggregate recovery

Two stations associate with the AP on the primary channel. A burst of sixty UDP datagrams causes the production originator to negotiate Compressed Block Ack and forward data in VHT A-MPDUs. The test records the sequences in the first multi-member aggregate from the AP. Feedback and retransmission assertions use those same sequence numbers.

The six runs combine 20 and 80 MHz operation with three reception outcomes.

| Reception outcome | First feedback | Subsequent DATA |
|---|---|---|
| Clean | Immediate bitmap acknowledges all measured sequences. | The receiver delivers all sixty datagrams. |
| Damage inside the second MPDU | Immediate bitmap acknowledges the other measured sequences. | The next aggregate retries the damaged member and the receiver delivers all sixty datagrams. |
| SIG-A failure | The AP sends a BAR and receives an all-clear bitmap for the measured sequences. | The next aggregate retries all measured sequences and the receiver delivers all sixty datagrams. |

The error model targets the received aggregate addressed to the second station. The DATA fault uses the second member's delimiter-derived bounds. The header fault checks the SIG-A decision interval from 20 to 28 µs. A post-run check requires a passing protocol verdict from every run.
