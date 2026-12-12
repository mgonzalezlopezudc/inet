# CAN ACK timing for simultaneous transmitters

When simultaneous arbitration winners encode the same bits on common bit boundaries, `CanBus.enableAckTiming` samples the propagated ACK pulse on each transmitter's nominal clock. A winner that detects an ACK error reports it at the end of its slot. Its active error flag aborts the shared frame. A winner that cannot drive an active flag drops out while a surviving transmitter can complete. The model uses a common transmit waveform and existing error flag superposition.

| Setup in the [protocol test](Iso11898CoWinnerAckTiming.test) | Observation |
| --- | --- |
| Aggregate control with unequal distances | Both transmitters complete and the receiver gets one frame. |
| Classical CAN with a 149 m receiver link and different sample points | Each transmitter samples dominant and succeeds. |
| Classical CAN with one transmitter sampling at 68.75% | It misses the pulse and detects an ACK error. The other transmitter experiences the shared error flag and does not complete. |
| CAN FD with ACK arrival 10 ns before one sample and 15 ns after the other | The second transmitter uses the additional slot. Both complete one nominal bit later. |
| CAN XL with error signalling disabled | The transmitter that misses ACK drops out. Its peer completes and the receiver delivers once. |

Co-winners with different wire timing use the aggregate ACK path. Receiver trailer sampling still applies to frames that start with one transmitter.
