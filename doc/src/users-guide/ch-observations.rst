.. _ug:cha:observations:

Marine observations and gateways
================================

An observation is a measurement with an identity and a creation time. The
same observation may travel in several packets. Keep the pair ``(sourceId,
sequence)`` when correlating events and use the original generation time to
measure its age at shore.

.. figure:: maritime/qtenv-maritimegateway.png
   :width: 88%
   :alt: Underwater sources send readings to a surface gateway with a link to shore.

   The charted gateway in Qtenv. Inspect the receiving interface at the
   buoy and the sending application separately. A queued record can
   remain at the buoy while both radios appear idle.

Choose what the sensor reports
------------------------------

Enable ``MaritimeObservationGateway``. :ned:`MarineObservationSource` can
send a periodic payload or read timestamped numeric samples. In
``examples/maritimegateway`` use ``numeric-workload.ini`` with
``NumericEverySample`` and ``NumericThreshold``. Both read the same CSV
containing absolute ``timeNs`` and ``valueC``. The threshold compares a
reading with the last one that generated a record. Several small changes can
accumulate into a reportable change. ``maxSilence`` is checked only when
another sample occurs.

For example, starting from a reported 12.0 °C, values of 12.4, 12.8 and 13.2
°C each differ by 0.4 °C from the previous sample. With a 1 °C threshold, the
third crosses the change threshold relative to 12.0 °C. With no sample at
all, a silence limit cannot generate a reading.

For batching, set a positive ``maxBatchItems`` at the source and compatible
limits at :ned:`MarineObservationSink`. Use ``maxBatchWait`` to bound
collection time. Items keep their own sample sequence and generation time. A
batch that travels quickly after release can still contain an old sample.
Check the sink's item history and age limits as well as the count of outer
records.

Size and pace the queue
-----------------------

The version 1 header occupies 23 bytes. On a 256-byte IPv4 path, subtract 20
bytes for IPv4 and eight for UDP. This leaves 205 bytes of application
payload after the observation header. The VDE-TER short service in
``examples/maritimegatewayvde`` instead allows 217 application bytes
including that same header, leaving 194. A record accepted on the first
interface can be too large for the next.

:ned:`MarineObservationGateway` receives UDP locally and creates a new
datagram for the surface subnet. Set the input and output addresses to local
addresses on the appropriate interfaces. Configure ``queueCapacity`` in
records and ``queueByteCapacity`` in bytes. ``serviceInterval`` spaces
submissions. A positive ``maxRecordAge`` starts at creation and expires the
record at equality. The default −1 s disables that age check on the basic
gateway.

Enable ``MaritimeObservationGatewayShowcases`` and run ``DirectPathUdp``,
``ContendedAcoustic`` and ``BufferedSurface`` from
``showcases/maritimegateway``. Compare ``ingress``, ``overflow``,
``expiredOnArrival``, ``expiredInQueue`` and ``submitted``. A queue that
remains empty may be serving immediately or receiving nothing. Check the
ingress count first.

Connect a different service
---------------------------

* ``MaritimeImportedChannelShowcase`` replaces the underwater path.
  Compare ``PairedDirect`` and ``ImportedChannel`` in
  ``showcases/maritimegatewayimport`` before changing the queue.
* ``MaritimeJanusGateway`` maps a validated JANUS receipt to a **new**
  observation at the buoy. With ``MaritimeJanusGatewayShowcases``,
  run ``JanusObservation`` in ``showcases/maritimegatewayjanus``.
  The timestamp begins at reception. It excludes the acoustic trip.
* ``MaritimeVdeGateway`` adds the terrestrial and satellite services.
  Start with ``MaritimeVdeGatewayExamples`` in
  ``examples/maritimegatewayvde``. The ship submits a short request.
  The base station hands the received record to UDP for the last hop.
  ``MaritimeVdeGatewayShowcases`` includes ``VdeTer`` and the three
  ``bulk-observatory.ini`` controls in ``showcases/maritimegatewayvde``.

For a large object use :ned:`MarineBulkObservationSource` and
:ned:`MarineBulkObservationSink`. In ``BulkTer`` two segments carry one
320-byte object. The sink needs both segments, a valid checksum and a live
object. ``BulkTerShoreExpiry`` and ``BulkTerUnboundShorePort`` both finish
with zero complete objects. Only the former has an incomplete object at the
application to expire.

Rank the available links
------------------------

On :ned:`MarineMultiBearerGateway`, set ``exactRecordSelection = true``
to evaluate both UDP and terrestrial VDE against the same queued record.
With ``udpOldestFirstInterval = 3``, two earliest-deadline submissions
are followed by one oldest-first submission. Ties follow arrival order.
Zero keeps FIFO. A positive interval must be at least two and requires a
positive age limit. A record waiting for service keeps its place in the
queue until submission or expiry. The DTN variant requires the legacy
policy.

