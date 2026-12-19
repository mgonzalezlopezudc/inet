# From a brake warning to a speed change

A lead car engages its electronic brake at 810 ms. The rear car receives
its warning 0.248 ms later. With an internal vehicle network the FlexRay
actuator sees the command 2.146 ms after engagement. In either case the
first speed decrease appears at 1.000 s. The SUMO sampling and command
boundaries explain the gap between delivery and observed motion.

![Four panels showing the measured message delays, speed, overlapping warnings and platoon trajectories](response.png)

The three cars start at 15 m/s on a straight road, with 50 m between
front bumpers. The middle car has no role in the first comparison. It
provides a second sender in the overlap cases and becomes the rear car's
predecessor in the cruise control cases. SUMO still applies car-following
and acceleration constraints. The run measures simulated speeds and
communication timing, with no inference about stopping distances in real vehicles.

The [multi-event braking example](multi-event.md) follows two overlapping
warnings through CAN and FlexRay, including cancellation, lost commands
and repeated slots. It enables numbered commands separately from `Detailed`.

## Reproduce the figure and checks

Use a SUMO-enabled INET environment with the embedded SUMO library, OMNeT++
command-line tools, Python 3 and Matplotlib. From the repository root run

```sh
opp_featuretool enable ConnectedVehicle
make MODE=debug -j6
cd examples/automotive/connected
python3 check.py --plot response.png
```

The check runs each configuration once at run 0, OMNeT++ seed set 0 and
SUMO seed 42. Each run lasts 3 s except the stop and crash cases, which last
2 s. The detailed runs use the digital FlexRay PHY and take longer than the
direct cases. To check existing run 0 vectors again, add `--reuse`. To
inspect only the detailed case, run `inet --debug -u Cmdenv -c Detailed -r 0`.

### A and B. Delivery and actuation

```mermaid
sequenceDiagram
    participant L as Lead car
    participant V as Rear ITS station
    participant G as CAN gateway
    participant F as FlexRay actuator
    participant S as SUMO
    L->>V: Brake DENM at 810 ms
    alt Direct
        V->>S: Queue target 0 m/s at 810.248 ms
    else Detailed
        V->>G: CAN ID 0x100 arrives at 810.466 ms
        G->>F: Slot 3 on A arrives at 812.146 ms
        F->>S: Queue target 0 m/s
    end
    Note over S: Publish 900 ms sample, then submit target
    S-->>V: At 1000 ms, 14.55 m/s
```

The [brake source](../../../src/inet/applications/its/sumo/EmergencyBrakeApp.cc)
requests a zero speed target for one second. It originates a Decentralized
Environmental Notification Message (DENM) with a 250 m destination radius
and one-second validity. The [ETSI common data dictionary](../../../standards/ETSI-ITS-CDD-v2.4.1.asn)
defines the `dangerousSituation99` alternative and the
`emergencyElectronicBrakeEngaged` subcause. The trigger time, radius,
zero-offset trace point and braking response are choices for this experiment.

| Configuration | Rear control path | Minimum speed |
|---|---|---:|
| Control | Same lead braking with broadcast disabled | 15.0 m/s |
| Direct | Apply the warning until it expires | 10.5 m/s |
| Detailed | CAN, gateway, FlexRay, one-second actuator hold | 10.5 m/s |
| Outage | Drop CAN input from 800 ms inclusive to 900 ms exclusive | 15.0 m/s |
| StopActuator, CrashActuator | Interrupt the actuator at 1.05 s | 14.1 m/s |

The [gateway](../gateway/) admits eight bytes of value 0xAA and copies them
to Ethernet and FlexRay. The actuator checks the bytes in the first matching
slot. Later repetitions cannot extend its hold. This is a fixed command for
one incident per run. It does not encode a general multi-event brake protocol.
The Ethernet endpoint observes the command independently. The 218 µs from
the CAN sender to the gateway includes CAN transmission. The subsequent
1.680 ms includes the wait for the FlexRay slot and delivery to the host.
The 100 ms traffic step hides these differences in the plotted speeds.

### C. Independent warning lifetimes

Both stations issue sequence zero. The first brakes at 810 ms and the second
at 1210 ms. `Overlap` releases the two actions at 1810 and 2210 ms.
`Cancel` sends the first cancellation at 1310 ms. In both runs the final
release occurs at 2210 ms. In `Timed` each warning instead starts its own
600 ms hold at receipt. `Behind` reverses the relative positions and checks
that the middle car ignores a received warning behind it. The straight
corridor test uses heading at receipt and a lateral tolerance of 5 m.

### D. Cooperative cruise control

In `Platoon`, each follower uses fresh Cooperative Awareness Messages (CAMs)
from its configured predecessor. There is no brake broadcast. Desired
front-to-front spacing is 7 m plus three seconds of the follower's speed.
For a spacing error of −2 m, the two-second correction time reduces the
requested speed by 1 m/s relative to the reported predecessor speed. Targets
are limited to 0–15 m/s. This proportional controller assumes the same
straight lane and uses the reported position without delay compensation.

`Stale` shortens the maximum CAM age from 600 to 80 ms, forcing withdrawal
between reports. `Arbitration` combines cruise control and a direct warning.
Cruise updates continue during the brake hold. The lowest target wins and
the observed speed matches `Direct`. The three-second trajectory demonstrates
the feedback path. It cannot establish platoon stability under sustained
loss or many vehicles.
