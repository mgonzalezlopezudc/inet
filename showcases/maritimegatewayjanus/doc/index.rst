JANUS Observations to Shore
===========================

A sensor 150 m below the surface sends JANUS baseline packets. The
buoy maps each validated receipt to a timestamped observation, hands it
to the gateway over UDP loopback, and forwards it over Ethernet.

.. figure:: media/janus-path.svg
   :align: center
   :width: 100%
   :alt: The buoy timestamps a JANUS receipt and queues it for Ethernet delivery.

   The inset shows the local UDP handoff at the buoy. The shore delay
   measurement starts here, after the acoustic transmission.

Where does an observation begin?
--------------------------------

The underwater frame and the shore record have different lifetimes.
The receiver must collect and validate a JANUS packet before it can
construct the observation. The adapter timestamps that new record at
the buoy. A local UDP transfer then passes it to the queue on the same
node. That transfer introduces no second journey through the water.

Draw a vertical line at 4 s, when service opens. The first record
appears at 3.4 s, so it must wait at least 4 − 3.4 = 0.6 s. The second
appears at 9.4 s, when service is already open. With an idle queue,
its remaining delay is just the local handoff and onward service.
The six seconds between receipts tell us how far apart the records
were created at the buoy.

**Change the measurement question.** A scientist may want the time
since a sample was taken below the surface. That would require a
source timestamp or a matched source event in the trace. Adding
150 / 1,500 = 0.1 s of propagation alone would still omit channel
access and transmission time.

Tracing the protocol boundary
-----------------------------

The model separates the underwater receiver from the buoy's IP
host. They are at the same physical station. The receiver understands
a JANUS baseline packet. The shore application expects a marine
observation with a source number, a sequence, a timestamp and a
payload. The handoff connects these two representations.

The baseline carries eight bytes. After a successful reception the
mapper prefixes the local event byte, producing nine bytes of
application data. The local convention gives the source number 77
and assigns successive sequences starting at zero. The event byte
belongs to the mapping used in this experiment. A capture of the
underwater frame alone does not contain the new observation envelope.

.. literalinclude:: ../omnetpp.ini
   :language: ini
   :lines: 38-53

Read the addresses in pairs. ``MarineJanusUdpForwarder`` sends from
loopback port 1000 to port 2000. ``MarineObservationGateway`` listens
on that port and uses the Ethernet address 10.2.0.1 for its output.
The remote sink listens at 10.2.0.2 on port 3000. Seeing two UDP
transfers for the same sequence is therefore expected. To count
reports at shore, include only the final receiver.

Predict the queue trace
-----------------------

The first packet becomes ready at 0 s. The MAC observes the channel
for 2.2 s, transmits for 1.1 s and the signal travels for 0.1 s.
The last bit reaches the receiver at 3.4 s. The next offer is six
seconds later. With the same listening interval and travel time the
next receipt falls at 9.4 s.

The queue holds one record and has a separate 32-byte limit. Service
is available from 4 to 11 s. Draw the queue length on paper. It
rises to one at the first handoff and returns to zero at opening.
The second record can pass straight through. A coarse periodic
sample of queue length could miss that second handoff altogether.

**Try delaying opening until 10 s.** Both observations would then
reach the gateway before the first departure. The second would
encounter a full queue. Check the baseline receipt count, gateway
admission and shore delivery in order. A successful acoustic exchange
alone cannot tell you whether the record survived the queue.

Running the Showcase
--------------------

Enable ``MaritimeJanusGatewayShowcases`` and run from
``showcases/maritimegatewayjanus``.

.. code-block:: sh

   inet -u Cmdenv -c JanusObservation -r 0

Results
-------

The buoy receives the two baseline packets at 3.4 s and 9.4 s. The first
observation waits for the wired service window to open at 4 s. The
second can be submitted immediately. The shore sink measures delay
from the buoy receipt timestamp.

Measuring the handoff in Qtenv
------------------------------

Pause just after 3.4 s and inspect the buoy. At this point the
underwater frame has finished, the forwarder has submitted the
local UDP datagram and the gateway can already hold the observation.
The remote sink still has no reading. Advance past 4 s and inspect
the gateway's local submission count and the sink's unique receipts.

To check the timestamp convention, draw the same three points for
the second observation. The application offered its baseline packet
at 6 s and the receiver created the observation at 9.4 s. The
first 3.4 s of the journey are absent from the shore observation
delay. This is correct for measuring the gateway service. It would
underestimate the delay of a complete sampling system.

**Try a path with a source timestamp.** In
:doc:`../../scheduledobservation/doc/index` the sensor creates the
observation before the first acoustic transmission. The gateway
preserves the timestamp when changing packet format. Compare the
two definitions before placing either set of delays on the same
axis. The point at which a sample becomes an observation is an
experimental choice.

The README gives the mapping and timestamp details.
:download:`README <../README.md>`
