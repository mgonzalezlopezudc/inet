From an Underwater Sensor to Shore
===================================

Which part of a journey makes an observation old? Follow sequence 1 from
source 42. The sensor creates it at 4.430 s. It reaches the gateway at
5.685 s, yet the shore application sees it only at 14.002 s.

.. figure:: figures/route.svg
   :width: 100%
   :alt: Acoustic packets pass through a depth-based relay. At the gateway the data enters two scheduled bundle links to shore.

   Two different relays handle the same observation. The underwater
   relay needs a position fix. The bundle relay needs a contact.
   Depths are labeled in meters and the drawing is schematic.

The first relay decides what survives
--------------------------------------

Four synthetic observations leave the sensor at 2.430, 4.430, 6.430
and 8.430 s. The direct acoustic link is too weak. Depth-based routing
(DBR) can make progress via the 11 m relay, but only with a usable fix.
The first offer precedes acquisition and an anchor outage interrupts the
fix for the third. The ranging exchange uses a separate acoustic medium
from the observation traffic.

The gateway preserves the original creation time as it places each
surviving observation into a bundle. Each record still expires 30 s
after creation, regardless of how long it has already traveled.

The second relay decides when to send
--------------------------------------

.. figure:: figures/contacts.svg
   :width: 100%
   :alt: Sequence 1 reaches the gateway at 5.685 s and sequence 3 at 9.685 s. Both wait for the first contact at 11 s and the second at 14 s.

   Blue shows the acoustic journey. Teal spans the wait at the gateway.
   Navy starts at the first bundle submission. Orange squares mark
   shore delivery. The shaded bands are the two submission windows.

The first contact opens at 11 s. The gateway submits the two bundles
100 ms apart. They wait again until the bundle relay can use its own
contact at 14 s. The second observation starts 4 s later but arrives
only 0.1 s later. Its age at delivery is **5.672 s**, compared with
**9.572 s** for the first. A shared wait compresses the arrival spacing.

A change of packet format at the surface
----------------------------------------

The name ``sink`` means the end of the acoustic network here.
It is also the origin of the next bundle transfer. Expand that node
in Qtenv. Its first application receives depth-based broadcasts.
``MarineDbrObservationAdapter`` passes a newly delivered identity to
``MarineDtnMultiBearerGateway`` on the same host. The gateway admits
an observation to its queue before offering it to the bundle agent.

The underwater source advertises a depth of 12 m. A usable 11 m
estimate gives the relay one meter of upward progress. The next
hop reaches the 10 m surface-side node. These are deliberately
short steps. Changing the estimate by a small amount can remove
all positive progress. The direct link remains unavailable, so
there is no alternate route for the missed records.

The source number and sequence identify the observation throughout
the journey. At the handoff the original creation time travels with
the payload. Sequence 1 therefore expires at 34.430 s even though
the gateway receives it at 5.685 s. Restarting a 30 s lifetime there
would silently extend its deadline by the entire underwater trip.

Read the plan before the capture
--------------------------------

.. literalinclude:: ../contacts.csv
   :language: text

The contact plan names the transmitting and receiving endpoints.
The gateway can submit to the bundle service while the first
outgoing contact is still closed. There are two separate decisions
here. The gateway decides whether to offer a record to the agent.
The convergence layer decides when it may submit the serialized
bundle to the next hop.

Both outgoing agents use 0.1 s pacing. The first pair can therefore
leave at 11.0 and 11.1 s. The second link has its own schedule and
pacing. Look for an arrival at the relay between those two sets of
submissions. It shows where the bundle spends the time between
contacts. At shore the application registered for ``dtn://shore/app``
decodes the observation. Only this event completes the journey.

Try marking the capture by identity first and by node second.
Sorting only by time can make the transmission of sequence 3 appear
to be the next event for sequence 1 when the records are released
close together.

Which improvement would reach shore sooner?
-------------------------------------------

Break sequence 1 into intervals. Its acoustic journey takes
5.685 − 4.430 = 1.255 s. It waits another 11 − 5.685 = 5.315 s
before the first bundle submission. From that submission to shore
takes about 3.002 s, including the wait at the next relay. These
intervals add up to the observed 9.572 s.

Suppose the acoustic journey became half a second faster. With the
same service order and empty capacity at the first contact, the record
would simply spend another half second waiting there. Advancing the
first contact alone could move the wait to the second relay. To
improve delivery time, identify the **last window that constrains
arrival** and check whether earlier hops could supply it in time.

Try the opposite change. Delay the acoustic journey until the first
contact has closed. A small additional delay near that boundary can
cost a whole opportunity. This is why a mean link delay alone gives
little information about delivery on a schedule.

Try removing one prerequisite
-----------------------------

Enable ``ScheduledObservationShowcase``, build INET and run from
``showcases/scheduledobservation``. Each run uses seed set 0 and lasts
40 s, long enough for every deadline to pass.

.. code-block:: sh

   runs=$(mktemp -d)
   for c in DbrLive NoRelay NoFix; do
       inet --release -u Cmdenv -c "$c" -r 0 --result-dir="$runs" || exit 1
   done
   python3 summarize.py "$runs"

``DbrLive`` delivers 2 of 4 offers. ``NoRelay`` disables forwarding,
while ``NoFix`` prevents the four-anchor fix. Both controls have zero
gateway arrivals and zero shore deliveries. Changing the contact plan
alone cannot recover observations that never reach the gateway.

See :doc:`../../underwaterranging/doc/index` for fix timing,
:doc:`../../dtncollection/doc/index` for contact expiry and the
:download:`reproduction notes <../README.md>` for the generated channel.
