# ITS-G5 stations on a SUMO road

Enable `ItsG5SumoShowcases` and use the native SUMO dependencies. Run from this directory with `inet -u Cmdenv -c Profile1`, `Profile2` or `Mixed`. Use `-u Qtenv` to see the sampled vehicles. These three configurations use a 100 ms SUMO step, SUMO seed 42, OMNeT++ seed set 0 and a 4 s time limit.

The roadside station at the origin publishes a 35 m circular DENM. One vehicle is in the area and another is within radio reach outside the circle. A third vehicle arrives and its station is deleted. The surviving vehicles continue to transmit CAMs over BTP-B and GeoNetworking SHB. The profile matrix varies the radio while preserving the SUMO routes.

The base configurations place vehicle antennas at SUMO's front-bumper centre. The 3D configurations below use roof antennas. The flat INET scene uses SUMO's raw X east and Y north coordinates. The road coordinates already include the 15 m east and 10 m south offsets. The WGS84 origin is 0° N, 0° E.

## 3D views in Qtenv

Build OMNeT++ with Qtenv and OpenSceneGraph, enable `ItsG5SumoOsgShowcases`
and rebuild INET. From the `osg/` directory, launch either scene and select
the 3D view in the network inspector. Append `-3D` to the corresponding
configuration name for the other radio profiles.

Start with `CivicSquare` and press Run to bring the two vehicles into the junction.
`WestApproach` frames the slate saloon and `SouthApproach` frames the pearl estate.
`StreetLevel` looks east along the road behind the saloon.
These views use `dusk.rou.xml`, which starts the cars closer to the stop lines at
3 m/s. The earlier `Dusk` name still selects the same close view in daylight.
Use the original `Intersection-3D` for the standard approach distances.

```sh
inet --release -u Qtenv -f intersection.ini -c CivicSquare
inet --release -u Qtenv -f intersection.ini -c WestApproach
inet --release -u Qtenv -f intersection.ini -c SouthApproach
inet --release -u Qtenv -f intersection.ini -c StreetLevel
inet --debug -u Qtenv -c Profile1-3D --result-dir=results/road-3d
inet --debug -u Qtenv -f intersection.ini -c Intersection-3D --result-dir=results/intersection-3d
```

In the 3D intersection the signal heads display the latest SUMO sample.
Inspect each vehicle's observation vectors to see the phase and timing bound
delivered over ITS-G5. A received observation reflects the sample at
publication time and becomes unavailable when it expires.

## Radio propagation in the 3D configurations

Both scenes use `SumoPhysicalEnvironment` and `DielectricObstacleLoss`, including
in Cmdenv. The [junction](osg/junction.xml) has two buildings and four trees.
The [avenue](osg/avenue.xml) has two buildings and three trees. The offline
generator writes these INET volumes alongside the meshes.

| Scene element | Radio approximation |
| --- | --- |
| Building and rooftop enclosure | Brick block and concrete cap |
| Tree | Wood trunk and spherical forest canopy |
| Signal posts, heads, gantry, radio housing and feed | Aluminium boxes |
| Ground, road, curbs and paving | Concrete base and raised slabs |
| Active SUMO car | Aluminium lower body and glass cabin |

The radio uses material absorption and surface reflection loss along the
direct path. Only intersected volumes attenuate a link. Clear paths over
the avenue can therefore have the same loss as free space. These materials
and shapes are illustrative, without calibration, diffraction or multipath.
Small details such as glazing, wheels and branches are part of the enclosing
volumes. Paint, shadows and the sky have no independent volume.

Both cars face local +X. The visual offset centres each 4.5 m model 2.25 m
behind the SUMO front bumper. Each SUMO step updates the two radio volumes
per car and drops vehicles that have left. Vehicle antennas sit 2.65 m behind
the bumper at 1.57 m above the road. The roadside antenna is at the bottom
of the gantry feed, 5.08 m above the road. Station positions used by ITS
applications remain unchanged.

To reframe a scene, set `*.roadOsgVisualizer.homeView` to the eye coordinates
followed by the target coordinates in metres, with Z up. An empty string
restores automatic framing. Setting `*.roadOsgVisualizer.sceneryModel = ""`
hides the scenery while retaining its radio effects. To run a control with
the same antennas and no obstacle loss, override
`*.radioMedium.obstacleLoss.typename = ""`.

