# Classical CAN nominal-rate sampling

[Iso11898NominalSampling.test](Iso11898NominalSampling.test) exercises ISO 11898-1:2024 Clauses 7.3.2 and 7.3.5. It sends the same stuffed Classical data frame, identifier `0x010` with eight zero bytes, at 500 kbit/s on three isolated links. On each link the receiver is the sole source of ACK.

```mermaid
flowchart LR
    Sender["500 kbit/s transmitter"] --> Bus["Classical CAN bus"]
    Bus --> Receiver["Receiver with local bit timing"]
    Receiver -->|ACK or error flag| Bus
```

| Receiver clock | Synchronization jump width | Required observation |
| --- | --- | --- |
| 500 kbit/s | 2 quanta | Receive the frame and acknowledge it |
| 492 kbit/s | 2 quanta | Resynchronize on the frame's qualifying edges, receive it, and acknowledge it |
| 492 kbit/s | 1 quantum | Detect an error in the sampled frame, increment REC, and withhold delivery and ACK |

Both receivers at 492 kbit/s have the same segments and sample point. This deliberately stresses this wire pattern at a 1.6% difference in configured bit rates. Acceptance of that case gives no general oscillator-tolerance guarantee.

The old equality check rejects both 492 kbit/s receivers 2 µs after SOF. The sampled path delivers the matching and two-quantum frames 246 µs after SOF, at the bus's receiver validation event. With one quantum, the first incorrect sample is bit 46 and the first stuffing violation is bit 104, using zero-based wire-bit indices. Counting local bit boundaries places the start of the active error flag 212.526209 µs after SOF. Both counter changes are checked at that boundary.

Enable the path with `CanBus.enableNominalSampling` and `CanPhy.enableBitTimingCheck` on each participating receiver. Use exact Classical CAN stuffing. The receiver aligns its local quantum grid at SOF, applies at most one qualifying recessive-to-dominant correction between samples, and limits each correction by SJW. The received bits go through the Classical form, stuffing and CRC checks. The protocol case observes delivery and the controller's error counters.

The shared bus continues to arbitrate and aggregate ACK as frame events. The optional cable budget is still analytical. This fixture leaves FD and XL transitions, transmitter delay compensation and per-node ACK pulse timing for follow-up tests.

Verification used the debug INET library with OMNeT++ 6.4, run 0, seed set 0 and picosecond simulation resolution. All 26 CAN protocol cases and three CAN unit cases passed. Swapping the two jump-width settings in separate control runs produced the expected assertion failures. Nine paired CAN showcases with nominal sampling disabled produced identical scalar records.
