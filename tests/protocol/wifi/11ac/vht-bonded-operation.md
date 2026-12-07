# VHT80 infrastructure delivery

The AP uses the 80 MHz block centered on channel 42. The stations scan and associate on primary channel 36 and apply the advertised block after association. A UDP datagram crosses the AP on its way from one station to the other.

The fixture checks the primary-20 Association Response, then checks the PHY format, 80 MHz width, one spatial stream, long guard interval and MCS 7 on the received uplink and downlink. The first delimiter identifies each PSDU as a VHT single MPDU. The UDP delivery completes the test.
