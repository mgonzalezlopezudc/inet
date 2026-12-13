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
