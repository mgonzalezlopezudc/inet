Underwater Mobility and Bathymetry
==================================

A surface buoy and a fixed sensor frame three motion studies on a synthetic
bathymetric grid. The grid constrains offline track preparation. In Qtenv,
the overlay marks the start and planned route. The mobility model
replays the track independently of the static canvas graphics.

.. figure:: media/qtenv-underwatermobility.png
   :align: center
   :width: 420px
   :alt: Survey, buoy and fixed sensor on the blue bathymetric grid.

   The Qtenv canvas at the start of ``Survey``. The orange line shows
   the planned horizontal track. The icon marks the starting position.

What the map leaves out
-----------------------

Two icons can overlap on a chart while their radios are many meters
apart. In the local frame, height increases upward. With the surface
at zero, a depth of 20 m corresponds to a vertical coordinate of −20 m.
Bathymetry describes the seabed. The vertical clearance is the bottom
depth minus the vehicle depth at the same horizontal position.

For a concrete example, place a vehicle 20 m below the surface and
15 m east of a buoy. The slant range is the hypotenuse of a right
triangle, √(15² + 20²) = 25 m. A chart-only calculation would predict
10 ms of sound travel at 1,500 m/s. Including depth raises it to
16.7 ms. For a changing track, repeat the calculation at each send.

**Read the energy plot as area.** In the live mission, the two legs
take 15 s together. Motion costs 15 s × 4 W = 60 J. Three seconds
sampling at 1 W add 3 J. Finishing the sample a second earlier saves
1 J even though the vehicle covers exactly the same distance. The
slope of the accumulated energy curve tells you which power level
was active.

Three tracks that separate the coordinates
------------------------------------------

Before adding any radios, establish where the vehicle actually is.
The experiment deliberately runs without application traffic. The
fixed sensor, surface buoy and vehicle are hosts in ``UnderwaterNetwork``.
The blue chart is a static background and the orange line is the
horizontal projection of one prepared route. The mobility module
supplies coordinates to the simulation even when the canvas is closed.

The scene covers 300 m by 300 m. The origin is at the local surface.
Moving right increases x toward the east. Moving down the chart
increases y toward the south. The third coordinate is height above
that surface. Read the first row of the survey trace as successive
groups of time and three coordinates.

.. literalinclude:: ../../../examples/underwatermobility/data/track.trace
   :language: text

At 0 s the vehicle is at (50, 50, −20) m. Ten seconds later it
has moved 100 m east, 50 m south and 10 m down. The horizontal
distance is about 111.8 m. The actual leg is slightly longer,
about 112.2 m. The next ten seconds give the same horizontal
displacement at constant depth. The kink in the depth plot below
therefore has no counterpart in the plan view.

.. literalinclude:: ../omnetpp.ini
   :language: ini
   :lines: 6-17

**Vertical** is the control for a misleading animation. The icon
appears stationary as the vehicle descends from 20 to 40 m and returns.
Inspect the z coordinate at 10 s. A buoy directly over the vehicle
would see the acoustic travel time double on the descent even though
the symbols stayed the same distance apart on screen.

**Drift** is a useful units check. A prescribed current of 0.2 m/s
for 50 s carries the vehicle 10 m east. Expect x to change from
50 to 60 m. The orange survey route remains on the chart in both
controls. It is a reference drawing for ``Survey`` only.

The track preparation checks the segments against synthetic
cell-centered bottom depths with a 1 m clearance requirement.
At the fixed sensor the bottom is 120 m deep, leaving 20 m below
the instrument. Inspect intermediate points as well as endpoints
when preparing another route. A shallow cell between two deep
waypoints can invalidate an otherwise plausible straight leg.

Running the Showcase
--------------------

With ``UnderwaterMobilityExamples`` enabled, run from
``showcases/underwatermobility``.

.. code-block:: sh

   inet -u Qtenv -c Survey -r 0
   inet -u Qtenv -c Vertical -r 0
   inet -u Qtenv -c Drift -r 0
   inet -u Qtenv -f waypoint-mission.ini

Results
-------

.. figure:: media/track-depth.svg
   :align: center
   :width: 100%
   :alt: Drift stays at 20 m, Survey reaches 30 m and Vertical reaches 40 m.

   Depth increases downwards. Points mark the input waypoints, and
   each line ends at the last timestamp in its trace.

``Vertical`` changes depth between 20 m and 40 m at a fixed horizontal
position. ``Drift`` applies 0.2 m/s eastward for 50 s. The waypoint mission
travels 20 m east, dwells for 3 s, then travels 10 m south and reaches the
last waypoint at 18 s. The vehicles follow prepared positions without
runtime seabed avoidance or a hydrodynamic model.

Live propulsion accounting
--------------------------

With ``UnderwaterMissionPropulsionShowcase`` enabled, run
``livepropulsion.ini`` with ``Timeout`` or ``EarlyCompletion``. The
live mission phase drives 4 W during motion and 1 W while sampling.
The timeout run parks at 18 s and consumes 63 J. A local sample
completion shortens the dwell by one second, so the other run parks
at 17 s and consumes 62 J.

.. figure:: live-propulsion.png
   :align: center
   :width: 100%
   :alt: Three plots showing survey phase, propulsion demand, and energy used.

   Live phase, instantaneous demand, and accumulated energy from the two
   simulation runs.

The README links to track preparation instructions.
:download:`README <../README.md>`
