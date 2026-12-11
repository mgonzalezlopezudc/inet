# Source selection between optical and acoustic observation links

[MarineMultiBearerOptical.test](MarineMultiBearerOptical.test) uses one production `MarineObservationSource` and one final `MarineObservationSink`. Each host has an optical interface on `10.0.0.0/24` and an acoustic interface on `10.0.1.0/24`. They are 10 m apart. The configured optical opportunity is [2,4) s.

The source enables selection by configuring distinct `opticalInterface` and `acousticInterface` names, the `opticalDestAddress` and the `opticalAvailability` intervals. The existing `localAddress` and `destAddress` supply the acoustic addresses. Both bearers use the configured UDP ports. The source selects from local interface state, carrier and current IPv4 MTU. It attaches the selected interface ID and source IPv4 address to the packet and sets Don't Fragment. It checks the optical opportunity at the generation tick. The scheduler has no input from pointing, received power or delivery.

| Generation time | Application bytes | Sink optical heading | Expected egress | Unique sink receipts |
|---|---:|---:|---|---:|
| 2 s | 29 | 180° | Optical | 1 |
| 1.999999999 s | 29 | 180° | Acoustic | 1 |
| 4 s | 29 | 180° | Acoustic | 1 |
| 2 s | 29 | 0° | Optical | 0 |
| 2 s | 30 | 180° | Acoustic | 1 |
| 2 s | 31 | 180° | Local refusal | 0 |

Both IPv4 paths carry the 23 B observation header, 8 B UDP header and 20 B IPv4 header. The 80 B optical MTU fits 29 B of observation payload. The 81 B acoustic MTU fits 30 B. Adding the 23 B AckingMac header and 12 B GenericRadio PHY header gives 115 B and 116 B for the exercised on-air frame sizes. The observer checks actual transmitting radios, IPv4 addresses, the DF flag, fragment state and complete observation bytes. In the misaligned case there is one optical departure and no acoustic departure. The refusal case records one generated identity in the recorder and has zero departures.
