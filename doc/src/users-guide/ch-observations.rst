.. _ug:cha:observations:

Marine observations and gateways
================================

In a real coastal observatory, a single seabed temperature reading rarely
crosses just one network. It may leave a sensor as an acoustic UDP datagram,
hop upward through a depth-based relay, wait in a buoy's memory queue, cross
the horizon as a VDE-SAT segment or a DTN bundle, and finally land on a shore
server over Ethernet. Along that journey, the *packets* change format, headers,
and addresses at every boundary—only the **observation** itself endures.

INET therefore treats a **marine observation** as a first-class data object
identified by its persistent pair ``(sourceId, sequence)`` and stamped with its
original **creation time** :math:`t_{\text{gen}}`. Always correlate end-to-end
events by ``(sourceId, sequence)``, and always measure information freshness
against :math:`t_{\text{gen}}`—never against the time the buoy happened to
forward it.

.. figure:: maritime/qtenv-maritimegateway.png
   :width: 88%
   :alt: Underwater sources send readings to a surface gateway with a link to shore.

   The charted coastal observatory in Qtenv (``showcases/maritimegateway``).
   Always inspect the buoy's receiving interface and its surface-facing gateway
   application separately: a queued record can sit inside the buoy while both
   radios look completely idle.

Age of Information and multi-bearer selection theory
----------------------------------------------------

Two quantitative ideas unify the observation gateway models:

1. **Age of Information (AoI):** At any time :math:`t`, the age of the
   operator's shore display is :math:`\Delta(t) = t - t_{\text{gen}}^{\text{latest}}(t)`.
   Between fresh arrivals, :math:`\Delta(t)` grows linearly at slope 1; each
   newly generated reading drops :math:`\Delta(t)` to its end-to-end delivery
   delay, creating a characteristic **sawtooth**. Duplicates of an already
   received observation—or older out-of-order readings—never reduce
   :math:`\Delta(t)`.
