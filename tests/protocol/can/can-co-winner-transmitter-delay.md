# CAN transmitter delay compensation for simultaneous transmitters

For simultaneous arbitration winners with identical bits and common transmit timing, each PHY supplies its own data-phase bit error indication. Each transmitter calculates its secondary sample point from its own loop delay and configured offset. The bus processes the earliest indications together. An active error flag aborts the shared frame. A passive transmitter reports its own error and drops out while a surviving transmitter can continue.

| Setup in the [protocol test](Iso11898CoWinnerTransmitterDelay.test) | Observation |
| --- | --- |
| FD transmitters with 125 ns and 625 ns loop delays and compensation enabled | Both complete the frame. The receiver gets one frame. |
| Same FD transmitters with compensation disabled on the 625 ns loop | The second transmitter detects a bit error at 34.5 µs after SOF and drives an active error flag. The first transmitter fails without reporting a local detection. |
| XL transmitters with 75 ns and 187.5 ns loop delays, with the second error-passive and uncompensated | The second reports a passive bit error 36.3 µs after SOF and its TEC rises from 128 to 136. The first completes and the receiver gets the frame. |

The local feedback model uses constant loop delay and prescaler one. For co-winners, it uses their common transmitted waveform. Cases with different transmitted bits or bit boundaries remain outside simultaneous-transmitter delay compensation.
