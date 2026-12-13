Tracking Acoustic Delay Along a Moving Sensor's Route
=====================================================

A fixed buoy listens to a sensor following a three-dimensional BonnMotion
trace. The buoy is at ``(200, 150, 0) m``. The sensor holds its first
position through 4 s, moves between 4 s and 7 s, then holds its second
position. The first two packets sample the link before and after the move.

.. figure:: figures/mobility-link.svg
   :width: 100%
   :alt: Sensor positions 150 and 300 m from the buoy form a triangle with 180 m horizontal and 240 m vertical offsets at the second send.

   The dashed line is the route of one sensor. The green lines show the sound
   paths at the first two departures.

Recover motion from arrival spacing
-----------------------------------

A receiver that knows the departure cadence can detect a change
in travel time without knowing the absolute time of the first send.
Write each arrival as departure plus propagation delay. Subtract
the first arrival from the second. The result is the departure
interval plus the **change** in delay.

Here the first two arrivals are 5.1 s apart. The source sends every
5 s, leaving 0.1 s of extra travel. At 1,500 m/s that corresponds
to 150 m of additional range. Check this against the three-dimensional
coordinates in the table. Using the change in depth alone gives
only 90 m and misses the lateral motion.

There is a limit to this inference. Many different paths can have the
same two endpoint ranges. Even a perfectly measured pair of arrival
times cannot tell which horizontal direction the sensor took. The
motion trace supplies that missing information.

Reading a track as a sequence of experiments
--------------------------------------------

The model uses two half-duplex JANUS nodes in the original acoustic
band. Node 0 supplies an eight-byte baseline packet to its MAC every
five seconds. Node 1 is the buoy and remains a listener throughout
the 30 s run. The MAC listens for 2.2 s before the first departure.
The vehicle starts moving only after the buoy has received that
entire first frame at 3.4 s.

Open the BonnMotion input. A group contains time in seconds followed
by x, y and z in meters. Equal coordinates at two different times
specify a dwell. A change between consecutive groups describes
motion along the intervening segment.

.. literalinclude:: ../../../examples/janus/mobile-node.trace
   :language: text

The two positions at 0 and 4 s match. The next group ends at 7 s,
just before the second departure at 7.2 s. This isolates two
stationary measurements in one simulation. The large displacement
over three seconds makes the change easy to see. It is a synthetic
timing test rather than a vehicle speed model.

.. literalinclude:: ../../../examples/janus/omnetpp.ini
   :language: ini
   :lines: 54-63

The mobility module reads the first trajectory from the file in
three dimensions. Its node identifier selects a row in the trace.
The application's mobility flag is separate from the position
source. Setting a packet field alone would not move the transmitter.
The radio's location comes from the mobility module.

A useful check on the plot below is to predict the *third* reception.
Once the second position has been reached, a new report departing
at 12.2 s should begin arriving at 12.4 s. Later interarrival
intervals should again equal the five-second period. A permanent
change in travel time produces a transient change in spacing.

In Qtenv inspect both the current position and the trajectory trail.
The purple segment joins the two sensor locations. It is not the
path traveled by either packet. The buoy stays above the first
location. The second signal takes a diagonal path to that same
buoy. Use ``showcases/janus`` as the working directory.

Check the two positions
-----------------------

.. code-block:: sh

   inet -u Qtenv -c MobileNodes

.. list-table::
   :header-rows: 1

   * - Packet
     - Sensor position
     - Distance to buoy
     - Departure
     - Arrival
     - Propagation delay
   * - First
     - ``(200, 150, -150) m``
     - 150 m
     - 2.2 s
     - 2.3 s
     - 100 ms
   * - Second
     - ``(380, 150, -240) m``
     - 300 m
     - 7.2 s
     - 7.4 s
     - 200 ms

Both packets arrive successfully, and the buoy receives six packets during
the run. Find the sender's position in each transmission record. The
second position is 180 m horizontally and 240 m vertically from the buoy,
giving a straight-line distance of 300 m. At 1500 m/s, doubling the distance
doubles propagation delay while the transmit cadence remains 5 s.

.. figure:: figures/mobility.svg
   :alt: Six departures at five-second intervals. The first packet travels 150 metres in 100 milliseconds. The remaining five travel 300 metres in 200 milliseconds.

   Each pair of markers uses one packet departure and its matching arrival.
   The sensor travels between the first and second packets.

.. figure:: figures/qtenv-mobility.webp
   :alt: Qtenv at 7.2 seconds shows the moving sensor's purple trail down and to the right of its starting position.

   Qtenv side view of ``MobileNodes`` at 7.2 s. The purple trail ends at
   the sensor's second position as it sends its second packet.
