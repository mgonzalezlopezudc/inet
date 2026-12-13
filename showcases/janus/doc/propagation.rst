Measuring Acoustic Propagation Delay
====================================

A fixed underwater sensor is 150 m below a listening buoy. Compare the first
packet at two sound speeds while keeping the geometry and transmission settings
the same.

.. figure:: figures/propagation-link.svg
   :width: 100%
   :alt: A 1.1 second frame takes 100 milliseconds to travel 150 meters.

   Follow either edge of the shaded region. Both the start and the end arrive
   100 ms later at the buoy.

Which timestamps measure range?
-------------------------------

Think of a packet as a train of sound extending along the path.
After 100 ms the front of the train reaches the buoy. The sensor is
still transmitting and will continue for another second. The buoy
needs the tail as well as the front before it can deliver a packet.

There are two equivalent ways to time the trip on this stationary
link. Subtract the start of transmission from the start of reception,
or the end of transmission from the end of reception. Both differences
should give the same travel time. Subtracting the start of transmission
from the end of reception includes the 1.1 s frame. At 1,500 m/s that
mistake would add 1,650 m to a range estimate.

Try the slower sound speed below. Which two edges of the receive
interval should move? Its entire span shifts later by the difference
in travel time. The length of that span provides a useful check that
the frame settings stayed fixed.

Inside a JANUS transmission
---------------------------

The sender in this experiment has a small report ready at time zero.
The underwater acoustic communication model uses the original JANUS
band and an eight-byte baseline packet. Both stations are half-duplex.
A station listens to decide whether it can start a transmission and
cannot listen to another sender while it is transmitting.

Open ``examples/janus/JanusNetwork.ned``. Each ``JanusNode`` contains
an application, a medium access control module (MAC), a radio and a
mobility module. The application supplies the data. The MAC observes
the acoustic channel and decides when to release the packet. The
radio determines the duration of the signal. The acoustic medium
computes when it arrives at the other radio.

.. literalinclude:: ../../../examples/janus/omnetpp.ini
   :language: ini
   :lines: 23-30

The receiver's application has a start time of 31 s, beyond the
30 s simulation. It can receive throughout this experiment without
transmitting its own regular reports. Giving the nodes the same
horizontal coordinates and different heights makes the path vertical.
The showcase projects height onto the screen so the symbols remain
separate. Their y coordinates in the physical model are identical.

Where the first 3.4 seconds go
------------------------------

The first channel observation consists of 22 windows of 100 ms each.
With an idle channel these account for 2.2 s before the first sound
leaves the sensor. The baseline frame then occupies 1.1 s. Its
leading edge arrives while most of the packet is still waiting to
be emitted. The receiving application cannot inspect the complete
baseline until the trailing edge arrives at 3.4 s.

To see the distinction in the event log, look for a transmission
start on node 0, then the matching reception start and end on node 1.
Use the transmission identifier carried by the reception. The two
applications have independent counters, so their local event numbers
are poor identifiers for a matching acoustic signal.

Try doubling the range in the faster-water case while keeping the
channel idle. If the receiver still decodes, the first packet should
finish at 3.5 s. Only the time of flight doubles. Doubling a measured
end-to-end interval of 3.4 s would greatly overestimate the effect.

Enable ``JanusExamples``, build INET and run the following commands
from ``showcases/janus``. Use run 0 for the comparison.

Compare the two speeds
----------------------

.. code-block:: sh

   inet -u Qtenv -c PointToPoint
   inet -u Qtenv -c LowerSoundSpeed

The sensor first observes an idle channel for 2.2 s, then transmits for 1.1 s.
The buoy begins receiving after the signal travels 150 m. It can deliver the
packet once the entire transmission has arrived.

.. list-table::
   :header-rows: 1

   * - Configuration
     - Sound speed
     - First transmission starts
     - First reception starts
     - First reception completes
   * - ``PointToPoint``
     - 1500 m/s
     - 2.2 s
     - 2.3 s
     - 3.4 s
   * - ``LowerSoundSpeed``
     - 1450 m/s
     - 2.2 s
     - 2.303448276 s
     - 3.403448276 s

Dividing 150 m by the configured speed gives 100 ms and approximately
103.448 ms. Changing sound speed shifts reception by about 3.448 ms in this
setup. The first transmit time and packet duration stay the same, and the buoy
application receives six packets in each run.

.. figure:: figures/propagation.svg
   :alt: The first-packet propagation delay is 100 milliseconds at 1500 metres per second and 103.448 milliseconds at 1450 metres per second.

   The markers show the measured first-arrival delay for each sound speed.

.. figure:: figures/qtenv-propagation.webp
   :alt: Qtenv at 2.3 seconds shows a JANUS transmission from the lower sensor to the buoy above it.

   Qtenv side view of ``PointToPoint`` at 2.3 s. The first signal has reached
   the buoy at ``node[1]``, 100 ms after the 2.2 s departure.
