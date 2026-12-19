Observation Forwarding over VDE-TER
===================================

An underwater sensor transmits a UDP temperature observation acoustically to a
surface vessel. The vessel submits an acknowledged terrestrial VHF Data
Exchange (VDE-TER) short data request to a coastal base station, which bridges
the recovered observation over UDP to the shore sink.

.. figure:: media/vde-path.svg
   :align: center
   :width: 100%
   :alt: Message 92 travels to the base station and Message 13 returns to the ship.

   The vessel receives its VDE-TER acknowledgment over VHF radio while the base
   station forwards the observation to the shore sink over an independent UDP
   link.

.. figure:: media/qtenv-vdegateway.png
   :align: center
   :width: 88%
   :alt: Qtenv canvas of AcousticToVdeTer showing the seabed sensor, surface buoy, and VDE vessel in the blue offshore ocean communicating with the coastal base station, shore bridge, and shore sink on the light-gray shore.

   ``VdeTer`` opened in Qtenv, showing the seabed acoustic sensor, surface buoy,
   and vessel offshore alongside the coastal VDE base station, bridge, and
   shore sink.

To see how separating radio completion from final shore receipt can reorder
arrivals across multiple bearers, compare
:doc:`terrestrial, wired and satellite paths <../adaptive/doc/index>`.

.. video:: maritimegatewayvde-packets.mp4
   :width: 100%
   :align: center

   ``VdeTer``, run 0. Follow address resolution, the acoustic report, the
   VDE-TER transfer and the shore bridge. Notice when the radio acknowledgment
   returns.

Who Can Confirm Delivery?
-------------------------

Every acknowledgment has a specific sender, recipient, and scope. Here, the
vessel invokes a VDE-TER short data service; when the coastal base station
receives the uplink, it returns a radio-layer acknowledgment to the vessel. The
vessel learns that the radio transfer succeeded only when that return message
arrives.

From the base station onward, the event graph splits into two independent
branches using separate resources:

1. **Return branch:** the base station sends the VDE-TER acknowledgment back
   over the VHF channel to the ship.
2. **Forward branch:** the base station hands the decoded observation to a
   bridge that sends a UDP datagram to the shore sink.

Because these branches decouple, delaying the radio acknowledgment leaves shore
receipt unchanged, whereas dropping the forwarded UDP datagram leaves the ship
reporting a successful VDE-TER completion even though the shore application
received nothing.

**Test the ordering on paper.** Give the outbound UDP leg 10 ms of delay and
the radio acknowledgment a 1 s wait for channel service—which endpoint knows
about the observation first? Now reverse those two delays. A local success
counter at the ship cannot establish end-to-end event order; you must correlate
each radio request with its completion and match each observation identity to
its first shore receipt.

Connecting the Underwater and VHF Networks
------------------------------------------

The seabed sensor and shore sink sit on disjoint IPv4 subnets, bridged in the
middle by a VDE-TER link addressed via Maritime Mobile Service Identities
(station IDs) rather than IP addresses. No single UDP socket spans all three
segments. The inherited configuration below marks each ownership handoff:

.. literalinclude:: ../../../examples/maritimegatewayvde/omnetpp.ini
   :language: ini
   :lines: 54-68

At 1 s, source 42 generates a temperature observation addressed to the buoy at
10.1.0.2 on port 2000. The ingress module decodes the record and passes it
locally to ``ship.terApp``, which addresses coast station 244000001. At shore,
the receiver expects ship identifier 244001001 and hands the accepted record to
``shoreBridge``, which originates a new UDP datagram from 10.2.0.1 to 10.2.0.2
on port 3000.

Expanding the buoy and ship in Qtenv confirms that the reference from ingress
to the TER application models a local intra-station handoff—not a fourth radio
link. Likewise, the VHF receiver and ``shoreBridge`` form the receiving side of
the coastal service, cleanly separating measurement boundaries.

Following a Short Data Request
------------------------------

