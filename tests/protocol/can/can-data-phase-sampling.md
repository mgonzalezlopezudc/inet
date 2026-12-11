# CAN FD and XL receiver sampling

[Iso11898DataPhaseSampling.test](Iso11898DataPhaseSampling.test) sends eight-byte data frames across isolated two-node links. The receiver is the sole source of ACK. The test uses ISO 11898-1:2024 Clauses 6.6.11.3, 6.6.11.5, 6.6.12.3, 6.6.12.5, 6.6.12.6, 7.3.2 and 7.3.5.

```mermaid
flowchart LR
    Sender["Transmitter with nominal and data bit timing"] --> Bus["Stuffed frame with timed edges"]
    Bus --> Receiver["Receiver with a separate quantum clock"]
    Receiver -->|ACK or error flag| Bus
```

| Frame | Transmitter data rate | Receiver timing | Required outcome |
| --- | --- | --- | --- |
| FEFF with BRS | 2 Mbit/s | 1.99 Mbit/s and a 68.75% data sample point | Accept the frame and acknowledge it |
| FBFF with BRS | 2 Mbit/s | 4 Mbit/s | Detect a sampled error after BRS and withhold ACK and delivery |
| XLFF | 10 Mbit/s | 10.1 Mbit/s and a 501 kbit/s nominal clock | Accept the frame and acknowledge it |
| XLFF | 10 Mbit/s | 2 Mbit/s | Detect a sampled error after ADS and withhold ACK and delivery |

With the earlier analytical check, differing bit rates are rejected as a form error. The sampled path instead evaluates the received levels against the encoded waveform. FD switches at the receiver's sample points in BRS and the CRC delimiter. XL switches at the boundaries before DH1 and DAH, and uses the DL1 and AL1 edges to re-align the receiver. The [frame vectors](../../unit/CanFrameVectors_1.test) separately check the transmitted durations of these transition bits.

Use exact stuffing, enable `CanBus.enableNominalSampling` and enable `CanPhy.enableBitTimingCheck` at participating receivers. FD transmitters with BRS use `sampleAlignedBrs`. The current receiver reuses the configured quantum count in the data phase. The FD data sample point is rounded to a local quantum, and the data-phase correction is limited by the resulting segment lengths.

The bus still aggregates ACK and schedules error flags as frame events. The sampler follows the packet's known format and field boundaries. Per-node ACK pulse timing, transceiver-mode delays, PWM and transmitter delay compensation require further physical-layer work.

Verification used the debug INET library with OMNeT++ 6.4, run 0, seed set 0 and picosecond simulation resolution. The FD mismatch raised its error flag 36.125 µs after SOF, and the XL mismatch raised its flag after 36.5 µs. Increasing the accepting FD receiver's rate to 4 Mbit/s and restoring the failing XL receiver to 10 Mbit/s triggered the expected assertion failures in separate controls. All 27 CAN protocol cases and three CAN unit cases passed. Nine paired showcase runs with sampling disabled produced identical scalar records.
