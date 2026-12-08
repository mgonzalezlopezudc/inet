# Static VHT RTS and CTS

A station associates with an AP on the 80 MHz block centered on channel 42 and sends a datagram large enough to require RTS. The fixture checks the transmitted bandwidth-signaling address and FCS, the 80 MHz indication and the AP's secondary idle history. It observes a normalized CTS receiver address, 24 Mb/s per copy, 28 µs airtime, and a Duration/ID reduction of 44 µs including SIFS.

The second run changes the first CTS's PHY width to 20 MHz while preserving its address, timing and MAC bytes. The next transmission must be another RTS. DATA proceeds after the next, correctly wide CTS.

In the third run, a secondary-channel pulse near the AP ends less than one PIFS before the AP starts receiving the first RTS. The AP receives a valid 80 MHz RTS and its PHY reports the busy secondary history. The station receives no CTS for that RTS and retries after the pulse clears. The AP then returns an 80 MHz CTS and the datagram is delivered.
