When a Received AIS Report Changes a Vessel’s Course
=====================================================

In a trace-driven simulation the vessel follows its prescribed route
even if every radio transmission fails. What if the next waypoint
depends on what the crew hears? This experiment connects the network
simulation to a small external controller. One vessel changes course
after receiving a position report. A second vessel under the same
control rule continues straight ahead.

We will follow the report from the antenna to the controller and
then look for evidence of the turn in a *different* radio at shore.
The turn is a synthetic test of feedback between communications and
motion. The controller simply changes velocity once.

.. figure:: turn.svg
   :width: 100%
   :alt: Both ships start east. At 61 seconds v1 turns south. Shore learns of the new course about 678 milliseconds later.

   The left panel shows the controlled vessels in local coordinates.
   Circles mark the start and turn. The third transmitting vessel is
   outside the plot. The right panel follows the first matching report
   in the recorded seed-zero run.

What the controller can observe
-------------------------------

Open ``examples/aiscosimulation/AisClosedLoop.ned``. There are two
controlled ships, a shore station, a separate source of AIS traffic,
an observation recorder and a coordinator. The source travels east
at 5 m/s, starting 1,200 m north of the scene origin. The controlled
vessels start 100 m apart and travel east at 1 m/s. The sketch shows
their motion relative to their starting line.

Each ship reports its state to the coordinator. It also supplies
the AIS reports delivered by its own receiver. The experiment gives
the first vessel a sensitivity of −107 dBm. The second gets an
intentionally unreachable threshold of +100 dBm. That is a control
for an unavailable receiver. The second ship still moves and the
coordinator still receives its state.

The controller identifies the traffic source by its Maritime Mobile
Service Identity (MMSI), 244001003. The operational policy in
``reference_peer.py`` looks for position message 1, 2, 3 or 18 from
that source at each controlled receiver. The first matching report
changes that ship's velocity to 2 m/s south and sets its grid heading
to 180°. Later reports do not trigger another turn. A shore reception
cannot satisfy this test on a ship's behalf.

Why the turn occurs on a whole second
-------------------------------------

Radio events take place at individual simulation times. The external
controller advances in fixed steps. A step boundary is a rendezvous
at which INET supplies the current vessel states and the reports
received during the preceding interval. It waits for the controller
to return the next velocity and heading for each vessel. Those
commands define motion until the next boundary.

The example uses a microsecond tick and 1,000,000 ticks per step.
The report delivered at tick 60,157,503 therefore belongs to the
exchange at 61 s. The vessel continues east for another 0.842497 s
after reception. This interval is a consequence of sampling the
controller once per second. It says nothing about the time taken
by the local TCP connection on the computer running the experiment.

Predict the final positions before opening the trace. Vessel v1
moves 61 m east, then travels south for 150 − 61 = 89 s. At 2 m/s
that adds 178 m to its local y coordinate. Vessel v2 moves 150 m
east while its y coordinate stays at 100 m. The lines in the figure
intersect, but v2 crosses x = 61 m at 61 s and v1 reaches y = 100 m
at 111 s. A track crossing alone cannot establish simultaneous
occupancy.

Record and replay the experiment
---------------------------------

On Linux enable ``AisCoSimulation`` and build INET in debug mode.
Load the OMNeT++ and INET environments and work in
``examples/aiscosimulation``. The supplied launcher starts the
reference controller on loopback and runs the model. The directories
below keep the two sets of measurements separate.

.. code-block:: sh

   runs=$(mktemp -d)
   python3 run_cosimulation.py --config ClosedLoopOperational --seed 0 \
       --output-dir "$runs/record" --record "$runs/session.jsonl"
   python3 run_cosimulation.py --config ClosedLoopOperational --seed 0 \
       --output-dir "$runs/replay" --replay "$runs/session.jsonl"
   python3 run_cosimulation.py --compare "$runs/record" "$runs/replay"

Keep the same simulator, INET library, feature selection and model
files for the replay. The transcript identifies its inputs by hash.
For the measured run the comparison succeeded. The peer finished
at step 150, tick 150,000,000. The exchange log contains an initial
handshake followed by the step exchanges and the final state.

Read three independent pieces of evidence
-----------------------------------------

#. Open ``record/dataset/stations.csv`` and resolve the receiver
   module identifiers. In ``deliveries.csv`` find the first position
   from MMSI 244001003 delivered to ``ship[0]``. Its message ID is
   3 and the delivery tick is 60,157,503. Check the receiver as well
   as the sender because one transmission can produce several rows.
#. Open ``record/exchanges.jsonl``. In step 61 the state of v1 is
   (61, 0) m. The reply changes the velocity components from (1, 0)
   to (0, 2) m/s. The following state is (61, 2) m. Compare the
   unchanged command for v2.
#. Return to ``deliveries.csv`` and look for the first subsequent
   position from **244001001**, now received by **shore**. At tick
   61,677,712 the reported speed and course fields are 39 and 1800.
   Their units are tenths of a knot and tenths of a degree. The
   resulting 3.9 knots and 180° agree with the new motion.

The two delivery events are about 1.52 s apart. The first belongs
to the incoming observation, the second to a fresh position report
from the ship that reacted. For an experiment on information delay,
keep those two journeys separate.

A different kind of connection
-------------------------------

To send received reports to a chart application without controlling
motion, see ``examples/aisnmea``. Its ``LoopbackNmea`` configuration
exports NMEA sentences over local UDP and writes ``nmea.txt``. That
example uses a real-time scheduler. The controller experiment here
synchronizes at simulation steps and can be replayed independently
of how quickly the computer runs.
