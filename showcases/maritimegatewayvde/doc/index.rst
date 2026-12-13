Observation Forwarding over VDE-TER
===================================

An underwater sensor sends a UDP observation to a vessel by acoustic
radio. The vessel submits acknowledged VDE-TER short data to the base
station, which forwards the observation over UDP to the shore sink.

.. figure:: media/vde-path.svg
   :align: center
   :width: 100%
   :alt: Message 92 travels to the base station and Message 13 returns to the ship.

   The ship receives the acknowledgment over VDE-TER. The base station
   sends the observation to the final sink over a separate UDP link.

To see this distinction affect the order of arrivals, compare
:doc:`terrestrial, wired and satellite paths <../adaptive/doc/index>`.

Who can confirm delivery?
-------------------------

An acknowledgment has a particular sender, recipient and scope.
Here the vessel asks for a terrestrial VHF data exchange (VDE-TER)
service. The base station receives the data and can acknowledge that
exchange. The vessel learns the outcome only when the return message
arrives.

Track two branches from the base station. One carries the acknowledgment
back over the radio. The other passes the observation through a bridge
to a UDP receiver. The two branches use different resources. Delaying
the acknowledgment can leave shore receipt unchanged. Dropping the
forwarded datagram can leave the vessel with a successful completion
and the application with no observation.

**Test the distinction on paper.** Give the outbound UDP leg 10 ms
of delay and the acknowledgment a 1 s wait for radio service. Which
endpoint knows about the observation first? Reverse those delays and
check again. The local success count alone cannot establish event
order. Match the request to its completion and the observation identity
to its first shore receipt.

Connecting the underwater and VHF networks
------------------------------------------

The source and the shore sink sit on different IPv4 networks. In
between, a vessel and a base station exchange an application record
using station identifiers. There is no single UDP socket spanning
the three networks. The following settings from the inherited example
show where ownership passes from one service to the next.

.. literalinclude:: ../../../examples/maritimegatewayvde/omnetpp.ini
   :language: ini
   :lines: 54-68

At 1 s source 42 offers one temperature observation. The underwater
destination is the buoy's address 10.1.0.2 on port 2000. The ingress
module passes the decoded observation locally to ``ship.terApp``.
The gateway addresses station 244000001. At the other end the
receiver expects the ship identifier 244001001 and hands an accepted
record to ``shoreBridge``. The bridge sends a new datagram from
10.2.0.1 to 10.2.0.2 on port 3000.

In Qtenv expand the buoy and ship separately. The module reference
from the ingress to the TER application represents a local handoff
in this model. It adds no fourth radio link. Similarly, the receiver
and shore bridge together form the receiving end of the VHF service.
The separation makes it possible to measure each boundary independently.

Following a short data request
------------------------------

The vessel sends Message 92 on a random access channel (RAC).
The shore sends Message 13 back on the channel labeled ``ASC``
in the trace. A request can be pending while the application awaits the
response. The 30 s age setting belongs to the original observation.
Waiting for access has already consumed part of that budget when
the vessel sends.

Record four events in order of observation at their respective
modules. Count requests submitted by the ship, successful completions
reported there, handoffs at the base station and distinct records
received at shore. In this controlled workload the expected count
is one in each column. Equality of those totals does not resolve
the order of the last three events.

For a diagnostic exercise, predict which columns would change if
the UDP link after the bridge lost the packet. Then ask the same
question for a lost acknowledgment. The first case can be diagnosed
by comparing the bridge and sink. The second requires examining
the sender's pending request and its feedback.

Running the Showcase
--------------------

Enable ``MaritimeVdeGatewayShowcases`` and run from
``showcases/maritimegatewayvde``.

.. code-block:: sh

   inet --debug -u Cmdenv -c VdeTer -r 0..4

Open :download:`VdeTer.anf <../VdeTer.anf>` in the OMNeT++ IDE to chart
the gateway and final sink counters.

Results
-------

Each 24 s run submits one request, reports one successful TER
completion, and observes one distinct shore receipt. The base station
handoff and final UDP receipt are counted separately from the VDE
completion.

When two successful requests carry one object
---------------------------------------------

An observation may be larger than one short data request can carry.
The bulk configuration sends a 320-byte object as two records four
seconds apart. Both segments carry the same object identity and the
original generation time. The receiver has to assemble the bytes,
check the object's cyclic redundancy check (CRC) and enforce an
age limit. Counting segments as observations would double the
apparent application throughput.

Run all three cases from this directory. The first uses a 45 s
age limit at shore. The second shortens it to 12 s. The last sends
the final UDP datagrams to port 3001 while the application listens
on port 3000.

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

The last two rows would look identical in a graph of completed
objects. Inspect ``expiredObjects`` at ``shore.app[0]``. In the
short-age run the sink has enough state to expire an incomplete
object. With the unbound port no segment reaches the application,
so it has nothing to expire. These controls localize the failure
to different sides of the receiving socket.

For a workload that reaches shore intact but sometimes too late,
compare :doc:`../../maritimegateway/freshness/doc/index`.

The README defines the gateway and shore counters.
:download:`README <../README.md>`
