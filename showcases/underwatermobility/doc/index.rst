Underwater Mobility and Bathymetry
==================================

A surface buoy and a fixed seabed sensor anchor three underwater motion studies
over a synthetic bathymetric grid. The bathymetry constrains offline track
preparation, while Qtenv displays a static canvas overlay marking the starting
point and planned horizontal route—independent of the mobility module that
replays the full 3D trajectory at runtime.

.. figure:: media/qtenv-underwatermobility.png
   :align: center
   :width: 420px
   :alt: Survey, buoy and fixed sensor on the blue bathymetric grid.

   The Qtenv canvas at the start of ``Survey``. The orange line shows
   the planned horizontal track. The icon marks the starting position.

What the 2D Map Leaves Out
--------------------------

Two vehicle icons can overlap completely on a top-down chart while their radios
sit tens of meters apart vertically. In INET's local underwater coordinate
frame, :math:`x` increases eastward, :math:`y` increases southward, and
:math:`z` increases upward with the water surface at :math:`z = 0`. Every
submerged platform therefore has :math:`z \le 0`, with depth :math:`D = -z`
(for example, 20 m below the surface corresponds to :math:`z = -20\text{ m}`).
Given a local seabed depth :math:`D_{\mathrm{seabed}}(x, y)`, the vertical
clearance beneath the vehicle is

.. math::

   h_{\mathrm{clear}} = D_{\mathrm{seabed}}(x, y) - D_{\mathrm{vehicle}}.

Depth directly alters acoustic propagation geometry. Consider a vehicle 20 m
below the surface and 15 m east of a surface buoy. Its true 3D Euclidean slant
range is

.. math::

   d_{\mathrm{slant}} = \sqrt{\Delta x^2 + \Delta y^2 + \Delta z^2}
   = \sqrt{15^2 + 0^2 + (-20)^2} = 25\text{ m}.

A 2D chart-only estimate would predict 10 ms of sound travel at 1,500 m/s,
whereas including depth increases the propagation delay to 16.7 ms. Along a
changing 3D track, this slant range must be evaluated at every packet departure.

**Read the propulsion energy plot as area.** Total electrical energy expended
during a mission is the time integral of instantaneous power draw,
:math:`E = \int P(t)\,dt`. In the live mission below, two transit legs total
15 s at 4 W (:math:`15\text{ s} \times 4\text{ W} = 60\text{ J}`), and a 3 s
sampling dwell at 1 W adds 3 J. Completing the sample one second early saves 1 J
even though the vehicle covers the exact same path, and the slope of the
cumulative energy curve directly reveals which propulsion state is active.

Three Tracks That Separate the Coordinates
------------------------------------------

Before introducing acoustic traffic, verify where each vehicle actually sits in
3D space. These mobility runs intentionally omit application traffic: the fixed
sensor, surface buoy, and vehicle are hosts in ``UnderwaterNetwork``. The blue
bathymetric chart is a static background image and the orange trace is simply
the horizontal projection of one prepared survey route; the mobility module
continues supplying exact 3D coordinates even when running headlessly without
Qtenv.

The 300 m by 300 m scene places its origin at the local sea surface. Each line
of the survey trace lists successive ``(time, x, y, z)`` waypoints:

.. literalinclude:: ../../../examples/underwatermobility/data/track.trace
   :language: text

At 0 s the vehicle starts at :math:`(50, 50, -20)\text{ m}`. Over the next ten
seconds it travels 100 m east, 50 m south, and 10 m deeper—a horizontal distance
of about 111.8 m, but a slightly longer 3D path of about 112.2 m. During the
following ten seconds it covers the same horizontal displacement at constant
depth, so the kink visible in the depth profile below leaves no trace in the
top-down plan view.

.. literalinclude:: ../omnetpp.ini
   :language: ini
   :lines: 6-17

``Vertical`` serves as a control against misleading 2D animations: the vehicle
icon appears frozen on screen while diving from 20 m to 40 m and ascending back.
Inspect :math:`z` at 10 s—a surface buoy positioned directly overhead would see
the acoustic travel time double during the dive even though the two icons never
separate on the canvas.

``Drift`` provides a straightforward units check: a steady eastward current of
0.2 m/s over 50 s carries the vehicle 10 m east, shifting :math:`x` from 50 m to
60 m. Note that the orange survey path remains drawn on the background in both
controls as a reference overlay for ``Survey`` alone.

During offline track preparation, every segment is validated against synthetic
cell-centered seabed depths with a 1 m minimum clearance requirement. At the
fixed sensor the seabed is 120 m deep, leaving 20 m of clearance beneath the
instrument. When designing new routes, always validate intermediate points along
each segment rather than endpoints alone—a shallow ridge between two deep
waypoints can invalidate an otherwise safe straight leg.

Running the Showcase
--------------------

With ``UnderwaterMobilityExamples`` enabled, run the four interactive scenes
from ``showcases/underwatermobility``:

.. code-block:: sh

   inet -u Qtenv -c Survey -r 0
   inet -u Qtenv -c Vertical -r 0
   inet -u Qtenv -c Drift -r 0
   inet -u Qtenv -f waypoint-mission.ini

Results
-------

.. figure:: figures/track-depth.svg
   :align: center
   :width: 100%
   :alt: Drift stays at 20 m, Survey reaches 30 m and Vertical reaches 40 m.

   Depth increases downwards. Points mark the input waypoints, and
   each line ends at the last timestamp in its trace.

``Vertical`` cycles smoothly between 20 m and 40 m depth at a fixed horizontal
position, while ``Drift`` translates eastward at 0.2 m/s for 50 s. The waypoint
mission travels 20 m east, dwells for 3 s, and then travels 10 m south, reaching
its final waypoint at 18 s. In all cases, vehicles follow their prepared 3D
trajectories directly without runtime seabed avoidance or a hydrodynamic drag
model.

Live Propulsion Accounting
--------------------------

With ``UnderwaterMissionPropulsionShowcase`` enabled, run
``livepropulsion.ini`` with either ``Timeout`` or ``EarlyCompletion``. During
the live mission, propulsion draws 4 W while transiting and 1 W while sampling:

.. math::

   E = P_{\mathrm{move}} T_{\mathrm{move}} + P_{\mathrm{sample}} T_{\mathrm{sample}}.

In ``Timeout``, the vehicle parks at 18 s after consuming 63 J; in
``EarlyCompletion``, finishing the sample one second sooner lets the vehicle
park at 17 s and consume 62 J.

.. figure:: live-propulsion.png
   :align: center
   :width: 100%
   :alt: Three plots showing survey phase, propulsion demand, and energy used.

   Live phase, instantaneous demand, and accumulated energy from the two
   simulation runs.

The :download:`README <../README.md>` links to the full track preparation
instructions.
