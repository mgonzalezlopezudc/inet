From Geographic Fixes to a Maritime Scenario
============================================

A trail on a chart answers two questions at once. Where was the vessel and
when was it there? A list of coordinates answers only the first. Build the
traffic scene off A Coruña from two short tracks, then check whether the
chart, the velocity arrows and the recorded positions tell the same story.

.. figure:: chart.svg
   :width: 100%
   :alt: The cargo ship travels northwest and the tanker southeast for 540 seconds before both stop for 180 seconds.

   The waypoints use the same local scale east and north. Both ships remain
   at the last plotted position from 540 to 720 s. The offline chart in Qtenv adds the coastline.

Decode one leg before pressing Run
----------------------------------

From ``examples/mobility/maritime`` open the cargo track. Latitude and
longitude are in degrees. Time is elapsed seconds and altitude is in meters.

.. literalinclude:: ../../../../examples/mobility/maritime/tracks/synthetic/cargo01.csv
   :language: text

The latitude increases by 0.005 degrees in the first 180 s. Longitude
becomes more negative by 0.010 degrees, so the vessel heads west as well as
north. Near latitude 43.45 degrees, one degree of longitude spans roughly
111 km times the cosine of latitude. This gives about 806 m west and 555 m
north, or 979 m along the leg. Dividing by 180 s gives 5.44 m/s, about 10.6
knots.

The calculation uses a local approximation. The mobility model interpolates
along great-circle arcs. Both ships use a shared Earth-centered, Earth-fixed
(ECEF) coordinate system. The canvas projects that geometry onto the chart.
Pixel distance changes with zoom while the simulated separation stays fixed.

Read three different visual cues
--------------------------------

.. code-block:: sh

   inet --release -u Qtenv -i images -c SyntheticTraffic -r 0

Zoom out to find the station and buoy. Zoom in on the two vessels northwest
of A Coruña. The cargo ship carries containers and the tanker has two
circular tanks. The trail records previous positions. The velocity arrow
projects the present motion forward, while the bow shows orientation. Pause
before 540 s and predict where each arrow will disappear.

The last two cargo fixes repeat the same coordinates. The tanker has the
same dwell interval. A ship that remains in place for 180 s contributes many
samples at its endpoint. This matters when comparing a sample mean against
the midpoint of the route.

Check the underlying coordinates
--------------------------------

.. code-block:: sh

   inet --release -u Cmdenv -c SyntheticTraffic -r 0 \
       '--**.position*.result-recording-modes=default,+vector'

Plot ``positionX``, ``positionY`` and ``positionZ`` for a vessel. All three
are in meters. An ECEF Z coordinate can vary as a ship moves north at
constant altitude. Each coordinate should flatten during the dwell.

For an imported fleet, follow ``examples/ais/imported-fleet.md``. Use the
same UTC window for every vessel and retain fixes bracketing its edges.
Inspect the preparation manifest for rejected tracks and gaps. Aligning each
vessel to its own first fix could create an encounter between ships that
passed hours apart. Continue with :doc:`../../vesselmobility/doc/index` to
connect motion to position reports.
