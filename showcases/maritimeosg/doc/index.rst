Ocean survey in OpenSceneGraph
==============================

Follow the survey vehicle Nereid as it dives to 83 m, transmits telemetry
to a surface buoy and turns back toward the research vessel Calypso.
The moving contacts use the same synthetic BonnMotion tracks as the
:doc:`canvas survey <../../visualizer/canvas/maritime/doc/index>`.

Running the survey
------------------

Use an OMNeT++ build with Qtenv and OSG support, plus an OpenGL compatibility
context with GLSL 1.20. With the OMNeT++ environment active, run these
commands from the INET root on a fresh checkout.

.. code-block:: shell

   source setenv
   opp_featuretool enable MaritimeOsgShowcase
   make makefiles
   make -j4 MODE=release
   source setenv
   cd showcases/maritimeosg
   inet --release -u Qtenv -c Dive

Select **3D scene** in the network inspector. All configurations open on
a cutaway view of Calypso, the relay buoy, Nereid and the three seabed
instruments. The surface lets you see the contacts on both sides of it.
Press **Run** to begin. Drag to orbit and use the wheel to zoom.

Choose a configuration with the ``-c`` option. **General** and **Telemetry**
keep the overview. **Dive** and **Sunset** move to the tracked contact
over the first five simulated seconds and restore normal water visibility.

* **Dive** follows the vehicle. Watch its lamps pitch downward and the
  amber trail trace the dive.
* **Sunset** follows the ship. Look for its wake and the reflection of the
  sun. Orbit below the surface to see the submerged contacts.
* **General** holds the scene center fixed. Look for three instruments near
  the seabed and the moving vehicle above them.
* **Telemetry** slows playback to 0.1 simulation seconds per animation
  second. The first application packet starts at 0.1 s. The turquoise shell
  expands from the transmission origin at the medium's propagation speed
  (1500 m/s here). The shell shows the leading edge and disappears after
  traveling one survey-volume diagonal. It makes no claim about reception,
  signal strength, reflections or packet duration.

In a full 120 s run, the vehicle sends 24 UDP datagrams and the buoy
receives 24. Inspect ``packetSent:count`` on the vehicle application and
``packetReceived:count`` on the buoy application. The seabed instruments
are passive in this scenario.

Using the renderer in another network
-------------------------------------

Add a single ``inet.visualizer.osg.scene.MaritimeOsgVisualizer`` to own the
target OSG scene. The visualizer needs the ``VisualizationOsg`` feature.
The showcase also uses ``AcousticNetworking``. The renderer creates the
geometry directly, with no external model or ocean texture downloads.

Set the role filters to match mobility module paths in the subject tree.
The configured extents and depth delimit the visible contacts. X and Y
increase horizontally from ``minX`` and ``minY``, and depth increases downward
from ``surfaceZ``. Positions are sampled on mobility changes. The last two
distinct samples give the direction of travel. Use a suitably short mobility
update interval and a ``trailLength`` of at least two for directional motion.

The eye offsets are in metres relative to the center of the survey
volume. Set ``startWithOverview`` to true to frame the survey volume first.
For a fixed overview the renderer computes the offsets from the volume
dimensions. For tracking, ``approachTime`` controls how long it takes to
reach the configured offsets. Set ``startWithOverview`` to false to open
directly at those offsets.

Setting ``followMobility`` to a matching mobility module path keeps
that contact at the orbit center. Both ``followMobility`` and the optional
``radioMediumModule`` path are relative to the visualizer. For example,

.. code-block:: ini

   *.visualizer.vehicleFilter = "**.auv.mobility"
   *.visualizer.followMobility = "^.auv.mobility"
   *.visualizer.radioMediumModule = "^.radioMedium"

The shaders animate from simulation time. The vessel wake, vehicle lamps,
water, particles, ridges and seabed relief are illustrative. They do not
alter propagation, mobility or energy consumption. The example enlarges
the models by a factor of 1.4 while preserving the distances between their
origins.
