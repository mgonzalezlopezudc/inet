# ITS-G5 stations on a SUMO road

Enable `ItsG5SumoShowcases` and use the native SUMO dependencies. Run from this directory with `inet -u Cmdenv -c Profile1`, `Profile2` or `Mixed`. Use `-u Qtenv` to see the sampled vehicles. All configurations use a 100 ms SUMO step, SUMO seed 42, OMNeT++ seed set 0 and a 4 s time limit.

The roadside station at the origin publishes a 35 m circular DENM. One vehicle is in the area and another is within radio reach outside the circle. A third vehicle arrives and its station is deleted. The surviving vehicles continue to transmit CAMs over BTP-B and GeoNetworking SHB. The profile matrix varies the radio while preserving the SUMO routes.

The native vehicle and antenna reference is SUMO's front-bumper centre. The flat INET scene uses SUMO's raw X east and Y north coordinates. The road coordinates already include the 15 m east and 10 m south offsets. The WGS84 origin is 0° N, 0° E.

Generate the road network from the checked-in definitions with SUMO 1.25.0.

```sh
netconvert --node-files road.nod.xml --edge-files road.edg.xml \
  --offset.disable-normalization true --offset.x 15 --offset.y -10 \
  --write-metadata false --output-file road.net.xml
```
