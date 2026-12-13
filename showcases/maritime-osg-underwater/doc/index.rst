Ocean survey in OpenSceneGraph
==============================

When the turquoise wavefront reaches the buoy, has the buoy received
the vehicle's report? Follow one acoustic transmission from a moving
vehicle to the surface. Then compare what you saw in Qtenv with the
times recorded by the two radios and the receiving application.

.. figure:: media/overview.png
   :width: 100%
   :alt: Calypso and Relay at the surface, Nereid at 43 m and West, South and East at 120 m.

   Qtenv at the start of **General**. Find the orange vehicle Nereid
   and the buoy Relay. They are the two application endpoints. The ship
   Calypso and the three instruments provide references for motion and depth.

Open the survey
---------------

Use OMNeT++ with Qtenv and OpenSceneGraph (OSG) support and an OpenGL
compatibility context with GLSL 1.20. The scene builds its own geometry
and shaders. It needs no model or texture downloads. From the INET root
with the OMNeT++ environment active, run

.. code-block:: shell

   source setenv
   opp_featuretool enable -r MaritimeOsgShowcase
   make makefiles
   make -j4 MODE=release
   source setenv
   cd showcases/maritime-osg-underwater
   inet --release -u Qtenv -c General -r 0

Select **3D scene** in the network inspector. Before pressing **Run**,
drag to orbit the survey and use the wheel to zoom. The initial cutaway
lets you see through the surface. The labels give depth below the
surface in metres. The survey is 300 m by 300 m and 120 m deep.
The artwork is enlarged by a factor of 1.4, so use the mobility
coordinates to measure distance.

Repeat the last command with a different name after ``-c`` for each
exercise. Use normal **Run** to see the intermediate frames. **General**
and **Telemetry** keep the overview. **Dive** and **Sunset** spend the
first five simulated seconds approaching their target. Once the camera
arrives, the water hides objects on the far side of the surface.

Follow the dive
---------------

Run **Dive**. Which way is Nereid moving when the camera catches up?
Look at the lamps on the nose and the amber line behind the vehicle.
The line connects positions the vehicle has already visited.

.. figure:: media/dive.png
   :width: 100%
   :alt: Nereid pitched down at 60 m, with an amber trail climbing behind the vehicle.

   Qtenv following Nereid about 16 s into the dive. The vehicle stays
   near the center of the screen while the depth increases.

Run to 50 s and pause. The label should read **83 m**. Resume and
watch the vehicle pitch upward after the turn. By 120 s it has
ascended to 26 m. How close did it come to the instrument depth?
The smallest vertical gap was 120 − 83 = 37 m. The horizontal
separation also matters for an acoustic link.

.. figure:: dive-profile.svg
   :width: 100%
   :alt: Nereid dives from 43 m to 83 m at 50 s and ascends to 26 m at 120 s.

   Each dot is a waypoint on the second line of ``survey.trace``.
   Depth increases down the page. A trace coordinate of z = −83 m
   places the vehicle 83 m below the surface at z = 0.

Switch to **Sunset** and orbit below the surface after 5 s. The camera
now follows Calypso. Nereid still follows the same track. Both moving
nodes use the BonnMotion traces in
``showcases/visualizer/canvas/maritime``, shared with the
:doc:`canvas survey <../../visualizer/canvas/maritime/doc/index>`.

.. figure:: media/sunset.png
   :width: 100%
   :alt: Side view of Calypso at the surface with a wake behind the stern.

   Qtenv following Calypso at about 6 s. The wake, sunlight, lamps
   and seabed relief are visual effects. They do not enter the
   propagation or energy calculations.

The **Dive** and **Sunset** captures use ``animationSpeed = 12``
to reach the tracked views faster. All times are simulation times.

Watch the first transmission
----------------------------

Run **Telemetry** from the beginning. It requests 0.1 simulation
seconds per animation second and sends the first 72-byte UDP payload at
0.1 s instead of 1 s. Pause near 0.2 s. The shell expands from the
position where the radio started transmitting, even as Nereid moves on.

.. figure:: media/wavefront.png
   :width: 100%
   :alt: A turquoise shell expanding from Nereid appears to surround the buoy in the projected view.

   Qtenv in **Telemetry** at 0.2 s. The projection puts Relay inside
   the outline. Orbit the scene to check the distance in three dimensions.

At 1500 m/s the leading edge has traveled only 150 m in 0.1 s.
Relay is about 207 m from the transmitter. The first bit reaches it
at about 0.238 s. The shell disappears after traveling one diagonal
of the survey volume, about 441 m. Its lifetime tells you nothing
about how long the radio occupies the channel.

.. figure:: first-packet.svg
   :width: 100%
   :alt: Nereid transmits from 0.100 to 1.280 s. Relay receives from 0.238 to 1.418 s.

   First datagram in **Telemetry**, run 0. The sloping edges show
   the propagation delay of the first and last bits. The application
   can read the complete datagram only at the end of reception.

Where does the extra 1.180 s come from? UDP, IPv4 and the MAC add
8, 20 and 23 bytes to the 72-byte payload. The radio sends this
123-byte frame plus a 96-bit physical header at 1000 bit/s. Including
the 0.1 s preamble gives 0.1 + (123 × 8 + 96) / 1000 = 1.180 s.
The shell shows neither decoding success nor received power.

Check the result
----------------

From ``showcases/maritime-osg-underwater``, collect a full run without waiting
for the animation.

.. code-block:: shell

   inet --release -u Cmdenv -c Telemetry -r 0
   grep -F 'scalar OceanSurvey.vehicle[0].app[0] packetSent:count' 'results/Telemetry-#0.sca'
   grep -F 'scalar OceanSurvey.buoy[0].app[0] packetReceived:count' 'results/Telemetry-#0.sca'

Each of the four configurations sends **24** datagrams at five-second
intervals and delivers **24** in run 0. To check the first exchange in
the Analysis Tool, open the ``Telemetry`` vector file and compare
``transmissionState`` on ``vehicle[0].wlan[0].radio`` with
``receptionState`` on ``buoy[0].wlan[0].radio``. The first
``endToEndDelay`` sample on ``buoy[0].app[0]`` is about 1.318 s.
It includes both airtime and travel time.

For a control, rerun **Telemetry** with the visualizer disconnected
from the medium. The shell disappears. The same radio medium still
delivers the packets. Save these results separately for comparison.

.. code-block:: shell

   inet --release -u Qtenv -c Telemetry -r 0 \
       '--*.visualizer.radioMediumModule=""' --result-dir=results/control

To reuse the scene, see :ref:`the maritime visualizer settings
<ug:sec:visualization:maritime-osg>`. To change how contacts and waves
are drawn, see :doc:`the renderer walkthrough
</developers-guide/ch-maritime-visualization>`.

To compare sound propagation with VHF activity above the surface,
visit :doc:`North Light <../../maritime-osg-vdes/doc/index>`.
