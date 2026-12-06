# Basic showcase trace comparison

The basic showcase binds two predefined INET Wi-Fi hosts to SUMO vehicles
`lead` and `follow`. Both travel east on a straight road. The lead car is
faster, so the first broadcast is sent while the cars are close together
and the second after they have separated. The checker reads standalone SUMO
floating car data (FCD) and one or more INET event logs.
[check-showcase.py](check-showcase.py) · [Showcase configuration](../../../showcases/mobility/sumo/basic/omnetpp.ini)

```mermaid
flowchart LR
    R["Two-car SUMO fixture"] --> S["Standalone SUMO"]
    R --> T["INET with TraCI"]
    R --> E["INET with embedded SUMO"]
    S -->|"FCD positions and headings"| C["Trace checker"]
    T -->|"Traffic and packet records"| C
    E -->|"Traffic and packet records"| C
```

## Traffic and pose assertions

- The fixture uses SUMO seed 42 and INET seed set 0. INET must publish
  210 ticks from 100 ms through 21 s. Both vehicles depart on the first
  tick and neither arrives before the run ends.
- The first FCD timestamp is 0 s, and the first INET departure is at 100 ms.
  The checker aligns the traces at those records, then compares both
  vehicles at every tick. It allows 1 cm of position error and 0.1° of yaw
  error after converting SUMO's heading to INET yaw with `90° − heading`.
  The first INET pose for `lead` must be exactly `(20, 10, 0)` m.
- When given additional logs, the checker requires equality of the ordered
  traffic and packet records it extracts. CI supplies one log per backend.

## Broadcast assertions

| Packet | Send time in the fixture | Expected observation |
| --- | --- | --- |
| `sumo-broadcast-0` | 150 ms, using the 100 ms pose, with the cars 10 m apart | The radio finishes reception successfully and the UDP sink receives the packet. |
| `sumo-broadcast-1` | 20.05 s, using the 20 s pose | The radio reports an ignored reception and the UDP sink sees no delivery. |

Each packet's transmission and reception events must appear in order inside
one traffic interval. The checker computes free-space received power from
the logged carrier frequency and vehicle separation. It requires the near
link to clear both sensitivity and SNIR thresholds by at least 10 dB, and the
far link to fall at least 10 dB below sensitivity. The power is calculated
from the fixture rather than taken from a measured receiver-power record.
[Trace recording commands](README.md#recording-the-basic-showcase)
