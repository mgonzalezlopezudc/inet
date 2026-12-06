# ITS position and time adapter

GeoNetworking, CAM and DENM need a common source of geographic position and ITS time. The adapter samples the station's mobility in scene coordinates, converts through the configured geographic coordinate system and adds elapsed whole milliseconds to the configured ITS epoch. The parent provides those inputs as independent simulation facilities.

In `ItsPosition.test`, a stationary module at the scene origin has latitude 42° N and longitude 8° W. At 21.5 ms the fixture reads the adapter through its production query, expects ITS timestamp 710000001255 ms and checks that converting the geographic result back yields the original scene position. The fixture uses run 0, seed set 0 and a 50 ms simulation limit. The GeoNetworking SHB fixture separately verifies the 32-bit on-wire wrap.

The same sample checks two conversions. The spatial branch must round-trip to the starting coordinates. The time branch must discard the fractional millisecond before adding the epoch. [ItsPosition.test](ItsPosition.test)

```mermaid
flowchart TB
    sample[Sample at simulation time 21.5 ms]
    sample --> scene[Scene origin 0, 0, 0]
    scene -->|To geographic coordinates| geo[42° N, 8° W]
    geo -->|Back to scene coordinates| origin[Scene origin 0, 0, 0]
    sample -->|Take whole milliseconds| elapsed[21 ms elapsed]
    elapsed -->|Add ITS epoch| its[710000001255 ms ITS time]
```
