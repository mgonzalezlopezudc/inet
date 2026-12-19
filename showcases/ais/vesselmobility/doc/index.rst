Vessel Mobility and AIS Position Reports
========================================

Every AIS position report is a snapshot of a vessel's motion translated from
simulation coordinates into maritime navigation fields. These two scenarios
connect INET mobility models to AIS reporting over a shared VHF radio medium
and a fixed shore station. A WGS84 geographic coordinate system anchored at
52° N, 4.5° E converts local scene positions in meters into the latitude and
longitude encoded in each transmitted burst.

.. video:: vesselmobility-packets.mp4
   :width: 100%
   :align: center

   ``HarborManeuver``, run 0. Compare the spacing of the reports before and
   during the turn. The animation skips the intervening reports.

Three directions on a chart
---------------------------

Navigation relies on three angles that answer different geometric questions:
a vessel's **heading** is where its bow points, its **course over ground
(COG)** is the direction of its velocity vector, and the **bearing to shore**
points from the vessel toward the coastal station. A ship cruising past a
headland can hold a constant heading and course while its bearing to shore
sweeps continuously.

Along a straight leg at constant speed, predicting the next position is simply
velocity times elapsed time resolved along the course: heading east (course
090°) at 5 m/s advances the vessel roughly 50 m east every 10 s. On a
northbound leg, check the sign of the canvas's vertical axis before
interpreting whether screen :math:`y` increases or decreases.

Even with flawless radio reception, a maneuver breaks straight-line
extrapolation. Always check two differences separately: first compare the
mobility state at *report generation* against the decoded report (to verify
encoding), and then compare that report against the vessel's live state at a
later *display time* (which includes motion during the reporting interval).
When reports are spaced far apart, a smooth turn can look like an abrupt
corner on a shore display.

From a mobility update to an AIS report
---------------------------------------

Open ``AisVesselMobilityShowcase.ned`` to trace a single vessel's data path.
The mobility module continuously updates position, velocity, and orientation;
the AIS reporting module samples that state whenever a report is due; the MAC
schedules the VHF burst; and the shore station updates its picture only after
its radio decodes the transmission.

Because Qtenv's visualizer reads simulator truth directly, it displays a
moving vessel during the initial 60-second listening period before shore has
heard a single burst—and its continuous trail reveals turns that fall between
reports. That privileged view makes Qtenv an ideal ground-truth reference:
hover over a vessel during the first minute and again once reporting begins to
compare live coordinates, last reported coordinates, and report age side by
side.

Predict the point of closest approach
-------------------------------------

.. literalinclude:: ../omnetpp.ini
   :language: ini
   :lines: 36-49

In ``OpposingTraffic``, the two vessels start at :math:`x = 200\;\text{m}` and
:math:`x = 1{,}900\;\text{m}` and close horizontally at
:math:`7 + 5 = 12\;\text{m/s}`. Dividing their :math:`1{,}700\;\text{m}`
initial separation by that closing speed predicts their point of closest
approach at

.. math::

   t_{\text{CPA}} = \frac{1{,}700\;\text{m}}{12\;\text{m/s}} \approx 141.67\;\text{s},

when both ships reach :math:`x \approx 1{,}192\;\text{m}` while maintaining a
north-south lane separation of :math:`800 - 420 = 380\;\text{m}`—a physical
clearance unaffected by icon size or chart zoom.

Notice also the angular convention shift between mobility parameters and
maritime navigation fields. Planar mobility measures angles counterclockwise
from positive :math:`x` (east), whereas maritime course is measured clockwise
from north: so 0° in the mobility config becomes a 90° (east) course, and
180° becomes a 270° (west) course. To check speed over ground in knots,
convert from meters per second via

.. math::

   v_{\text{kn}} = v_{\text{m/s}} \times \frac{3{,}600}{1{,}852}.

In the maneuvering scenario, repeating a waypoint at a later timestamp creates
a stationary dwell. While stopped, displacement and speed drop to zero, so the
direction of the velocity vector—and therefore course over ground—becomes
undefined, even though the hull still retains a well-defined physical heading
on screen.

Run the scenarios
-----------------

Load the INET environment and launch either scenario from
``showcases/ais/vesselmobility``:

