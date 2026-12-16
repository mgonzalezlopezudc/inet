From Geographic Fixes to a Maritime Scenario
============================================

A track plotted on a nautical chart answers two questions at once—where a
vessel was and when it was there—whereas a bare list of coordinates answers
only the first. In this showcase, you build a maritime traffic scene off
A Coruña from two short waypoint files and verify that the chart projection,
the Qtenv velocity arrows, and the recorded 3D coordinates all tell the same
kinematic story.

.. figure:: chart.svg
   :width: 100%
   :alt: The cargo ship travels northwest and the tanker southeast for 540 seconds before both stop for 180 seconds.

   Waypoints plotted with equal east and north local scales. Both vessels
   travel for 540 s and then hold their final position from 540 to 720 s; the
   offline chart in Qtenv adds the surrounding coastline.

Decode one leg before pressing Run
----------------------------------

From ``examples/mobility/maritime``, inspect the cargo vessel's synthetic
track. Each row specifies elapsed time in seconds, latitude and longitude in
degrees, and altitude in meters.

.. literalinclude:: ../../../../examples/mobility/maritime/tracks/synthetic/cargo01.csv
   :language: text

Over the first 180 s, latitude increases by :math:`\Delta\phi = +0.005^\circ`
while longitude shifts by :math:`\Delta\lambda = -0.010^\circ`, placing the
vessel on a northwesterly leg. For a quick hand check near latitude
:math:`\phi \approx 43.45^\circ`, one degree of latitude spans roughly
:math:`111\;\text{km}` and one degree of longitude shrinks by
:math:`\cos\phi`:

.. math::

   \Delta y \approx 111\;\text{km} \cdot \Delta\phi \approx 555\;\text{m north}, \qquad
   \Delta x \approx 111\;\text{km} \cdot \cos(43.45^\circ) \cdot \Delta\lambda \approx 806\;\text{m west}.

Combining the two components gives a leg length of
:math:`\sqrt{806^2 + 555^2} \approx 979\;\text{m}`, which over 180 s yields a
speed of 5.44 m/s (about 10.6 knots).

That hand estimate uses a local tangent-plane approximation, whereas the
simulation's mobility model interpolates along great-circle arcs and represents
both vessels in a shared Earth-centered, Earth-fixed (ECEF) coordinate system.
The Qtenv canvas then projects that 3D geometry onto the 2D chart, so zooming
changes pixel distances while leaving the true simulated separation untouched.

Read three different visual cues
--------------------------------

Launch the scenario in Qtenv to compare the chart overlay with the live motion
indicators:

.. code-block:: sh

   inet --release -u Qtenv -i images -c SyntheticTraffic -r 0

Zoom out first to locate the shore station and buoy, then zoom in on the two
vessels northwest of A Coruña—the container-carrying cargo ship and the tanker
with its two circular deck tanks. Each vessel displays three distinct cues:
its trail records past positions, its bow shows body orientation, and its
velocity arrow projects instantaneous motion forward. Pause the simulation
shortly before 540 s and predict where each velocity arrow will vanish.

Because the last two cargo fixes repeat identical coordinates—and the tanker
shares the same dwell window—both vessels remain stationary for 180 s. Keep
this dwell in mind when summarizing trajectories: a stopped ship accumulates
many identical time samples at its endpoint, pulling a time-averaged position
away from the geometric midpoint of its route.

Check the underlying coordinates
--------------------------------

To verify the visual cues directly against the simulated positions, run
headlessly with vector recording enabled:

.. code-block:: sh

   inet --release -u Cmdenv -c SyntheticTraffic -r 0 \
       '--**.position*.result-recording-modes=default,+vector'

Plot ``positionX``, ``positionY``, and ``positionZ`` (all in meters) for
either vessel. Because the simulator tracks positions in ECEF rather than a
flat map plane, ``positionZ`` changes as a ship moves north even at constant
altitude—and all three coordinates flatten into horizontal lines during the
180 s dwell.

When preparing an imported real-world fleet rather than synthetic tracks,
follow ``examples/ais/imported-fleet.md``: clip every vessel to a single
shared UTC window, retain the fixes bracketing its edges, and inspect the
preparation manifest for rejected tracks or gaps. Shifting each ship to start
at its own first fix would fabricate close encounters between vessels that
actually passed hours apart. Continue with :doc:`../../vesselmobility/doc/index`
to see how vessel motion feeds into transmitted AIS position reports.
