# CAN XL ACK timing

The [protocol test](Iso11898XlAckTiming.test) exercises ISO 11898-1:2024 Clauses 6.6.12.6 and 6.6.15.3. A receiver that checks the frame successfully drives a nominal-bit ACK after DAS and AH2 on its local clock. The transmitter samples the propagated pulses at 75% of its 2 µs ACK slot. With error signalling enabled, a dominant ACK delimiter sample is a bit error at the transmitter. With error signalling disabled, frame validity is determined at the ACK slot.

| Setup | Expected result |
| --- | --- |
| One receiver at 149 m, error signalling disabled | ACK arrives 10 ns before the sample. Delivery occurs at the end of the ACK slot. |
| One receiver at 151 m | ACK arrives 10 ns after the sample. The transmitter raises an ACK error at the slot boundary. |
| One restricted receiver at 2 Mbit/s on a 10 Mbit/s XL data phase | The receiver rejects the frame and withholds ACK. The transmitter raises an ACK error at the slot boundary. |
| Two receivers at 10 m and 170 m, error signalling enabled | The ACK sample is dominant and the later pulse also dominates the delimiter sample. The transmitter raises a bit error after the delimiter. |

The test uses 500 kbit/s nominal timing and 200 million meters per second propagation speed. [Receiver trailer sampling](can-receiver-trailer-sampling.md) additionally checks each receiver's ACK delimiter and EOF, including receiver protocol exceptions after a valid ACK with error signalling disabled.
