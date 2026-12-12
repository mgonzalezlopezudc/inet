# Classical CAN ACK timing

`CanBus.enableAckTiming` enables receiver-clock ACK timing for Classical CAN frames with one transmitter. It uses exact frame timing and each PHY's nominal bit timing. After a successful CRC and CRC delimiter check, the receiver drives ACK for one local bit. The bus applies the configured cable delay in both directions. The transmitter accepts ACK if an eligible receiver's dominant pulse covers its nominal sample point. If it samples recessive, the existing ACK error path starts the error flag at the next bit.

The [protocol test](Iso11898ClassicalAckTiming.test) uses 500 kbit/s, sixteen time quanta per bit and a propagation speed of 200 million meters per second. The transmitter samples at 75% of the 2 µs ACK bit, or 1,500 ns after the slot starts.

| Link | Round-trip delay | Expected result |
| --- | ---: | --- |
| 149 m, timed ACK | 1,490 ns | The sample is dominant. The receiver gets the frame and the transmitter completes successfully. |
| 151 m, timed ACK | 1,510 ns | The sample is recessive. At the end of the slot, the transmitter's TEC rises by eight and the frame is discarded. |
| 151 m, aggregate ACK | 1,510 ns | The eligible receiver supplies aggregate ACK and the frame completes. |

The test leaves the independent analytical propagation budget check off. [CAN FD ACK timing](can-fd-ack-timing.md) and [CAN XL ACK timing](can-xl-ack-timing.md) use the same flag with their format-specific rules. [Simultaneous transmitters](can-co-winner-ack-timing.md) each sample ACK on their own nominal clock. [Receiver trailer sampling](can-receiver-trailer-sampling.md) additionally checks the delimiter and EOF at each receiver.
