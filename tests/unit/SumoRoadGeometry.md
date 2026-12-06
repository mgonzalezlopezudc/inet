# SUMO road geometry

The test checks how the road overlay reads lane centerlines and junction outlines
from SUMO network XML. It passes inline XML directly to the production geometry
parser. [SumoRoadGeometry.test](SumoRoadGeometry.test)

## What the parser must return

- The fixture declares a network offset of `(100, -50)` m. The first lane
  still starts at `(-5.125, 10, 0)` in INET. The lane coordinates in the XML
  already include the network offset, so applying it a second time would move
  the overlay.
- Two- and three-coordinate points both become XY points with `z = 0`.
  The test compares the IDs and point coordinates of both ordinary lanes and
  the junction with an outline. It also checks that the default overlay skips
  the internal lane, an empty junction shape, and a two-point dead-end shape.
- With special edges enabled, the parser includes a pedestrian crossing lane.
  The assertion checks its ID and both projected endpoints.

Malformed input must produce a diagnostic naming the lane or junction. The
test supplies a four-coordinate point, nonfinite elevation and XY coordinates,
a lane with only one point, and a junction point with a trailing comma.

The assertions inspect parsed geometry. The test needs neither a running SUMO
session nor a canvas. [Run commands](../misc/sumo/README.md#running-the-checks)
