# CAN FD ACK timing

The [protocol test](Iso11898FdAckTiming.test) uses a switched-rate FBFF frame at 500 kbit/s nominal and 2 Mbit/s data rate. Each receiver finishes the CRC delimiter on its local timing, then drives a one-bit dominant ACK. The transmitter samples the sum of the propagated receiver pulses on its nominal clock. ISO 11898-1:2024 Clauses 6.6.11.5 and 6.6.11.6 allow a second recessive CRC delimiter bit and two sampled dominant ACK bits.

| Round-trip delays | Samples starting at the nominal ACK slot | Expected result |
| --- | --- | --- |
| 1,490 ns | dominant, recessive | ACK and delimiter accepted at the normal frame length. |
| 1,510 ns | recessive, dominant, recessive | Second CRC delimiter bit accepted. EOF and intermission move one nominal bit later. |
| 100 ns and 1,700 ns | dominant, dominant, recessive | Both ACK bits accepted. EOF and intermission move one nominal bit later. |
| 3,510 ns | recessive, recessive | ACK error at the end of the second slot. |
| 100 ns, 1,700 ns and 3,600 ns | dominant, dominant, dominant | The third dominant sample triggers a transmitter bit error. |

The first sample is 1,500 ns into the nominal ACK slot. Each additional sample is 2,000 ns later. The fixture leaves the independent analytical propagation budget check off. The test checks receiver delivery, transmitter completion and TEC.
