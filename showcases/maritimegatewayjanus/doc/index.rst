JANUS Observations to Shore
===========================

An underwater sensor stationed 150 m below the surface transmits JANUS baseline
packets to a surface buoy. Upon validating each acoustic reception, the buoy
maps the payload into a timestamped marine observation, hands it across UDP
loopback to its local gateway module, and forwards it to shore over Ethernet.

.. figure:: media/janus-path.svg
   :align: center
   :width: 100%
   :alt: The buoy timestamps a JANUS receipt and queues it for Ethernet delivery.

   The inset highlights the local UDP loopback handoff inside the buoy. Shore
   observation delay is measured from this surface handoff rather than from the
   subsea transmission.

.. figure:: media/qtenv-janusgateway.png
   :align: center
   :width: 82%
   :alt: Qtenv canvas of JanusObservationGateway showing the underwater JANUS sensor, relay receiver, surface buoy, and shore sink over blue water and light-gray shore.

   ``JanusObservation`` opened in Qtenv, showing the seabed JANUS transmitter
   and acoustic receiver in the blue ocean zone bridged by the surface buoy to
   the shore sink.

.. video:: maritimegatewayjanus-packets.mp4
   :width: 100%
   :align: center

   ``JanusObservation``, run 0. The first observation waits 600 ms at the
   buoy. The second can leave immediately. The local handoff separates the
   JANUS and Ethernet transmissions.

Where Does an Observation Begin?
--------------------------------

In this architecture, the underwater acoustic frame and the shore-bound
observation have distinct lifecycles. The buoy's receiver must first decode and
validate a JANUS baseline packet before the adapter constructs an observation
record and stamps it with the buoy's current time. A local UDP loopback datagram
then delivers that record to the gateway queue on the same host—introducing no
second acoustic traversal.

Because the wired shore service window opens at :math:`t_{\text{open}} = 4\text{ s}`,
any record arriving earlier incurs a deterministic gateway wait:

.. math::

   W_{\text{gw}} = \max\!\left(0,\, t_{\text{open}} - t_{\text{rx}}\right)

The first observation is created at :math:`t_{\text{rx},1} = 3.4\text{ s}` and
must therefore wait at least :math:`4 - 3.4 = 0.6\text{ s}`. The second arrives
at :math:`t_{\text{rx},2} = 9.4\text{ s}`, while the shore window is already
open and the queue is idle, so it experiences only the local handoff and onward
service. The 6 s interval between the two buoy receipts directly reflects their
creation spacing at the surface.

**Reframing the measurement question.** An oceanographer who needs the elapsed
time since a sample was *acquired* on the seabed requires either an embedded
source timestamp or a trace-level match back to the subsea event. Simply adding
the acoustic propagation time (:math:`150\text{ m} / 1500\text{ m/s} = 0.1\text{ s}`)
would still omit channel-access listening and frame serialization.

Tracing the Protocol Boundary
-----------------------------

Although the underwater receiver and the IP gateway reside on the same physical
buoy, the simulation models them as separate functional layers. The acoustic
receiver speaks JANUS baseline packets, whereas the shore sink expects a
structured marine observation carrying a source ID, sequence number, timestamp,
and payload. The loopback handoff bridges those two representations.

Each JANUS baseline packet carries 8 bytes. After a valid reception, the mapper
prepends a local event byte to produce a 9-byte application payload, assigns
source number 77, and increments sequence numbers starting from zero. Because
that event byte and observation envelope are synthesized at the buoy, a raw
capture of the underwater acoustic frame does not contain them.

.. literalinclude:: ../omnetpp.ini
   :language: ini
   :lines: 38-53

Read the socket addresses in pairs to keep the two UDP hops straight:
``MarineJanusUdpForwarder`` sends from loopback port 1000 to port 2000;
``MarineObservationGateway`` listens on port 2000 and transmits out its
Ethernet interface at 10.2.0.1; and the shore sink listens at 10.2.0.2 on port
3000. Seeing two UDP transfers for the same sequence number is therefore normal
and expected—count only the final shore receiver when tallying delivered
reports.

