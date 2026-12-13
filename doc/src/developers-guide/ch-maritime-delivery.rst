Observation identity, queues and bundle transport
=================================================

A radio request, an observation and a bundle have different identifiers.
Consider source 42, sequence 1. Its acoustic packet can be replaced by a UDP
datagram at a gateway and encoded again in a bundle. A trace using only the
OMNeT++ packet ID loses the relationship at the first replacement. Preserve
the observation header and record the transport identifier at each handoff.

Read the observation without consuming it
-----------------------------------------

.. figure:: maritime/header.svg
   :width: 100%
   :alt: The 23-byte version 1 header has fields of one, four, eight, eight and two bytes, followed by the declared payload.

   Byte offsets start at zero. The sequence identifies a record within
   its source. Creation time survives every transfer and is independent
   of when the current packet was allocated.

Open ``applications/maritime/MarineObservationHeader.msg`` and
``MarineObservationHeaderSerializer.cc`` together. The header uses network
byte order. ``MarineObservationCodec::readHeader()`` peeks at the front of a
packet whose data region starts at the observation. It checks version,
nonzero source, byte alignment, exact length, payload budget, bit error state
and timestamp. The following fragment assumes a borrowed ``const Packet&
packet`` and a configured payload limit.

.. code-block:: cpp

   simtime_t created;
   const auto header = MarineObservationCodec::readHeader(
       packet, maxPayloadBytes, simTime(), created);
   if (header) {
       EV_INFO << "source=" << header->getSourceId()
               << " sequence=" << header->getSequence()
               << " age=" << simTime() - created << "\n";
   }

A null result leaves disposal to the caller. A valid header establishes
structural validity. The receiving service still decides whether the record
is fresh and fits its queue. Use ``encodeTimestamp()`` and
``decodeTimestamp()`` for exact nanosecond conversion. At picosecond
resolution a time of 1,001 ps has no exact representation in the header.
Rounding it could move the deadline.

For numeric records inspect ``MarineNumericReading`` and
``MarineObservationBatch``. Preserve item sequence and generation time when
unpacking a batch. For bulk objects distinguish the record carrying a segment
from the object that the sink reassembles. Test a complete object, an expired
partial object and a final UDP port with no listening application.

Connect a new input
-------------------

Two existing adapters illustrate different ownership rules.

* ``MarineJanusEventMapper`` creates a new observation upon validated
  reception, using the current time. ``MarineJanusUdpForwarder`` sends
  it to the local observation gateway. This is the first point at which
  that observation identity exists.
* ``MarineDbrObservationForwarder`` serializes an existing observation
  into the forwarding payload. The DBR sink sends a local
  ``UnderwaterObservationIndication`` to ``MarineDbrObservationAdapter``.
  The adapter verifies source, sequence, creation time and expiry against
  the outer indication. The original observation must survive unchanged.

For the DBR path, connect the gates directly within the same node. The
adapter rejects a path containing a channel. It verifies equal finite age
limits and a local IPv4 destination, then hands a packet to UDP with
fragmentation disabled. The gateway still owns admission. The
``observationHandoff`` signal uses a temporary copy when listeners are
present. Never delete or retain the borrowed packet pointer.

Locate the forwarding queue
~~~~~~~~~~~~~~~~~~~~~~~~~~~

In the standalone terrestrial example ``MarineVdeUdpIngress`` passes the
datagram to the colocated ``MarineVdeTerGateway``. That gateway owns the
queue. ``MarineVdeTerReceiver`` at the coast passes the record to
``MarineVdeUdpEgress``. If the last UDP port is wrong the radio exchange can
still succeed. Keep the final destination's receive signal in the test.

For the allocated satellite adapter, ``MarineVdeSatSender`` initiates an
uplink and ``MarineVdeSatReceiver`` checks the received segment before using
the ground feed. The adaptive gateway has its own satellite request owner.
Installing a second sender to observe that request would change the
experiment. Use the handoff signal instead.

In the JANUS case, ``MarineJanusReceiver`` contains the dedicated consumer.
In a simple UDP comparison, ``MarineObservationRecorder`` listens to the
source modules and one final sink. For the scheduled DBR experiment,
``ScheduledObservationRecorder`` compares the identities and bytes across
both networks.

Preview a service decision before removing a record
---------------------------------------------------

