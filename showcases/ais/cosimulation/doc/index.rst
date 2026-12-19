When a Received AIS Report Changes a Vessel’s Course
====================================================

In a trace-driven simulation, every vessel follows a pre-recorded route even
if all radio links fail. What happens when a ship's next maneuver depends on
what its AIS receiver actually hears? This showcase couples the INET network
simulator to an external controller in a closed loop: one vessel turns after
decoding a broadcast position report, while a second vessel running the exact
same control logic continues straight ahead because its receiver cannot hear
the broadcast.

We trace the causal chain from the transmitting antenna to the external
controller and then verify the maneuver through a *different* radio at the
shore station. The turn itself is intentionally simple—a single velocity
change—so that every millisecond of communication and synchronization delay
can be accounted for cleanly.

.. figure:: turn.svg
   :width: 100%
   :alt: Both ships start east. At 61 seconds v1 turns south. Shore learns of the new course about 678 milliseconds later.

   The left panel plots the controlled vessels in local coordinates, with
   circles marking their starting points and v1's turn (the third transmitting
   vessel lies outside the frame). The right panel traces the first matching
   report and its downstream effect in the recorded seed-0 run.

.. video:: cosimulation-packets.mp4
   :width: 100%
   :align: center

   ``ClosedLoopOperational``, run 0. The independent source triggers a turn at
   the next control boundary. Ship 0’s next report reaches shore at 61.678 s.

What the controller can observe
-------------------------------

Open ``examples/aiscosimulation/AisClosedLoop.ned`` to see the six roles in
the scene: two controlled vessels, a shore station, an independent AIS traffic
source, an observation recorder, and a co-simulation coordinator. The traffic
source travels east at 5 m/s starting 1,200 m north of the origin, while the
two controlled vessels start 100 m apart and travel east at 1 m/s.

At each synchronization boundary, every controlled ship reports its current
kinematic state and the AIS messages decoded by its own receiver to the
coordinator. To create an internal control for radio availability, the first
vessel is given a realistic receiver sensitivity of −107 dBm, whereas the
second vessel is given an unreachable threshold of +100 dBm. The second ship
still moves and reports its own state to the coordinator, but it never decodes
any incoming radio bursts.

The external controller in ``reference_peer.py`` watches each controlled
vessel's inbox for position reports (Message 1, 2, 3, or 18) carrying the
traffic source's Maritime Mobile Service Identity (MMSI), 244001003. Upon
seeing the first matching report at a given ship, the controller commands that
vessel to turn south at 2 m/s with a grid heading of 180°. Subsequent reports
do not trigger additional turns, and a reception at the shore station cannot
substitute for reception at the ship itself.

Why the turn occurs on a whole second
-------------------------------------

Discrete-event radio transmissions happen at arbitrary microsecond timestamps,
whereas the external controller advances in fixed time steps. Each step
boundary acts as a synchronization barrier: INET pauses, delivers the current
vessel states together with all AIS reports received during the preceding
interval, and waits for the controller to return velocity and heading commands
that govern motion until the next barrier.

This configuration uses a :math:`1\;\mu\text{s}` simulation tick and
:math:`1{,}000{,}000` ticks (:math:`1\;\text{s}`) per step. Consequently, the
report delivered at tick 60,157,503 (60.157503 s) is queued for the barrier
exchange at 61 s, leaving v1 to continue east for another

.. math::

   \Delta t_{\text{sample}} = 61\;\text{s} - 60.157503\;\text{s} = 0.842497\;\text{s}

after radio reception. That lag is purely an artifact of sampling the
controller once per simulated second—it reflects the co-simulation barrier
period, not wall-clock latency on the local TCP socket.

You can predict both final positions before opening any logs. Vessel v1
travels east for 61 s at 1 m/s (:math:`x = 61\;\text{m}`), then heads south
for :math:`150 - 61 = 89\;\text{s}` at 2 m/s, adding :math:`178\;\text{m}` to
its local :math:`y` coordinate. Meanwhile, v2 travels 150 m east along
:math:`y = 100\;\text{m}`. Although the two paths cross on the map, v2 passes
:math:`x = 61\;\text{m}` at 61 s while v1 does not reach
:math:`y = 100\;\text{m}` until 111 s—a reminder that intersecting 2D tracks
alone never prove simultaneous occupancy.

Record and replay the experiment
--------------------------------

On Linux, enable the ``AisCoSimulation`` feature and build INET in debug mode.
Load the OMNeT++ and INET environments and work from
``examples/aiscosimulation``. The supplied launcher starts the reference
controller on loopback, runs the simulation, and supports exact
record-and-replay verification across separate output directories:

.. code-block:: sh

   runs=$(mktemp -d)
   python3 run_cosimulation.py --config ClosedLoopOperational --seed 0 \
       --output-dir "$runs/record" --record "$runs/session.jsonl"
   python3 run_cosimulation.py --config ClosedLoopOperational --seed 0 \
       --output-dir "$runs/replay" --replay "$runs/session.jsonl"
   python3 run_cosimulation.py --compare "$runs/record" "$runs/replay"

Keep the simulator binary, INET library, feature flags, and model files
identical during replay, as the recorded transcript hashes its inputs to guard
against drift. In the reference run, the comparison succeeds and the peer
finishes at step 150 (tick 150,000,000), with an exchange log recording the
initial handshake, every step barrier, and the final state.

Read three independent pieces of evidence
-----------------------------------------

1. **Incoming reception at the vessel.** Open ``record/dataset/stations.csv``
   to map module identifiers, then search ``deliveries.csv`` for the first
   position report from MMSI 244001003 delivered to ``ship[0]``. You will find
   Message 3 at tick 60,157,503. Always filter by both sender and receiver,
   since a single broadcast can generate rows for multiple listening stations.
2. **Control decision at the barrier.** Open ``record/exchanges.jsonl`` at
   step 61. Vessel v1 enters at :math:`(61, 0)\;\text{m}` and receives a reply
   changing its velocity from :math:`(1, 0)` to :math:`(0, 2)\;\text{m/s}`,
   producing :math:`(61, 2)\;\text{m}` at the next step—while v2's command
   remains unchanged.
3. **Downstream observation at shore.** Return to ``deliveries.csv`` and find
   the first subsequent report from **244001001** received by **shore**. At
   tick 61,677,712, the encoded speed and course fields read 39 and 1800 (in
   tenths of a knot and tenths of a degree), matching 3.9 knots and 180° for
   the new southbound heading.

Roughly 1.52 s separate those two delivery events, but they belong to two
different journeys: the incoming trigger that reached v1, and a newly
scheduled position report transmitted by v1 after turning. Any information-age
or end-to-end delay analysis should keep those two legs distinct.

A different kind of connection
------------------------------

If you only need to stream received AIS reports to an external chart display
without feeding control commands back into vessel motion, see
``examples/aisnmea``. Its ``LoopbackNmea`` configuration exports NMEA
sentences over local UDP and writes ``nmea.txt`` under a real-time scheduler.
By contrast, the co-simulation loop here synchronizes strictly on simulation
step barriers, making every closed-loop run deterministic and replayable
regardless of host CPU speed.