Predicting the Queue Trace
--------------------------

Each JANUS transmission follows a deterministic three-stage acoustic timeline
consisting of channel listening (:math:`T_{\text{listen}} = 2.2\text{ s}`),
frame transmission (:math:`T_{\text{tx}} = 1.1\text{ s}`), and propagation
(:math:`d/c = 150 / 1500 = 0.1\text{ s}`):

.. math::

   t_{\text{rx}} = t_{\text{offer}} + T_{\text{listen}} + T_{\text{tx}} + \frac{d}{c}
   = t_{\text{offer}} + 2.2 + 1.1 + 0.1 = t_{\text{offer}} + 3.4\text{ s}

With the first packet offered at 0 s and the second 6 s later, their final bits
reach the buoy at 3.4 s and 9.4 s, respectively.

The gateway queue holds at most 1 record and enforces a separate 32-byte limit,
with shore service open from 4 to 11 s. Sketching queue occupancy over time
shows a single pulse: occupancy jumps to 1 at 3.4 s and drains back to 0 at
4 s, after which the 9.4 s record passes straight through. A coarse periodic
queue sampler could easily miss that second handoff entirely.

**Try delaying the service opening to 10 s.** Both acoustic receptions would
then arrive before the first departure, causing the second observation to
encounter a full queue. Always audit baseline receptions, gateway admissions,
and shore deliveries in sequence—a clean underwater reception never guarantees
that a record survived the surface buffer.

Running the Showcase
--------------------

Enable ``MaritimeJanusGatewayShowcases`` and run from
``showcases/maritimegatewayjanus``:

.. code-block:: sh

   inet -u Cmdenv -c JanusObservation -r 0

Results
-------

The buoy receives the two JANUS baseline packets at 3.4 s and 9.4 s. The first
observation waits in the gateway queue until the wired service window opens at
4 s, whereas the second is forwarded immediately. The shore sink reports delay
measured from each buoy receipt timestamp.

Measuring the Handoff in Qtenv
------------------------------

Run ``JanusObservation`` in Qtenv until ``12 s`` to watch the complete
three-stage packet pipeline for both observations in a single view:

.. figure:: media/qtenv-janusgateway-packets.png
   :align: center
   :width: 92%
   :alt: Live Qtenv capture of JanusObservation at 12 s showing all six message hops across two observations: JANUS baseline, JANUS observation, and UDP shore observation.

   Live Qtenv view of ``JanusObservation`` at ``12 s``. Notice how six packet
   log entries trace both observations end to end: events ``#28`` (``2.200 s``)
   and ``#77`` (``8.200 s``) carry ``JANUS baseline`` from ``sensor`` to
   ``receiver``; events ``#33`` (``3.400 s``) and ``#82`` (``9.400 s``) hand
   ``JANUS observation`` into ``buoy``; and events ``#45`` (``4.000 s``,
   after a 0.6 s wait) and ``#94`` (``9.400 s``, immediate) forward the
   resulting UDP ``observation`` from ``10.2.0.1:2001`` to ``shore``
   (``10.2.0.2:3000``).

Pause Qtenv just after 3.4 s and inspect the buoy: the acoustic frame has
completed, the forwarder has sent its local UDP datagram, and the gateway
already buffers the observation while the shore sink still shows zero receipts.
Advance past 4 s and watch the gateway's submission count and the sink's unique
receipt count increment together.

Repeat the same three checkpoints for the second observation. Offered subsea at
6 s and timestamped at the buoy at 9.4 s, its first 3.4 s of underwater latency
are absent from the shore delay metric. That convention is exact for evaluating
gateway service time, but it would understate the latency of an end-to-end
subsea sampling system.

**Compare against a source-timestamped path.** In
:doc:`../../scheduledobservation/doc/index`, the seabed sensor creates the
observation *before* acoustic transmission and the gateway preserves that
original timestamp across format conversions. Always align timestamp
definitions before plotting delays from two architectures on the same axis—the
point at which a sample becomes an observation is an explicit modeling choice.

The README documents the payload mapping and timestamp conventions:
:download:`README <../README.md>`.
