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