With distinct acoustic and optical IPv4 interfaces, destinations and an
optical availability window configured on :ned:`MarineObservationSource`,
the following example selects an eligible bearer for each observation::

    *.source.app[0].bearerSelectionMode = "adaptive"
    *.source.app[0].bearerUtilityMetric = "delay"
    *.source.app[0].adaptiveRecordAge = 10s
    *.source.app[0].acousticDeliveryProbability = 0.9
    *.source.app[0].acousticEstimatedDelay = 2s
    *.source.app[0].acousticAttemptEnergy = 1J
    *.source.app[0].opticalDeliveryProbability = 0.8
    *.source.app[0].opticalEstimatedDelay = 1s
    *.source.app[0].opticalAttemptEnergy = 0.2J

The score is probability divided by estimated delay (at least one tick)
or, with ``bearerUtilityMetric = "energy"``, by attempt energy bounded
below by ``bearerEnergyFloor``. Both metrics require all six estimates.
Set ``bearerSwitchMargin`` to 0.1 to keep a still-eligible previous
choice unless another score exceeds it by more than ten percent.
A zero age disables the prediction deadline. A positive age starts at
the oldest sample for a batch. The bulk source uses legacy mode only.

With the values above, the delay scores are 0.9/2 = 0.45 for sound and
0.8/1 = 0.8 for light. Light wins if both paths are ready. If its window
is closed, only sound can compete. A predicted arrival exactly on the
deadline is too late. The estimates are configuration inputs, independent
of the measured delivery rates.

Enable adaptive gateway selection with both ``exactRecordSelection = true``
and ``bearerSelectionMode = "adaptive"``. Configure the same three
estimates for each of the ``udp`` and ``ter`` prefixes. The gateway
uses the queued record's absolute deadline and local service windows.
A successful service submission does not guarantee shore reception.

On :ned:`MarineSatMultiBearerGateway`, configure the ``sat`` estimates too.
SAT must be bound, have no outstanding request and have room in its
submission history. A full history delays SAT until a slot expires.
Other ready bearers remain eligible. The gateway discards a duplicate of
a live SAT identity before ranking, without charging the service interval.
The history limit and record lifetime must both be positive.

Trace a decision to shore
-------------------------

Enable :literal:`AdaptiveObservationShowcase` to run the configurations in
:literal:`showcases/maritimegatewayvde/adaptive`. Select :literal:`ShoreSat`
to follow a single observation through allocated satellite service.
At the gateway, :literal:`bearerHandoff` identifies the selected record
and reports local readiness before the deadline check. Add 1 for UDP,
2 for TER and 4 for SAT. A mask of 7 means all three are ready. A ready
path can still miss the predicted deadline and drop out of the ranking.

For TER and SAT, correlate :literal:`bearerCompletion` with
the bearer and request ID over the lifetime of the service socket.
The event object is borrowed during signal delivery. Count shore reception
separately because service completion does not prove delivery.

.. figure:: maritime/sequence.svg
   :width: 100%
   :alt: Observation 1 reaches shore at 66.053 s, ahead of observation 0 at 96.421 s. Both services issue request 1.

   First two records in ``WeightedEnergy``, run 0. Each column gives
   the simulation time of an event, rounded to milliseconds.

Follow the first two handoffs in the CSV trace. At 64 s the gateway
selects SAT for sequence 0. When sequence 1 arrives, SAT is still busy.
The readiness mask has fallen from 7 to 3. TER carries the newer reading
to shore first. Both services assign request ID 1. Joining by that number
alone would associate two completions with each record. Use the bearer
to distinguish the requests, then use source and sequence to find the
shore receipt. All four observations arrive by the end of the run.

Forward a reading through a relay
---------------------------------

To carry observations over depth-based routing, enable
:literal:`MaritimeDbrHandoff` and use :ned:`MarineDbrObservationForwarder`
at the source. Connect the DBR sink's :literal:`observationOut` gate
directly to :literal:`observationIn` on :ned:`MarineDbrObservationAdapter`
within the same node. Set :literal:`gatewayModule` to the local observation
gateway with a bound IPv4 address. Match the sink's :literal:`maxAge`
to the gateway's :literal:`maxRecordAge`. The adapter preserves creation
time. The gateway applies its usual queue admission checks.

The :literal:`ScheduledObservationShowcase` feature provides a working
example in :literal:`showcases/scheduledobservation`. Run
:literal:`DbrLive`, :literal:`NoRelay` and :literal:`NoFix` to compare
shore delivery with the same four source observations.

Store the record between contacts
---------------------------------

``MaritimeDtnGateway`` adds :ned:`MarineDtnMultiBearerGateway` for the legacy
policy. Set ``dtnProducerId`` and ``dtnDestination`` to match the local
bundle producer and destination service. ``maxDtnAduBytes`` includes the
observation header. With ``preferDtn`` enabled, an eligible DTN submission
takes priority over UDP and terrestrial service. Inspect ``dtnHandoff``
separately from ``dtnAdmitted``. The first event is a request to the bundle
agent.

Enable ``MaritimeDtnSink`` at the receiving end.
:ned:`MarineDtnObservationSink` checks the observation inside the delivered
bundle. In ``showcases/scheduledobservation``, sequence 1 from source 42 is
created at 4.430 s, reaches the gateway at about 5.685 s and reaches shore
around 14.002 s. Subtracting the gateway time would hide the first 1.255 s of
its journey.

See :doc:`ch-bundles` for the contact plan and the :docs:`gateway experiments
<showcases/maritime/gateways.html>` for matched delivery, deadline and
freshness comparisons.
