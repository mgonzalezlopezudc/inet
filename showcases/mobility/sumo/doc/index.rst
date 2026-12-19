Road Traffic and Wireless Communication with SUMO
=================================================

These showcases use Eclipse SUMO to advance road traffic while INET simulates
Wi-Fi communication and displays the traffic on the OMNeT++ canvas. Start
with the roadside receiver, then add a building or move to a signalized
intersection.

Running the showcases
---------------------

Enable the ``SumoShowcases`` feature in a Linux INET build with SUMO and
``libtracicpp`` installed. The reference runs used SUMO 1.25.0, OMNeT++
seed set 0, and SUMO seed 42. The ``Embedded`` configuration additionally
requires the ``SumoEmbedded`` feature and ``libsumocpp``. Build and installation
details are in :ref:`ug:sec:mobility:sumo`.

From the INET root, build the debug configuration after enabling the features.

.. code-block:: sh

   opp_featuretool enable SumoShowcases
   make MODE=debug -j4

Run the commands below from ``showcases/mobility/sumo`` with the debug
library available. Use ``-u Qtenv`` to watch the simulation or
``-u Cmdenv`` to record the results without opening a window.

Roadside telemetry
------------------

.. code-block:: sh

   (cd roadside && inet --debug -u Qtenv -c General)
   (cd roadside && inet --debug -u Cmdenv -c Embedded)

:ned:`SumoNodeManager` creates a Wi-Fi host for each car as it enters and removes
the host when the car arrives. Its antenna follows the pose read by
:ned:`SumoMobility`. Each host broadcasts UDP telemetry every 500 ms, and a
fixed roadside unit listens on the telemetry port. The blue arrows show
recent successful link-layer receptions as the cars pass the receiver.
Pause around 6.5 s to see both links.

The two vehicles send 40 broadcasts in 14 s. The roadside application
receives 22, with 11 from each vehicle. Delivery starts at a vehicle position
of 45 m and ends at 95 m in these runs. Compare ``General`` with ``Embedded``
to get the same vehicle entries, exits, transmission times, and deliveries
with either backend.
The receive count is recorded in ``roadsideUnit.app[0]`` under
``packetReceived:count``.

Building shadow
---------------

.. code-block:: sh

   (cd shadowing && inet --debug -u Qtenv -c General)
   (cd shadowing && inet --debug -u Qtenv -c BuildingShadow)

The two configurations use the same routes, hosts, and packet schedule as
the roadside showcase. ``BuildingShadow`` loads the warehouse footprint as
an 8 m cuboid. :ned:`IdealObstacleLoss` blocks the radio path when the line
between a vehicle and the roadside antenna intersects the cuboid.

With a clear path, the roadside application receives 22 of 40 packets. With
the warehouse, it receives 12 of the same 40 packets. For each vehicle, the five
packets sent at positions 60, 65, 70, 75, and 80 m are lost in the shadow.
The receiver resumes delivery after each vehicle passes the building.

Signalized intersection
-----------------------

.. code-block:: sh

   (cd crossing && inet --debug -u Qtenv -c General)
   (cd crossing && inet --debug -u Qtenv -c NoSignalOverlay)

Two cars approach a four-way junction from perpendicular roads.
:ned:`SumoTrafficCanvasVisualizer` draws a top-down icon for each car, and
:ned:`SumoTrafficLightCanvasVisualizer` draws three-lamp signals by the road
approaches and WALK or WAIT indicators by the crosswalks. Watch the
eastbound car stop around 4.4 s.
Its light turns green at the 13.1 s INET step, and the car proceeds through
the intersection.

The SUMO route file also contains a pedestrian named ``walker``.
``NoSignalOverlay`` hides the signals while the same traffic runs. Set
``*.lightVisualizer.displaySignalHeads = false`` to see the individual
movement arrows. With signal heads enabled, an approach whose turns have
separate signal indices also uses arrows.
The network uses SUMO
`sidewalks, walking areas, and crossings <https://sumo.dlr.de/docs/Simulation/Pedestrians.html>`__.

Pedestrian markers and beacons
------------------------------

.. code-block:: sh

   (cd crossing && inet --debug -u Qtenv -c PedestrianMarkers)
   (cd crossing && inet --debug -u Qtenv -c PedestrianBeacon)
   (cd crossing && inet --debug -u Cmdenv -c PedestrianBeaconNoDelivery)

In ``PedestrianMarkers``, an orange pedestrian icon appears for ``walker`` at 1.1 s.
At 20 s the marker is stopped in the waiting area. At 26.1 s it enters the
controlled crossing, and at 44.1 s it disappears when ``walker`` arrives.
The canvas uses SUMO lane widths and junction shapes to draw the road
surface, with lighter sidewalks and striped crossings. Set
``*.roadVisualizer.displayRoadSurfaces = false`` to inspect lane centerlines.

The crossing uses the overhead car image so the nose points along the
SUMO heading. For a larger car, set
``*.trafficVisualizer.vehicleIcon = "automotive/realistic/vehicle_l"``.
For a network host, use the display string's size tag instead, for example
``@display("i=automotive/realistic/roadside;is=l")``.

