Scheduling an Underwater Network
================================

Two sensors at opposite sides of a buoy have four reports to send. Give both
sensors the same clock. Will they interfere less often? First predict when
their packets reach the buoy. Then compare immediate ALOHA, carrier sensing,
slotted ALOHA and assigned time slots.

.. figure:: scheduling.svg
   :width: 100%
   :alt: With slotted ALOHA both first reports start at 2 s. TDMA separates them into starts at 2 and 4 s.

   The first reports become ready at 1 and 1.6 s. Dashed lines mark slot
   boundaries. Each burst lasts 996 ms and arrives at the buoy 100 ms later.

Draw the receive intervals
--------------------------

Each sensor is 150 m from the buoy. Sound travels at 1,500 m/s. A frame
therefore takes 0.1 s to reach the buoy and 0.2 s to reach the other sensor.
With immediate access, the first two 49-byte application reports produce
receive intervals of approximately 1.100–2.096 s and 1.700–2.696 s. Their
overlap is 396 ms. The payload is only part of the frame on the air.

Carrier sense multiple access (CSMA) gives sensor B time to hear A in this
example. If B became ready within 200 ms of A, it could still find a quiet
channel. This difference between the receiver's view and the sender's view
is central to acoustic networks.

What sharing a clock changes
----------------------------

Slotted ALOHA uses the first eligible boundary at or after the 2 s epoch.
Slots last 2 s and the default transmission probability is one. Two packets
ready before 2 s both use the same boundary. The second reports arrive at
the senders at 6 and 6.6 s. These use different opportunities, so two
reports reach the sink.

Time division multiple access (TDMA) assigns alternating slots to the
sensors. The frame repeats every 4 s. The 0.5 s guard leaves 1.5 s per slot
for transmission. Separate assignments protect the first pair but make B
wait until 4 s even though it has been ready since 1.6 s.

.. literalinclude:: ../../../acousticnetwork/schedule.ini
   :language: ini
   :lines: 22-31

Run the two phases
------------------

From ``showcases/acousticnetwork`` run the eight cases. The new
configuration inherits the shared-channel topology from
``examples/acousticnetwork``. Sensor A starts at 1 s. Sensor B starts at 1.6
s in run 0 and 2.1 s in run 1. Both generate a second packet five seconds
later.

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

Moving B by 500 ms eliminates the immediate overlap and puts the first two
slotted packets on opposite sides of a boundary. These are two deliberately
chosen phases. To estimate average performance, sample a range of phases and
compare waiting time as well as delivery. For a protocol that negotiates
access on demand, continue with :doc:`../../../acousticfama/doc/index`.