The vessel transmits Message 92 on a random access channel (RAC), and the coast
station replies with Message 13 on the channel labeled ``ASC`` in the trace.
While awaiting that reply, the request remains pending at the ship. Meanwhile,
the observation's 30 s age budget is anchored to its original subsea generation
time—any time spent waiting for acoustic and VHF access already draws down that
budget before the message leaves the vessel.

Track four counters across the system: requests submitted by the ship,
successful completions reported at the ship, handoffs at the base station, and
distinct records received at shore. In this controlled single-packet run, all
four columns equal 1—yet identical totals still do not reveal the relative
order of the final three events.

As a diagnostic exercise, predict which columns change when the post-bridge UDP
link drops the packet versus when the VHF acknowledgment is lost. The first
failure shows up immediately as a gap between base handoffs and shore receipts;
the second requires inspecting the ship's pending request state and return
feedback.

Running the Showcase
--------------------

Enable ``MaritimeVdeGatewayShowcases`` and run from
``showcases/maritimegatewayvde``:

.. code-block:: sh

   inet --debug -u Cmdenv -c VdeTer -r 0..4

Open :download:`VdeTer.anf <../VdeTer.anf>` in the OMNeT++ IDE to inspect the
gateway and shore sink counters side by side.

Results
-------

Each 24 s run submits one VDE-TER request, records one successful TER
completion at the ship, and observes one distinct receipt at shore, with base
station handoffs and final UDP receipts accounted separately from VHF
completion.

Inspecting VDE-TER and AIS Packets in Qtenv
-------------------------------------------

Run ``VdeTer`` in Qtenv to watch the ship's VHF radio transmissions arriving at
the coastal base station in Qtenv's bottom packet log:

.. figure:: media/qtenv-vdegateway-packets.png
   :align: center
   :width: 92%
   :alt: Live Qtenv capture of VdeTer showing repeated AIS VHF burst messages from ship to baseStation alongside the offshore ocean and coastal shore topology.

   Live Qtenv view of ``VdeTer``. The packet log captures repeated
   ``AIS VHF burst`` transmissions (protocol ``AIS VHF frame Message``) from
   ``ship`` to ``baseStation`` alongside the acoustic-to-VDE-TER observation
   flow; inspect any row to compare its VHF link framing against the bridged
   shore UDP datagram.

When Two Successful Requests Carry One Object
---------------------------------------------

Real observations often exceed the payload of a single short data message. The
bulk configuration segments a 320-byte object into two records transmitted 4 s
apart, both tagged with the same object identity and original generation
timestamp. At shore, the sink must reassemble the bytes, verify the object's
cyclic redundancy check (CRC), and enforce an end-to-end age limit. Counting
individual radio segments as completed observations would artificially double
application throughput.

Run all three bulk cases from this directory: ``BulkTer`` enforces a 45 s age
limit at shore, ``BulkTerShoreExpiry`` tightens it to 12 s, and
``BulkTerUnboundShorePort`` sends the bridged UDP datagrams to port 3001 while
the shore application listens on port 3000:

.. code-block:: sh

   for c in BulkTer BulkTerShoreExpiry BulkTerUnboundShorePort; do
       inet --release -u Cmdenv -f bulk-observatory.ini -c "$c" -r 0 || exit 1
   done

.. list-table:: Seed-zero counts over 55 seconds
   :header-rows: 1

   * - Case
     - TER successes
     - Base handoffs
     - Objects complete
     - Objects expired
   * - Original
     - 2
     - 2
     - 1
     - 0
   * - Short age limit
     - 2
     - 2
     - 0
     - 1
   * - Unbound port
     - 2
     - 2
     - 0
     - 0

Looking solely at completed objects, the last two rows appear identical.
Inspecting ``expiredObjects`` on ``shore.app[0]`` breaks the tie: under the
short age limit, segments reach the application and create partial reassembly
state that subsequently expires; with the unbound port, zero segments enter the
socket, so the application has nothing to expire. Together, these controls
localize failures cleanly to opposite sides of the receiving socket.

For a scenario where every observation arrives intact yet some miss their
operational deadline, compare :doc:`../../maritimegateway/freshness/doc/index`.

The README defines all gateway and shore counters:
:download:`README <../README.md>`.
