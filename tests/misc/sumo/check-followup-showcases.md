# Follow-up showcase checks

This script runs INET in Cmdenv at run index 0. It records console output
and event logs in the supplied directory, then compares selected traffic
and packet records and checks expected diagnostics. It also generates a
small SUMO grid with pedestrian crossings. [check-followup-showcases.py](check-followup-showcases.py)

## Pedestrian crossing

For each backend the checker compares all 430 samples of `walker` to a
standalone SUMO FCD export at seed 42. A snapshot at time `t` corresponds
to the FCD timestamp `t - 0.1 s` in this fixture. Person departure and
arrival come from the simulation API. The checker expects them at 1.1 s
and 44.1 s. The observation-off control preserves the vehicle and signal
records. A separate short run checks that a stationary on-foot stop
supplies poses and waiting to board a bus supplies only the departure event.

`PedestrianMarkers` gives the same traffic trace as the observation-on
control. In both `PedestrianBeacon` variants, one host is created at 1.1 s,
sends one Wi-Fi beacon during the 1.1 s traffic interval, and is removed
at 44.1 s. The roadside UDP sink receives exactly one beacon on channel 1
and none in the channel 6 control. All three configurations preserve the
same SUMO records. Use Qtenv to inspect the marker and its replacement
by the host. [Crossing configurations](../../../showcases/mobility/sumo/crossing/omnetpp.ini)

With `--with-osg`, the checker compares `PedestrianMarkers3D` and
`PedestrianBeacon3D` with their 2D counterparts for each backend. Both members
of each pair use Cmdenv fake GUI. Compare the ordered traffic records, host
creation and removal by SUMO ID and time, and the beacon transmit and receive
records. The focused OSG tests inspect the resulting scene. Qtenv supplies
the camera, visibility, and picking checks. [3D configuration](../../../showcases/mobility/sumo/osg/crossing/omnetpp.ini)

## Sampled radio positions

The script moves the first broadcast in the basic showcase to 200 ms, the
time of the second traffic tick. It compares a run without a neighbor cache
to one with `QuadTreeNeighborCache` and a 3 ms refill period. At that
tick the updated antennas are 11.3 m apart, inside the 11.36 m
communication range. From the updated sender to the receiver's old
position the distance is 11.5 m, so a stale cache can miss the receiver.
Both runs must produce identical selected records and one UDP delivery of
`sumo-broadcast-0`. In a third run, a tighter mobility bound must reject
the lead car's position `(23, 10, 0)` m at 300 ms.
[Basic configuration](../../../showcases/mobility/sumo/basic/omnetpp.ini)

## Background vehicle markers

`BackgroundTraffic` and `NoTrafficMarkers` run with fake GUI enabled.
Both traces must show the unbound `background` car departing at 600 ms and
arriving later. The selected traffic and packet records must match with
markers enabled and disabled.
[Background configurations](../../../showcases/mobility/sumo/basic/omnetpp.ini)

## Building obstruction

Two fixed Wi-Fi hosts are 80 m apart at antenna height 2 m. The
`Obstructed` configuration places the converted warehouse across the path
and uses `IdealObstacleLoss`. Both runs must transmit exactly one
`building-broadcast-0`. The clear path delivers it once, while the
obstructed path has zero deliveries.
[Building configurations](../../../showcases/wireless/sumobuildings/omnetpp.ini)

## Hazard warning

`follow` broadcasts a warning at 135 ms. The two response runs, one per
backend, must have identical selected records. In `NoResponse`, the same
warning is still delivered at the same time. Only the response runs log a
speed request from the lead vehicle at reception. They submit
a 14.7 m/s command after the 200 ms snapshot. At 300 ms the script checks
14.7 m/s with the response and 15 m/s in the control.
[Warning configurations](../../../showcases/mobility/sumo/hazardwarning/omnetpp.ini)

```mermaid
sequenceDiagram
    participant F as follow
    participant L as lead
    participant M as Scenario manager
    participant S as SUMO
    F->>L: UDP warning sent at 135 ms
    L->>M: Queue 14.7 m/s after delivery, before 200 ms
    M->>M: Publish the 200 ms snapshot
    M->>S: Submit speed command at 200 ms
    S-->>M: 300 ms sample shows 14.7 m/s
```

## Signal advisory and vehicle equipping

The crossing's roadside unit sends a Wi-Fi advisory at 135 ms with signal
data sampled at 100 ms. In the three advisory variants, `northCar` gets
an INET host and `eastCar` remains in the traffic simulation without one.
The checker runs each variant with TraCI and embedded SUMO.

| Variant | What the checker requires |
| --- | --- |
| `SignalAdvisory` | `northCar` receives the advisory before 200 ms, matches its controlled movement, and requests 8 m/s. The manager sends the command after publishing the 200 ms snapshot. The 300 ms sample reports 8.00 m/s. The manager releases speed control after publishing the 1.2 s snapshot, and the 1.3 s sample reports 8.26 m/s. |
| `SignalAdvisoryNoResponse` | The advisory arrives at the same time as in the response run. There is no speed request, command, or release, and the 300 ms sample reports 8.52 m/s. |
| `SignalAdvisoryNoDelivery` | The roadside unit transmits on a different Wi-Fi channel than the car uses, so the advisory never reaches it. The car's motion matches the no-response control. |

For each variant, the checker compares vehicle motion, packet transmission
and advisory reception, and both vehicles' trip durations, waiting times,
and waiting counts across backends. A passive crossing run also has to
match the no-response control's vehicle motion.

With the response disabled, an equipment rate of 0 creates no hosts and
a rate of 1 equips both vehicles. Using an `eastCar` ID filter together
with type `car` equips only `eastCar`. An absent type gives no hosts.
These changes must leave vehicle motion identical to the no-response
control. The checker also requires diagnostics for a rate of 1.1, a seed
of −1, and an unknown lane-area detector ID.
[Crossing configurations](../../../showcases/mobility/sumo/crossing/omnetpp.ini)

## Passive lane-area detector

For each backend, two 16 s runs use the same `west` lane-area detector
on `westIn_1`. One run asks the manager to read its counts. The vehicle
motion must match the run with sampling disabled. The enabled trace
must show one vehicle and one halted vehicle at 4.4 s, and the disabled
trace must contain no detector records.

## Vehicle traffic lights

TraCI and embedded SUMO must report identical traces, including one
`crossing` controller state at each distinct 100 ms tick from 0.1 through 3.2 s. The state must be
`Gr` through 1 s, `yr` from the next tick through 1.5 s, and `rg`
thereafter. Turning off state collection and the signal overlay must leave
the selected nonsignal records identical. A fake-GUI run with a movement's
overlay index changed to 9 must report the movement and the invalid index.
[Traffic light configurations](../../../showcases/mobility/sumo/trafficlights/omnetpp.ini)

## Pedestrian crossing signals

The script uses `netgenerate` to make a 3 × 3 grid with sidewalks and
crossings. It requests state for controller `B1` and compares a headless
run to a fake-GUI run whose overlay contains an invalid index for
unrequested controller `A0`. Both must yield the same selected records,
including `B1`'s state. Setting a `B1` pedestrian movement's index to
999 must fail with the expected diagnostic. These runs exercise movement
selection and index validation on the generated grid.

The automated checks use traces and diagnostics. [Run commands](README.md#running-the-checks) · [Qtenv inspection](README.md#visual-inspection)