2. **Utility-based adaptive bearer selection:** When a source or gateway can
   choose among multiple links (such as acoustic vs. optical, or UDP vs.
   VDE-TER vs. VDE-SAT), it first filters out bearers that are unavailable or
   predicted to miss the record's deadline (:math:`t_{\text{now}} + \hat{D}_i
   \ge t_{\text{deadline}}`). Among eligible bearers, it ranks each bearer
   :math:`i` by expected delivery utility per unit delay or per unit energy:

   .. math::

      U_i^{\text{delay}} = \frac{\hat{p}_i}{\max(\hat{D}_i, \delta_{\text{tick}})},
      \qquad
      U_i^{\text{energy}} = \frac{\hat{p}_i}{\max(\hat{E}_i, E_{\text{floor}})}

   To avoid rapid ping-ponging between nearly tied bearers, a hysteresis
   ``bearerSwitchMargin`` :math:`m` keeps the previous bearer (if still
   eligible) unless a rival beats its score by strictly more than a factor of
   :math:`(1 + m)`.

.. figure:: maritime/aoi-and-bearers.svg
   :width: 100%
   :alt: Left: Age of Information sawtooth showing linear growth between fresh samples and why duplicates do not reset age. Right: Delay and energy utility bar comparison for acoustic versus optical bearers with hysteresis rule.

   Left: Age of Information sawtooth at shore—only a fresher ``(sourceId,
   sequence)`` resets the display age. Right: Adaptive bearer utility scores
   for the worked acoustic-vs.-optical example below, illustrating both delay
   and energy metrics alongside the hysteresis switching rule.

Choose what the sensor reports
------------------------------

Enable ``MaritimeObservationGateway``. :ned:`MarineObservationSource` supports
both periodic synthetic payloads and event-driven numeric time series loaded
from CSV. In ``examples/maritimegateway``, compare ``NumericEverySample`` with
``NumericThreshold`` in ``numeric-workload.ini``. Both read the same CSV of
absolute ``timeNs`` and ``valueC`` readings:

* **Change-threshold reporting** compares each incoming sample against the
  *last value that actually generated a report*, so gradual drift accumulates
  naturally. Starting from a reported :math:`12.0\,^\circ\text{C}`, subsequent
  samples of :math:`12.4`, :math:`12.8`, and :math:`13.2\,^\circ\text{C}` each
  step by only :math:`0.4\,^\circ\text{C}`—yet with a :math:`1.0\,^\circ\text{C}`
  threshold, the third sample crosses the threshold relative to
  :math:`12.0\,^\circ\text{C}` and triggers a report.
* **Silence watchdog (``maxSilence``)** forces a heartbeat report if too much
  time has elapsed since the last transmission, evaluated whenever a new sample
  is read (with no samples at all, ``maxSilence`` cannot invent one).

To amortize underwater framing overhead, enable **batching** by setting a
positive ``maxBatchItems`` on the source (with matching limits on
:ned:`MarineObservationSink`) and bounding collection delay with
``maxBatchWait``. Each batched item retains its own sample sequence number and
original creation timestamp: even if the outer batch crosses the water rapidly,
its earliest item has already aged during collection. Always check the sink's
per-item history and age limits alongside the outer record count.

Size and pace the gateway queue
-------------------------------

Whenever an observation crosses from one link technology to another, check its
**wire-size budget**. The version 1 observation header occupies **23 bytes**:

* On a 256-byte IPv4 path, subtracting 20 bytes (IPv4) and 8 bytes (UDP) leaves
  **205 bytes** of application payload after the 23-byte observation header.
* On the VDE-TER short service in ``examples/maritimegatewayvde``, the service
  accepts 217 application bytes *including* the 23-byte header, leaving only
  **194 bytes** of payload.

A record accepted cleanly on the acoustic ingress link can therefore exceed the
MTU of the outgoing surface bearer.

:ned:`MarineObservationGateway` terminates incoming UDP datagrams locally and
originates fresh datagrams on the surface subnet. Bind its input and output
addresses to the corresponding local interfaces, and size its buffer with
``queueCapacity`` (records) and ``queueByteCapacity`` (bytes)—both limits
apply simultaneously. ``serviceInterval`` paces outgoing submissions, while a
positive ``maxRecordAge`` enforces end-to-end expiry relative to original
creation time (expiring at equality; the default ``-1s`` disables age checks on
the basic gateway).

Enable ``MaritimeObservationGatewayShowcases`` and run ``DirectPathUdp``,
``ContendedAcoustic``, and ``BufferedSurface`` from
``showcases/maritimegateway``. Inspect ``ingress``, ``overflow``,
``expiredOnArrival``, ``expiredInQueue``, and ``submitted`` together: an empty
queue can mean either instant service or zero arrivals—always check ``ingress``
first.

Connect different underwater and surface services
-------------------------------------------------

INET's modular gateway adapters let you swap either side of the buoy without
rewriting the observation source or shore sink:

* **Imported acoustic channels (``MaritimeImportedChannelShowcase``):** Compare
  ``PairedDirect`` with ``ImportedChannel`` in
  ``showcases/maritimegatewayimport`` to isolate acoustic channel effects
  before tuning gateway queues.
* **JANUS-to-observation gateway (``MaritimeJanusGateway``):** Maps a validated
  JANUS baseline reception into a **brand-new** observation at the buoy. With
  ``MaritimeJanusGatewayShowcases``, run ``JanusObservation`` in
  ``showcases/maritimegatewayjanus``. Note that the new observation's timestamp
  starts at buoy reception, excluding the preceding JANUS acoustic transit.
* **VDES terrestrial and satellite gateways (``MaritimeVdeGateway``):** Start
  with ``MaritimeVdeGatewayExamples`` in ``examples/maritimegatewayvde``—the
  vessel submits a VDE-TER short request, and the coast station relays the
  decoded observation over shore UDP. ``MaritimeVdeGatewayShowcases`` adds
  ``VdeTer`` and the three ``bulk-observatory.ini`` controls in
  ``showcases/maritimegatewayvde``.

For large multi-segment objects (such as imagery or sonar snapshots), pair
:ned:`MarineBulkObservationSource` with :ned:`MarineBulkObservationSink`. In
``BulkTer``, two VDE segments carry a single 320-byte object; the sink delivers
the object only once both segments arrive with a valid checksum before expiry.
Comparing ``BulkTerShoreExpiry`` with ``BulkTerUnboundShorePort`` shows why
intermediate counters matter: both finish with zero complete objects, yet only
the former ever reaches the application layer to expire an incomplete object.

Rank available links with adaptive bearer selection
---------------------------------------------------

On :ned:`MarineMultiBearerGateway`, set ``exactRecordSelection = true`` so UDP
and VDE-TER compete for the exact same queued record. To balance freshness
against starvation, set ``udpOldestFirstInterval = 3``: the scheduler serves
two earliest-deadline records followed by one oldest-first record (breaking
ties by arrival order; ``0`` keeps strict FIFO, and any positive interval must
be at least ``2`` with a positive ``maxRecordAge``). Queued records hold their
slots until submitted or expired. (Note that the DTN gateway variant requires
the legacy selection policy.)

To enable adaptive bearer ranking on a dual-radio :ned:`MarineObservationSource`
(with distinct acoustic and optical IPv4 interfaces, destinations, and an
optical availability window):

.. code-block:: ini

   *.source.app[0].bearerSelectionMode = "adaptive"
   *.source.app[0].bearerUtilityMetric = "delay"
   *.source.app[0].adaptiveRecordAge = 10s
   *.source.app[0].acousticDeliveryProbability = 0.9
   *.source.app[0].acousticEstimatedDelay = 2s
   *.source.app[0].acousticAttemptEnergy = 1J
   *.source.app[0].opticalDeliveryProbability = 0.8
   *.source.app[0].opticalEstimatedDelay = 1s
   *.source.app[0].opticalAttemptEnergy = 0.2J

Both utility metrics require all six estimates (delivery probability, estimated
delay, and attempt energy for each bearer). With the numbers above:

* Under ``bearerUtilityMetric = "delay"``, sound scores
  :math:`0.9 / 2 = 0.45\text{ s}^{-1}` while light scores
  :math:`0.8 / 1 = 0.80\text{ s}^{-1}`, so light wins whenever its window is
  open and predicted arrival strictly precedes the deadline (arriving *exactly*
  on the deadline counts as too late).
* Under ``bearerUtilityMetric = "energy"``, scores divide probability by
  attempt energy bounded below by ``bearerEnergyFloor`` (giving
  :math:`0.90\text{ J}^{-1}` for sound vs. :math:`4.00\text{ J}^{-1}` for
  light).
* Setting ``bearerSwitchMargin = 0.1`` keeps the previous choice (while still
  eligible) unless the challenger beats it by more than 10%. Setting
  ``adaptiveRecordAge = 0s`` disables the deadline filter; a positive age is
  measured from the oldest sample in a batch. (The bulk source supports legacy
  mode only.) Remember that these six parameters are *configured estimates*—
  they do not auto-calibrate from measured delivery ratios.

On the gateway side, enable adaptive selection with both
``exactRecordSelection = true`` and ``bearerSelectionMode = "adaptive"``,
configuring the same three estimates for ``udp`` and ``ter``. On
:ned:`MarineSatMultiBearerGateway`, also supply the ``sat`` estimates: SAT is
eligible only when bound, idle (no outstanding request), and holding free space
in its submission history (a full history temporarily sidelines SAT while other
ready bearers remain eligible). Duplicate records matching a live SAT identity
are discarded prior to ranking without consuming a service interval; both the
history limit and record lifetime must be positive.

Trace a multi-bearer decision to shore
--------------------------------------

Enable ``AdaptiveObservationShowcase`` and explore
``showcases/maritimegatewayvde/adaptive`` (starting with ``ShoreSat`` for a
single observation over allocated satellite service). At the gateway, the
``bearerHandoff`` signal logs the chosen record alongside a local readiness
bitmask computed *before* the deadline filter:

* ``1`` = UDP ready, ``2`` = VDE-TER ready, ``4`` = VDE-SAT ready.
* A mask of ``7`` (:math:`1 + 2 + 4`) indicates all three bearers are locally
  ready (though a ready bearer can still drop out if its predicted arrival
  misses the deadline).

For TER and SAT, correlate ``bearerCompletion`` using *both* the bearer type
and the request ID over the socket's lifetime (the signal payload is borrowed
during emission), and always count shore reception separately—service
completion only confirms local socket handoff, not shore delivery.

.. figure:: maritime/qtenv-adaptive.png
   :width: 74%
   :alt: Qtenv canvas of the adaptive multi-bearer showcase combining underwater sensor, surface buoy gateway, coastal station, and satellite.

   ``ShoreSat`` in ``showcases/maritimegatewayvde/adaptive`` opened in Qtenv,
   showing the multi-bearer coastal and satellite topology.

.. figure:: maritime/sequence.svg
   :width: 100%
   :alt: Observation 1 reaches shore at 66.053 s, ahead of observation 0 at 96.421 s. Both services issue request 1.

   First two records in ``WeightedEnergy`` (run 0), with event times rounded to
   milliseconds. Notice how observation 1 overtakes observation 0 ashore even
   though both services issue request ID 1.

Follow the first two handoffs in the CSV trace of ``WeightedEnergy``: at
``64 s``, all three bearers are ready (mask ``7``) and the gateway hands
sequence ``0`` to SAT. When sequence ``1`` arrives while SAT is still busy, the
readiness mask drops from ``7`` to ``3`` (UDP + TER only), so TER carries the
newer observation ashore at ``66.053 s``—thirty seconds *before* sequence ``0``
finishes crossing SAT at ``96.421 s``. Because SAT and TER maintain independent
request counters, both assign **request ID 1**; joining solely on request ID
would scramble the two records. Always join on ``(bearer, requestId)`` for
service completion and ``(sourceId, sequence)`` for shore delivery. All four
observations arrive by the end of the run.

Forward through an underwater relay and store between contacts
--------------------------------------------------------------

To feed depth-based underwater routing directly into a surface gateway, enable
``MaritimeDbrHandoff`` and place :ned:`MarineDbrObservationForwarder` at the
seabed source. Inside the buoy, wire the DBR sink's ``observationOut`` gate
directly to ``observationIn`` on :ned:`MarineDbrObservationAdapter`, point
``gatewayModule`` to the local observation gateway (with a bound IPv4 address),
and match the DBR sink's ``maxAge`` to the gateway's ``maxRecordAge``. The
adapter preserves the original creation timestamp so the gateway applies its
standard queue admission and expiry rules faithfully. Enable
``ScheduledObservationShowcase`` in ``showcases/scheduledobservation`` and
compare ``DbrLive``, ``NoRelay``, and ``NoFix`` across the same four source
observations.

Finally, when the surface link itself is intermittent, add
``MaritimeDtnGateway`` (:ned:`MarineDtnMultiBearerGateway`, supporting legacy,
``exactRecordSelection``, and ``adaptive`` bearer policies across UDP,
VDE-TER, and BPv7 DTN) and ``MaritimeDtnSink`` (:ned:`MarineDtnObservationSink`).
Match ``dtnProducerId`` and ``dtnDestination`` to your local bundle agent and
shore EID, and remember that ``maxDtnAduBytes`` includes the 23-byte
observation header.

.. warning:: Common Pitfall — Local Handoff Does Not Equal Shore Delivery

   Always track local admission counters (``dtnHandoff``, ``dtnAdmitted``,
   ``vdeSubmitted``) separately from remote shore sink counters (``unique``,
   ``expiredAtDestination``). A bundle can be cleanly admitted into local
   custody on the buoy and still expire before the next contact opens or fail
   destination freshness checks ashore.

In ``showcases/scheduledobservation``, sequence ``1`` from source ``42`` is
generated on the seabed at ``4.430 s``, arrives at the surface gateway around
``5.685 s``, and reaches shore via scheduled DTN at ``14.002 s``. Measuring
only from gateway arrival would hide the first ``1.255 s`` of underwater
transit—always measure against creation time.

Consult :doc:`ch-bundles` for contact-plan authoring and browse the
:docs:`gateway showcases <showcases/maritime/gateways.html>` for matched
comparisons of delivery ratio, deadline compliance, and information freshness.
