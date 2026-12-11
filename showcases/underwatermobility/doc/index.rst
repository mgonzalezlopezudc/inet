Underwater Mobility and Bathymetry
==================================

A surface buoy and a fixed sensor frame three motion studies on a synthetic
bathymetric grid. The grid constrains offline track preparation. In Qtenv,
the survey path is a static overlay and the node moves along the replayed
track.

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

``Vertical`` changes depth between 20 m and 40 m at a fixed horizontal
position. ``Drift`` applies 0.2 m/s eastward for 50 s. The waypoint mission
travels 20 m east, dwells for 3 s, then travels 10 m south and reaches the
last waypoint at 18 s. The vehicles follow prepared positions without
runtime seabed avoidance or a hydrodynamic model.

The README links to track preparation instructions.
:download:`README <../README.md>`