.. code-block:: sh

   inet -u Qtenv -c OpposingTraffic
   inet -u Qtenv -c HarborManeuver

Qtenv renders maritime vessel icons, trails, velocity arrows, and orientation
indicators. Hover over any vessel to compare its live position and motion
against the most recent report decoded by the shore station; the tooltip
displays the report's age in simulation seconds or notes that no report has
arrived yet (vessels listen for the first 60 seconds before transmitting).
Replace ``Qtenv`` with ``Cmdenv`` for headless runs and check the
``reportsReceived:count`` scalar at ``shore.reporting``.

Opposing traffic
----------------

A Class A vessel steams east at 7 m/s while a Class B SO vessel steams west at
5 m/s, both driven by ``LinearMobility`` along parallel lanes 380 m apart.
They pass each other about 142 seconds into the run.

.. figure:: figures/qtenv-opposing-traffic.png
   :width: 100%
   :alt: Qtenv view of OpposingTraffic shortly after the two vessels pass on parallel east-west lanes.

   ``OpposingTraffic`` in Qtenv just after the two vessels pass near 142 s,
   showing their opposing trails, velocity arrows, and AIS VHF bursts
   delivered to the shore station.

As their longitudes move in opposite directions, the Class A vessel reports
13.6 knots on a course of about 90°, while the Class B vessel reports
9.7 knots on a course of about 270°. With seed 1, the shore station decodes
24 reports over 240 seconds.

Harbor maneuver
---------------

A single Class A vessel uses ``BonnMotionMobility`` to follow the synthetic
``harbor.movements`` trace at 6 m/s between waypoints, specified as
``time x y`` triplets in seconds and meters (with positive X pointing east and
positive Y pointing south).

.. figure:: figures/harbor.svg
   :width: 100%
   :alt: Three 600 m legs run east, north and east. A one-minute stop separates the northbound leg from the last eastbound leg.

   Spatial track on the left and speed profile on the right. Two timestamps
   coincide at the upper corner because the vessel holds position there for
   60 s—producing position reports with zero speed over ground.

.. figure:: figures/qtenv-harbor-maneuver.png
   :width: 100%
   :alt: Qtenv view of HarborManeuver during the 200 to 260 second dwell at the northern waypoint.

   ``HarborManeuver`` in Qtenv during the 200–260 s dwell: the vessel holds
   position at the corner after completing its eastbound and northbound legs
   while continuing to transmit AIS position reports to shore.

.. list-table::
   :header-rows: 1

   * - Time
     - Vessel movement
     - Reported speed over ground
   * - 0–100 s
     - Travels east
     - 11.7 knots once reporting begins
   * - 100–200 s
     - Turns north
     - 11.7 knots
   * - 200–260 s
     - Holds position at the repeated waypoint
     - 0 knots
   * - 260–360 s
     - Resumes eastbound travel
     - 11.7 knots

During the 200–260 s stop, reported latitude and longitude remain steady,
course over ground is marked unavailable, and true heading preserves the
vessel's last orientation until eastbound motion resumes. With seed 1, the
shore station decodes 45 reports over 360 seconds, including six reports
transmitted during the stop.

A Coruña chart variants
-----------------------

``ChartedOpposingTraffic`` and ``ChartedHarborManeuver`` map the same lane
speeds and maneuver dwell onto geographic waypoints off A Coruña, adding an
offline nautical chart, a UTC clock starting at 08:00 UTC on June 14, 2026,
and vessel icons rotated to their projected direction of travel. Run them from
the same directory:

.. code-block:: sh

   inet -u Qtenv -i ../../../examples/mobility/maritime/images -c ChartedOpposingTraffic
   inet -u Qtenv -i ../../../examples/mobility/maritime/images -c ChartedHarborManeuver

Zoom out to frame the chart and UTC clock together, and watch the cargo ship's
trail turn north and pause at the repeated waypoint in
``ChartedHarborManeuver``. The chart and waypoint files are local assets whose
map source and attribution are documented in
``examples/mobility/maritime/README.md``.

Continue with :doc:`../../vesseltracking/doc/index` for the shore tracker's
perspective—and contrast a stationary vessel that keeps reporting against a
moving vessel that drops off the track because its transmissions stop.