Regenerate both outputs together from the repository root with OpenSceneGraph
development headers installed.

```sh
out=$(mktemp -d)
c++ -std=c++17 images/3d/automotive/generate.cc -losg -losgDB -o "$out/generate"
(cd "$out" && ./generate)
cp "$out"/*.osgb images/3d/automotive/
cp "$out"/*.xml showcases/wireless/itsg5/sumo/osg/
```

## Road network

Generate the road network from the checked-in definitions with SUMO 1.25.0.

```sh
netconvert --node-files road.nod.xml --edge-files road.edg.xml \
  --offset.disable-normalization true --offset.x 15 --offset.y -10 \
  --write-metadata false --output-file road.net.xml
```

## Signalized intersection

Run `inet -u Cmdenv -f intersection.ini -c Intersection` for legacy 10 MHz OFDM. Use `IntersectionProfile2` or `IntersectionMixed` for the other radio configurations. Select Qtenv with `-u Qtenv`. The 5 s run covers a full fixed-time program and spans a UTC hour boundary.

The roadside station publishes MAPEM once per second and sends SPATEM from each completed SUMO step. The movement from west to east uses lane pair 1 to 3 and signal group 2. The movement from south to east uses lane pair 2 to 3 and signal group 1. Both messages carry geometry revision 9. Vehicles observe their own movement through the radio and use the incoming phase until it is 300 ms old. A timing bound is the earliest possible change based on SUMO's next controller switch. SUMO drives both vehicles.

Open the observer's `movementPhase`, `movementTimingBound` and `movementObservationAge` vectors. The phase values 3, 6 and 8 represent stop, protected movement and protected clearance. The value −1 denotes an unavailable observation. Timing bounds use absolute simulation seconds.

The intersection shares node and edge inputs with the native traffic-light showcase. Generate its two-link program from this directory.

```sh
netconvert --node-files ../../../mobility/sumo/trafficlights/roads.nod.xml \
  --edge-files ../../../mobility/sumo/trafficlights/roads.edg.xml \
  --connection-files intersection.con.xml --tllogic-files intersection.tll.xml \
  --offset.disable-normalization true --write-metadata false --output-file intersection.net.xml
```

### Speed advice

Compare `IntersectionNoAdvice`, `IntersectionPerfectAdvice` and
`IntersectionSpeedAdvice` in `intersection.ini`. They use the same routes,
a longer initial red for vehicles arriving from the west, and the same
MAPEM/SPATEM traffic. The first leaves speed control to SUMO. The second
uses the simulator's light state and next switch directly. The third uses
the latest received phase for the mapped movement.

```mermaid
flowchart TD
    map["MAPEM · lane pair and signal group"] --> match
    state["SPATEM · phase and earliest end"] --> match
    match["Match intersection, geometry revision and lane pair"] -->|Radio advice| red
    ideal["Direct SUMO timing"] -->|Ideal advice| red
    approach["SUMO approach · controller, link and distance"] --> red
    red{"Matching approach and fresh red timing?"}
    red -->|Yes| speed["Distance ÷ remaining time"]
    speed --> limit{"Below 6 m/s?"}
    limit -->|Yes| apply["Request speed cap"]
    red -->|No| release["Withdraw any cap"]
    limit -->|No| release
    apply --> control["Shared speed control"]
    release --> control
    control -->|Next traffic step| approach
```

On red, the vehicle divides the remaining distance to the stop line by
the time from the same SUMO sample to the earliest known phase end.
For example, 30 m and 8 s give 3.75 m/s. A result below the configured
6 m/s approach speed enters the vehicle's shared speed control. Green,
missing or stale timing, a changed approach and an elapsed timing bound
withdraw the advice. A `speedAdvice` vector value of −1 marks withdrawal.
SUMO continues to enforce its own car-following and signal constraints.
The advertised bound can precede green because another movement may
still need clearance. This policy cannot guarantee a rolling arrival.

### Emergency priority at two signals

