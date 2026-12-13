Vessel Mobility and AIS Position Reports
========================================

These scenarios show how vessel motion affects the position reports received by
a shore station. Both use the same AIS radio medium and a fixed shore station.
The vessels' mobility modules provide position, velocity, and orientation to
AIS reporting. A WGS84 coordinate system anchored at 52° N, 4.5° E converts
scene positions in meters to latitude and longitude for the reports.

Three directions on a chart
---------------------------

The bow points along the vessel's heading. The velocity vector points
along its course over ground. The bearing to shore points from the
vessel to the station. They answer different questions. A ship can
hold a steady heading while the bearing to shore changes continuously
as it passes the station.

To predict the next plotted position on a straight leg, multiply
speed by elapsed time and resolve that distance along the course.
A course of 090° is east. At 5 m/s the next position after 10 s
should lie about 50 m east of the first. For a northbound leg,
check the sign of the display's vertical axis before interpreting
an increase in screen coordinates.

A turn breaks a straight-line prediction even with perfect radio
reception. Compare the mobility state at report generation with the
decoded position first. Then compare that report with the current
state at a later display time. The second comparison includes motion
since measurement. A longer interval between reports can make a
smooth turn look like a sudden change in direction.

From a mobility update to an AIS report
---------------------------------------

Open ``AisVesselMobilityShowcase.ned`` and follow one ship through
the model. The mobility module supplies its position and velocity.
The reporting module samples the navigation state when preparing
an Automatic Identification System (AIS) report. The MAC arranges
transmission on the shared VHF channels. The station on land can
update its view only after its radio has decoded the burst.

The visualizer has privileged access to the simulation. It can show
a moving vessel before shore has ever heard from it. Its trail can
also include a turn that the reporting interval skips entirely.
This makes the chart a useful reference against which to compare
the receiver. Hover over the vessel during the first minute and
again after reporting starts. Look separately at current coordinates,
reported coordinates and the age of the last report.

Predict the point of closest approach
--------------------------------------

.. literalinclude:: ../omnetpp.ini
   :language: ini
   :lines: 36-49

The two ships start at x = 200 and 1,900 m. Their east-west
separation closes at 7 + 5 = 12 m/s. Dividing 1,700 m by that
speed gives 141.67 s. At that instant both ships are at about
x = 1,192 m. Their north-south separation remains 800 − 420 =
380 m. Neither a large icon nor a change in chart zoom can alter
that minimum distance.

The two headings in the mobility configuration use a different
angular convention from the navigation fields. The positive x
direction corresponds to 0° in the planar motion settings and
to 90° in a course measured clockwise from north. Similarly,
the westbound vessel's 180° motion angle becomes a 270° course.
To check the speed, multiply meters per second by 3,600 and
divide by the 1,852 meters in a nautical mile.

After the crossing, switch to the maneuvering case. A repeated
waypoint with a later timestamp creates a dwell. During that
interval the displacement and speed vanish. A remembered body
orientation is still meaningful, while the direction of a zero
velocity vector is undefined. This distinction explains why the
ship can keep its last orientation on screen while the report
has no course over ground.

Run the scenarios
-----------------

Load the INET environment, then launch either scenario from
``showcases/ais/vesselmobility``.

.. code-block:: sh

   inet -u Qtenv -c OpposingTraffic
   inet -u Qtenv -c HarborManeuver

Qtenv shows maritime vessel icons, trails, velocity arrows, and orientation
indicators.
Hover over a vessel to compare its current position and motion with its most
recent position report decoded by the shore station. The tooltip shows the
report's age in simulation seconds, or indicates that no report has arrived.
Vessels listen for the first 60 seconds before they start reporting.
Replace ``Qtenv`` with ``Cmdenv`` to run both scenarios headlessly. The
``reportsReceived:count`` scalar at ``shore.reporting`` counts decoded
reports delivered to the shore station.

Opposing traffic
----------------

A Class A vessel travels east at 7 m/s while a Class B SO vessel travels west
at 5 m/s. Both use ``LinearMobility``. Their parallel lanes are 380 m apart,
and they pass about 142 seconds into the run.

Watch the vessels' longitudes change in opposite directions. The Class A
position reports show a speed over ground of 13.6 knots and a course of about
90°. The Class B position reports show 9.7 knots and about 270°. With seed 1,
the shore station receives 24 reports over 240 seconds.

Harbor maneuver
---------------

One Class A vessel uses ``BonnMotionMobility`` to follow the synthetic
``harbor.movements`` trace at 6 m/s between waypoints. The file gives one
``time x y`` triplet per waypoint, in seconds and meters. Positive X points
east and positive Y points south in this scene.

.. figure:: figures/harbor.svg
   :width: 100%
   :alt: Three 600 m legs run east, north and east. A one-minute stop separates the northbound leg from the last eastbound leg.

   Read the map on the left and the motion on the right. Two timestamps
   mark the same corner because the ship stops there. Predict which
   part of the track produces a report with zero speed over ground.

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

During the stop, the reported latitude and longitude hold steady and the
course over ground is unavailable. The heading retains the vessel's last
orientation until motion resumes. With seed 1, the shore station receives 45
reports over 360 seconds, including six position reports during the stop.

A Coruña chart variants
-----------------------

``ChartedOpposingTraffic`` and ``ChartedHarborManeuver`` use geographic
waypoints off A Coruña. They keep the respective lane speeds and maneuver dwell
while showing the offline chart, a UTC clock, and vessel icons that turn with
the projected direction of travel. Watch the cargo ship's trail turn north and
stop at the repeated waypoint in ``ChartedHarborManeuver``.

Run the chart variants from the same directory:

.. code-block:: sh

   inet -u Qtenv -i ../../../examples/mobility/maritime/images -c ChartedOpposingTraffic
   inet -u Qtenv -i ../../../examples/mobility/maritime/images -c ChartedHarborManeuver

Zoom out to see the chart and UTC clock together. The clock starts at 08:00 UTC
on June 14, 2026. The chart and waypoints are local assets. The map source and
attribution are recorded in ``examples/mobility/maritime/README.md`` in the INET
checkout.

For the view from shore, see :doc:`../../vesseltracking/doc/index`.
Compare a stationary vessel that continues reporting with a vessel
that disappears from the track because its reports stop.