In ``PedestrianBeacon``, a blue-tinted pedestrian represents the ad hoc Wi-Fi
host that follows ``walker``. This side view stays upright as the walker turns.
The host broadcasts one UDP beacon at 1.135 s
from the 1.1 s pose. A fixed roadside unit on channel 1 receives it before
the next SUMO tick at 1.2 s. In ``PedestrianBeaconNoDelivery``, the roadside unit listens
on channel 6. The pedestrian still transmits, and the roadside unit
receives no beacon. The pedestrian, vehicle, and signal traces are the
same in the three configurations. To use the in-process backend, append
``'--*.sumoManager.backend="embedded"'`` with ``SumoEmbedded`` enabled.

Signal advisory
---------------

.. code-block:: sh

   (cd crossing && inet --debug -u Qtenv -c SignalAdvisory)
   (cd crossing && inet --debug -u Cmdenv -c SignalAdvisoryNoResponse)
   (cd crossing && inet --debug -u Cmdenv -c SignalAdvisoryNoDelivery)

The roadside unit broadcasts one signal advisory at 135 ms. The equipment
selection gives ``northCar`` a radio and leaves ``eastCar`` in background
traffic. ``northCar`` uses its upcoming movement to interpret the received
signal state. If the advisory is fresh and the movement is green with time
left to reach the junction, the car requests 8.0 m/s for one second.

In both SUMO backends, the message takes about 82 µs to reach ``northCar``
in the response and no-response runs at seed set 0, SUMO seed 42, and
equipment seed 42. The first sample affected is at 300 ms, when the car
is at 8.0 m/s with the response and 8.52 m/s in both controls. In the
no-delivery run a different Wi-Fi channel prevents the reception.
``northCar`` takes 10.10 s with the response and 9.90 s in both controls,
with no stops in these runs. ``eastCar`` takes 21.90 s in all three.

.. _sumo-qtenv-3d:

Viewing the crossing in 3D
--------------------------

Build OMNeT++ with Qtenv and OpenSceneGraph support (``WITH_QTENV=yes`` and
``WITH_OSG=yes``). From the INET root, enable ``SumoOsgShowcases`` and rebuild.
Use the ``3D scene`` button on the network inspector's toolbar to open the
3D view and the ``Module`` button to return to the canvas.

.. code-block:: sh

   opp_featuretool enable SumoOsgShowcases
   make -j"$(nproc)"
   cd showcases/mobility/sumo/osg/crossing
   inet -u Qtenv -c PedestrianBeacon3D -r 0

``PedestrianMarkers3D`` shows the unequipped pedestrian. In
``PedestrianBeacon3D``, inspect the equipped pedestrian's host from its 3D
model. Pause after the traffic events at 1.1 s and 44.1 s to see the pedestrian
enter and leave. Check the south approach at 26.0 s and 26.1 s to see the
vehicle light turn green and the pedestrian indication switch to WALK.
Switch to 2D while paused to compare the same traffic snapshot.

The road surface is flat. The 3D and 2D renderers use the same SUMO positions
and signals. The 3D renderers read the snapshots and leave traffic and
wireless communication unchanged.

For a build without SUMO libraries, leave ``SumoTraCI`` disabled and enable
``VisualizationOsgShowcases``. Rebuild INET, then run ``inet -u Qtenv`` from
``showcases/visualizer/osg/sumoroads`` to view the network XML.

Regenerating the inputs
-----------------------

The runnable directories include the generated road networks and building
environment. To regenerate them with SUMO 1.25.0, run the following from
``showcases/mobility/sumo``.

.. code-block:: sh

   (cd roadside && netconvert --node-files road.nod.xml --edge-files road.edg.xml \
      --offset.disable-normalization true --write-metadata false --output-file road.net.xml)
   (cd crossing && netconvert --node-files crossing.nod.xml --edge-files crossing.edg.xml \
      --connection-files crossing.con.xml --offset.disable-normalization true \
      --sidewalks.guess true --crossings.guess true --no-turnarounds true \
      --tls.green.time 10 --tls.yellow.time 3 --write-metadata false --output-file crossing.net.xml)
   (cd shadowing && python3 ../../../wireless/sumobuildings/convert-buildings.py \
      building.poly.xml building.xml --id warehouse --height 8 --material concrete)

Edit the node, edge, and connection inputs to modify the SUMO network.
The generated files contain the lane geometry and signal link indices
used by the INET visualizers.

Related configurations
----------------------

- ``roads`` opens a SUMO road map in Qtenv without starting SUMO.
- ``basic`` binds two predefined Wi-Fi hosts to SUMO vehicles.
  ``BackgroundTraffic`` adds a smaller car without Wi-Fi. Icon size
  distinguishes the hosts from background traffic and does not indicate
  vehicle length.
- ``dynamic`` has SUMO create a transmitting host and a receiving host as
  vehicles enter.
- ``hazardwarning`` shows an INET UDP warning triggering a SUMO speed change.