Run `CorridorPriority`, `CorridorFixed` and `CorridorUnmatched` in the same
INI file. A roadside receiver listens for CAMs from the designated emergency
station 501. One controller checks the reported position, heading and age,
then asks each signal up to 90 m ahead to end its side-road green by
starting the existing 2 s yellow. SUMO checks the expected program and
phase before applying the queued request. The original controller
program then serves the main road. Cross traffic follows the traffic lights.
The fixed control disables the controller. The unmatched control listens
for an absent station, 999, while retaining the same traffic and radios.

```mermaid
sequenceDiagram
    participant E as Emergency vehicle 501
    participant R as Roadside receiver
    participant C as CorridorPriorityApp
    participant S as SUMO manager
    participant L as Signal controllers
    E->>R: CAM over ITS-G5
    R->>C: Received position, heading and time
    C->>C: Check station, age ≤ 300 ms and approach
    loop Each stop line up to 90 m ahead
        opt Side road green in the expected program
            C->>S: Queue switch from phase 0 to phase 1
            S->>L: At next step, apply if phase still matches
            L->>L: Side road yellow for 2 s
            L->>L: Main road green
        end
    end
```

Both requests can come from the same CAM. The two signals run their
clearance intervals independently and can be yellow at the same time.

This example models one eastbound traversal on a straight road with
60 m between stop lines. The station ID is an experiment setting. The
CAM carries ordinary motion data without a priority request field.
Use only a compatible program with `Gr`, `yr`, `rG`, `ry` in that order.
The `priorityRequested` vector records controller indices 0 and 1.
To regenerate the network with SUMO 1.25.0, run

```sh
netconvert --node-files priority.nod.xml --edge-files priority.edg.xml \
  --connection-files priority.con.xml --tllogic-files priority.tll.xml \
  --offset.disable-normalization true --write-metadata false --output-file priority.net.xml
```

### Measured trips and reproduction

The six 15 s configurations show the approaches. For completed journeys,
run the [comparison script](../../../../tests/misc/sumo/check-intersections.py)
from the repository root with a debug build and the embedded SUMO backend.
It extends each run to 60 s and writes `trips.csv` with SUMO trip duration,
waiting count, waiting time and modeled fuel use for every road user.

```sh
python3 tests/misc/sumo/check-intersections.py /tmp/inet-intersections
python3 showcases/wireless/itsg5/sumo/plot_intersections.py /tmp/inet-intersections \
  --output showcases/wireless/itsg5/sumo/intersection-results.png
```

In the debug comparison with embedded SUMO 1.25.0, seed set 0 and SUMO
seed 42, all 15 trips completed in one run per configuration.

![Measured approach speeds, west vehicle waiting times and the trip times of the emergency vehicle and two crossing cars](intersection-results.png)

**A** shows every 100 ms SUMO speed sample for the west approach through
15 s. The ideal and radio traces coincide. **B** shows that slowing early
shortened the wait at the light while the vehicle still stopped once.
**C** shows how priority shifted delay to both crossing cars. The
[Matplotlib script](plot_intersections.py) reads the three approach logs
and all six sets of trip totals. The table gives each crossing car's
individual result.

| Vehicle | Control | With intervention | Travel time (s) | Waiting time (s) | Stops |
|---|---|---|---:|---:|---:|
| Vehicle from the west | No advice | Received advice | 31.6 → 31.6 | 3.1 → 0.4 | 1 → 1 |
| Vehicle from the south | No advice | Received advice | 27.0 → 27.0 | 0 → 0 | 0 → 0 |
| Emergency vehicle | Fixed time | Priority | 35.5 → 20.4 | 12.5 → 0 | 1 → 0 |
| Cross traffic | Fixed time | Priority | 20.4 → 35.6 | 0 → 13.5 | 0 → 1 |

With the clear radio path the ideal and received timing produced identical
logged commands at all 90 affected SUMO steps. The west vehicle used
19.09 g of modeled fuel without advice and 18.41 g with either timing
source. These numbers depend on the supplied arrivals, light programs and
SUMO's default vehicle emissions model. Under priority the emergency vehicle
saved 15.1 s while the two crossing cars together lost 30.4 s.
