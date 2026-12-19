Scheduling an Underwater Network
================================

Suppose two underwater sensors on opposite sides of a central buoy each have two
reports to send (four reports in total). If both sensors share a synchronized
clock, do they automatically interfere less often? To find out, first predict
when their packets will reach the buoy from the link geometry alone, and then
compare four medium access strategies: immediate ALOHA, carrier sensing (CSMA),
Slotted ALOHA, and static Time Division Multiple Access (TDMA).

.. figure:: scheduling.svg
   :width: 100%
   :alt: With slotted ALOHA both first reports start at 2 s. TDMA separates them into starts at 2 and 4 s.

   Timeline when the first reports become ready at 1 s and 1.6 s. Dashed lines
   mark 2 s slot boundaries; each 996 ms acoustic burst arrives at the buoy
   100 ms after departure.

.. video:: scheduling-packets.mp4
   :width: 100%
   :align: center

   ``Assigned``, run 0. In the assigned schedule, the sensors take turns every
   2 s. Each transmission lasts 996 ms.

Draw the receive intervals
--------------------------

Each sensor sits 150 m from the buoy on opposite sides, placing the two sensors
300 m apart. At a sound speed of :math:`c = 1{,}500\text{ m/s}`, a frame takes
:math:`\tau = 0.1\text{ s}` to reach the buoy and :math:`\tau_{AB} = 0.2\text{ s}`
to cross between the two sensors. Even for a compact 49-byte application report,
framing headers and the acoustic preamble stretch the on-air burst to
:math:`T_{\text{tx}} = 0.996\text{ s}`, giving a propagation-to-transmission
ratio of :math:`\beta = \tau / T_{\text{tx}} \approx 0.10` to the buoy (and
:math:`0.20` between sensors).

Under immediate ALOHA, packets ready at 1.0 s and 1.6 s produce receive
intervals at the buoy of approximately 1.100–2.096 s and 1.700–2.696 s,
overlapping for 396 ms and destroying both frames. Under CSMA, by contrast,
sensor A's transmission reaches sensor B at 1.2 s—well before B's packet becomes
ready at 1.6 s—so B senses a busy channel and defers cleanly. Had B become ready
within the 200 ms **blind window** (:math:`\tau_{AB} = 0.2\text{ s}`) after A
started, however, B would still have sensed silence even though A's signal was
already in flight. This gap between a sender's local view and the receiver's
view is fundamental to underwater acoustic networking.

What sharing a clock changes
----------------------------

Sharing a common clock enables slotted access, but slotting alone does not
prevent collisions unless transmissions are also separated across slots. In both
Slotted ALOHA and static TDMA, preventing a packet sent in one slot from
spilling into the next at the receiver requires a guard time
:math:`T_{\text{guard}} \ge \tau_{\max}` such that

.. math::

   T_{\text{tx}} \le T_{\text{slot}} - T_{\text{guard}}.

In **Slotted ALOHA**, nodes transmit on the first eligible 2 s slot boundary at
or after the 2 s epoch with a default transmission probability of 1. Because
both first reports become ready before 2 s (at 1.0 s and 1.6 s), synchronization
actually *aligns* them onto the exact same 2 s boundary, guaranteeing a
collision. Their second reports arrive at 6.0 s and 6.6 s, which fall on
opposite sides of the 6 s boundary and therefore use different slots, allowing
two of the four reports to reach the sink.

In **static TDMA**, alternating 2 s slots are pre-assigned to the two sensors in
a repeating 4 s frame. A guard interval of :math:`T_{\text{guard}} = 0.5\text{ s}`
(comfortably exceeding the 0.1 s propagation delay) leaves
:math:`T_{\text{slot}} - T_{\text{guard}} = 1.5\text{ s}` per slot—plenty of
room for the 0.996 s burst. Dedicated assignments protect the first pair from
colliding, at the expense of extra latency: sensor B must wait until 4 s to
transmit even though its report has been ready since 1.6 s.

.. literalinclude:: ../../../acousticnetwork/schedule.ini
   :language: ini
   :lines: 22-31

Run the two phases
------------------

From ``showcases/acousticnetwork``, execute all eight runs (four protocols times
two starting phases). The configuration inherits the shared-channel topology
from ``examples/acousticnetwork``. Sensor A always starts at 1 s, while sensor B
starts at 1.6 s in run 0 and 2.1 s in run 1; both sensors generate a second
packet five seconds after their first.

.. code-block:: sh

   for c in Immediate Sense Slots Assigned; do
       inet --release -u Cmdenv -f schedule.ini -c "$c" -r 0,1 \
           --result-dir=results/schedule
   done
   grep -F 'sink.app[0] packetReceived:count' results/schedule/*.sca

.. list-table:: Reports received out of four
   :header-rows: 1

   * - B starts
     - ALOHA
     - CSMA
     - Slotted ALOHA
     - TDMA
   * - 1.6 s
     - 0
     - 4
     - 2
     - 4
   * - 2.1 s
     - 4
     - 4
     - 4
     - 4

Shifting sensor B's start time by just 500 ms—from 1.6 s to 2.1 s—eliminates the
immediate ALOHA overlap and places the first two Slotted ALOHA packets on
opposite sides of the 2 s boundary, lifting every protocol to 4 out of 4
deliveries. Because these two runs test deliberately chosen phases, estimating
average network performance requires sweeping a wider distribution of relative
phases and weighing waiting time alongside delivery. To explore a protocol that
negotiates channel access on demand instead of relying on fixed schedules,
continue with :doc:`../../../acousticfama/doc/index`.