The base ``MarineObservationGateway`` maintains queued bytes, count limits,
expiry and pacing. Its service timer also needs to wake when a record expires
while every link is closed.
``MarineMultiBearerGateway::previewExactService()`` evaluates one selected
queue index. The decision carries the disposition, selected service, time and
readiness mask. Several scheduling queries can precede one committed action.

1. Derive a candidate time for each service. Record which services are
   locally ready. The mask uses 1 for UDP, 2 for terrestrial VDE and
   4 for satellite VDE. A set bit alone cannot guarantee a timely
   predicted arrival.
2. ``marineobservation::selectBearer()`` rejects unavailable services,
   zero probability and arrival at or beyond the deadline. It ranks
   remaining candidates by utility, then earlier arrival, lower energy
   and finally bearer ID. An eligible previous choice survives a tie
   or an improvement within the configured switch margin.
3. On submission, remove exactly the selected record, charge the service
   interval once and hand off to the chosen socket. A wait leaves the
   record in place. A live duplicate in satellite history can be
   discarded without consuming a service interval.

For a new service compare ``previewSatService()`` with ``submitExactSat()``
in ``applications/maritimevde/MarineSatMultiBearerGateway.cc``. Test a full
history, an outstanding request and a ready alternative. Include the stop
path. A terminal callback can arrive while a socket is closing. Pending work
must remain accounted for until completion or the defined shutdown
disposition.

Correlate the trace
~~~~~~~~~~~~~~~~~~~

``MarineBearerEvent`` is borrowed during signal delivery. Copy its scalar
fields synchronously. An absent request ID is meaningful for UDP. For TER and
SAT, index pending requests by socket lifetime, bearer and request ID. On
completion recover the observation key from the pending entry. The recorder
in ``applications/maritimevderecording`` shows how to combine handoff,
completion and sink events.

``MarineBearerRecorder`` correlates the records at the two selection points.
``MarineDeadlineObservationSink`` checks the original deadline again after
the last UDP transfer. This final check detects an overoptimistic delay
estimate even when the chosen bearer reported success.

Run ``WeightedEnergy`` in ``showcases/maritimegatewayvde/adaptive`` and
follow sequence 0 from source 42. A later sequence can reach shore first. A
display of the freshest measurement should retain the maximum creation
timestamp seen so far. A count of delivered records should still include the
older arrival.

Trace a stored bundle
---------------------

In ``applications/dtn`` start at ``BundleProtocolAgent::handleRequest()`` for
a local producer and ``admitIncomingWire()`` for an incoming bundle.
``BundleEncoding`` handles the wire representation. ``BundleStore`` keeps
identities, encoded bytes, expiry and duplicate state. Test local acceptance
separately from the service's eventual delivery.

``BundleUdpCla::findScheduledCandidate()`` uses
``BundleContactRouting::route()`` to evaluate directed contacts. The local
start includes the current time, window opening, pacing and local cursor. The
service time rounds the required bits up to whole simulation ticks at the
configured rate. Finish at close is allowed. Arrival at expiry is too late.
For 87 bytes at 1 Mbit/s the service interval is 696 µs. A physical PPP frame
includes additional bytes. Keep the planner's prediction separate from
measured link arrival.

For a transport-only control, ``BundleExampleEndpoint`` produces or consumes
test data without the marine record format. When adding the marine gateway
back, inspect ``computeDtnLifetimeMillis()`` in
``applications/maritimedtn/MarineDtnLifetime.h``. It uses complete
millisecond buckets before the exclusive application deadline. Copying the
original age budget to a bundle created much later would grant the reading
extra time.

For TCPCL, follow ``Tcpclv4StreamFramer`` and ``tcpcl/BundleTcpCla.cc``.
Exercise partial socket reads and multiple segments in one stream. Keep
transfer acknowledgment separate from acceptance of a complete reassembled
application record. When changing a protection profile, inspect the
``IBundleSecurity`` boundary and verify which wire blocks may change at a
relay.

Run the paired examples in :doc:`/users-guide/ch-bundles`. For focused
regression tests start with ``BundleScheduledRouting.test``,
``BundleScheduledRetention.test`` and ``BundleTcpSession.test`` in
``tests/protocol/dtn``. Use ``MarineAdaptiveBackhaul.test`` and
``MarineDtnGateway.test`` in ``tests/protocol/maritime`` to check the
application boundary.
