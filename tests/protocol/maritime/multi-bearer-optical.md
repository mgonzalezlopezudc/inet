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

## Interface availability during an optical opportunity

The final case offers three 29 B observations inside the same optical
window. The fixture updates the source's real `NetworkInterface` state
and carrier flags. Both paths remain geometrically aligned, and their
MTUs accommodate all three offers.

| Sequence | Generation | Optical interface | Acoustic interface | Outcome |
|---|---:|---|---|---|
| 0 | 2 s | Down since 1.9 s | Up with carrier | Acoustic departure and receipt |
| 1 | 2.75 s | Down | Up, carrier lost at 2.5 s | Local refusal and zero departures |
| 2 | 3.5 s | Up with carrier since 3.25 s | Up without carrier | Optical departure and receipt |

```mermaid
sequenceDiagram
    participant S as Observation source
    participant O as Optical interface
    participant A as Acoustic interface
    participant R as Shore sink
    Note over O: Down at 1.9 s
    S->>A: Sequence 0 at 2 s
    A->>R: Acoustic delivery
    Note over A: Carrier lost at 2.5 s
    Note over S: Refuse sequence 1 at 2.75 s
    Note over O: Up with carrier at 3.25 s
    S->>O: Sequence 2 at 3.5 s
    O->>R: Optical delivery
```

The probe checks local interface flags at generation and identifies
each radio departure and sink receipt by the complete observation
bytes. Debug and release both passed all seven cases. The final recorder
reports three generated records, one refusal and two unique receipts.
