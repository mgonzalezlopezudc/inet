Underwater Forwarding at a Coastal Observatory
==============================================

When an underwater sensor sits beyond single-hop acoustic range of a surface
sink, intermediate relays must decide whether—and when—to forward each broadcast
observation without wasting scarce acoustic airtime. In this showcase, a sensor
at 200 m depth transmits three observations toward a sink 20 m below the surface
across sparse, dense, and void relay topologies. We compare three stateless
broadcast-forwarding strategies: duplicate-suppressed flooding with seeded
jitter, Depth-Based Routing (DBR), which prioritizes upward progress toward the
surface and suppresses redundant relays, and Vector-Based Forwarding (VBF),
which restricts forwarding to a virtual routing pipe defined by configured
position estimates.

.. figure:: media/dense-forwarding.svg
   :align: center
   :width: 100%
   :alt: Both relays forward under flooding. Only relay A forwards under DBR.

   Forwarding paths for the three records in the dense runs (horizontal spacing
   is exaggerated for clarity). Frame counts include the original source
   transmissions.

What happens when a relay must estimate its own depth from live acoustic
measurements rather than a static configuration? Compare these configured
positions with :doc:`live acoustic ranging <../../underwaterranging/doc/index>`.

.. video:: underwaterrouting-packets.mp4
   :width: 100%
   :align: center

   ``DbrDense``, run 0. Follow two selected observations through relay A. The
   gap between arrows includes the relay’s forwarding delay.

Which relay should spend airtime?
---------------------------------

Consider a single observation in the dense two-relay layout. Flooding with
duplicate detection allows each relay to forward a given sequence number once,
producing one source frame plus two relay frames—three frames per observation,
or nine frames across three observations. Eliminating one redundant relay per
observation cuts total transmissions from nine to six, provided the surviving
relay can still reach the sink.

**DBR coordinates relays through vertical depth progress.** Upon receiving a
packet advertising the previous sender's depth :math:`d_{\text{prev}}`, a
candidate relay at depth :math:`d_{\text{self}}` computes its upward progress

.. math::

   \Delta d = d_{\text{prev}} - d_{\text{self}}.

Only candidates with positive progress (:math:`\Delta d > 0`) are eligible to
forward, and each schedules a holding time :math:`T_{\text{hold}}(\Delta d)`
that decreases monotonically with :math:`\Delta d`. Here, a relay at 100 m
hearing a sender at 200 m achieves :math:`\Delta d = 100\text{ m}`, whereas a
relay estimating its depth as 130 m sees only :math:`\Delta d = 70\text{ m}` and
therefore waits longer. That extra hold gives the shallower candidate time to
transmit first; if the deeper relay overhears that forwarded copy before its own
timer expires, it cancels its scheduled transmission.

**VBF constrains relays to a virtual routing pipe.** Imagine stretching a
straight line from the source :math:`\mathbf{p}_{\text{src}}` to the target
:math:`\mathbf{p}_{\text{dst}}` along unit vector
:math:`\hat{\mathbf{v}} = (\mathbf{p}_{\text{dst}} - \mathbf{p}_{\text{src}}) / \|\mathbf{p}_{\text{dst}} - \mathbf{p}_{\text{src}}\|`.
A relay at estimated position :math:`\hat{\mathbf{p}}` belongs to a virtual
cylinder of radius :math:`W` only if its perpendicular offset from the routing
axis satisfies

.. math::

   p_\perp = \bigl\|(\hat{\mathbf{p}} - \mathbf{p}_{\text{src}}) \times \hat{\mathbf{v}}\bigr\| \le W.

(Variants such as Hop-by-Hop VBF, or HH-VBF, re-anchor this pipe at each
intermediate forwarder rather than keeping a single end-to-end axis from source
to sink.) In this vertical geometry, :math:`p_\perp` is simply the horizontal
offset from the source-to-sink line. A 25 m pipe admits a relay sitting right on
its boundary, but nudging the position estimate just outside the cylinder
eliminates the only available path even though the underlying physical acoustic
link has not changed at all.

Finally, inspect the void topology last: no timer tuning or duplicate-suppression
rule can bridge a physical gap when no forwarder lies within communication
range.

Following a broadcast through the network
-----------------------------------------

Begin with the dense layout in ``UnderwaterRoutingComparison.ned``. Automatic
static and default IP routes are intentionally disabled in the common
configuration; instead, every node runs ``MeasuredUnderwaterForwarder``, which
implements the forwarding decision directly at the application layer so that
relay selection remains transparent and independent of IP route discovery.

.. figure:: media/qtenv-underwaterrouting.png
   :align: center
   :width: 90%
   :alt: Qtenv depth cross-section of UnderwaterRoutingComparison showing seabed source, mid-water relays relayA and relayB, and surface buoy sink sharing acousticMedium.

   Qtenv view of ``UnderwaterRoutingComparison`` showing the seabed ``source``,
   mid-water relays ``relayA`` and ``relayB``, and surface buoy ``sink``
   sharing ``acousticMedium``.

.. literalinclude:: ../omnetpp.ini
   :language: ini
   :lines: 38-50

The source carries identifier 42 and emits the five-byte payload ``water`` at
1, 6, and 11 s. An incrementing sequence number distinguishes each observation
even though the payload bytes are identical, and forwarders preserve both the
origin identifier and sequence number when relaying. Counting deliveries purely
by payload string would collapse all three observations into one, whereas
counting raw receptions would erroneously credit duplicate copies as new data.

The initial forwarding budget allows a single relay hop, making relays A and B
parallel alternatives rather than a two-hop chain (a multi-hop path requiring
both relays in series would need a larger hop budget). When diagnosing behavior,
inspect the submission vectors at relays A and B alongside the sink's delivery
vector: under DBR, a reception at B followed by silence indicates successful
suppression, whereas the absence of a reception at B points to a link failure
producing the same outward silence.

Three controls for one forwarding decision
------------------------------------------

Three topological controls isolate each mechanism cleanly. First, move relay B
out of range (the sparse case): with only one candidate, suppression cannot
occur, making this layout ideal for observing how DBR's holding time translates
directly into end-to-end latency. Second, restore relay B (the dense case) and
measure how many extra frames per distinct delivery each protocol generates.
Third, move both relays out of range (the void case): verifying that the source
still submits its three frames separates a genuine routing void from an
application that never generated traffic.

Note that the VBF configuration specifies its pipe radius in millimeters
(25,000 mm = 25 m). Passing the pipe-membership check only qualifies a relay to
contend; its desirableness score and holding timer still determine whether it
ultimately transmits, so do not infer pipe membership merely from which node
transmits first.

Evaluate protocol efficiency using both frame counts and total airtime. Because
Flooding, DBR, and VBF carry different control metadata in their headers, equal
frame counts do not necessarily consume equal channel airtime. The final AODV
control shifts away from stateless broadcast forwarding altogether by
discovering a unicast route before sending application data.

Inspecting Underwater Forwarding Packets in Qtenv
-------------------------------------------------

Run ``DbrDense`` in Qtenv to ``2.5 s`` to inspect the broadcast forwarding
packet emitted by the seabed source:

.. figure:: media/qtenv-dbr-packet.png
   :align: center
   :width: 92%
   :alt: Live Qtenv capture of DbrDense showing event #17 at 1.000 s broadcasting underwater observation from source to relayA, relayB, and sink on 255.255.255.255:5555.

   Live Qtenv view of ``DbrDense``. Event ``#17`` at ``1.000 s`` broadcasts
   ``underwater observation`` over UDP (``10.0.0.1:5555 -> 255.255.255.255:5555``)
   so both mid-water relays receive the packet simultaneously.

Opening ``underwater observation`` in Qtenv's packet inspector shows the
overlay header carried inside the UDP payload: the persistent ``originId``
(``42``), incrementing ``sequenceNumber``, remaining hop budget, creation
timestamp, and protocol-specific routing metadata—the previous forwarder's
depth for DBR, or the source/target/forwarder coordinates and pipe radius for
VBF and HH-VBF. Comparing which relay subsequently originates a new broadcast
entry in the packet log immediately reveals whether DBR suppression worked.

Running the Showcase
--------------------

Enable ``UnderwaterForwarding`` and run from ``showcases/underwaterrouting``.

.. code-block:: sh

   result_dir=$(mktemp -d)
   for config in FloodingSparse DbrSparse VbfSparse FloodingDense DbrDense VbfDense FloodingVoid DbrVoid VbfVoid; do
       inet --debug -u Cmdenv -c "$config" -r 0 --result-dir="$result_dir" || exit 1
   done
   python3 summarize.py "$result_dir"

Results
-------

All three forwarding protocols deliver all three observations in both the sparse
(one-relay) and dense (two-relay) topologies. In the dense topology, Flooding
and VBF each transmit nine frames in total and produce three duplicate receipts
at the sink, whereas DBR suppresses the redundant relay, transmitting only six
frames with zero extra receipts. In the void topology without a reachable relay,
all three configurations deliver nothing.

Complete latency and airtime measurements for every configuration are reported
in the :download:`README <../README.md>`.

Static Relay Estimate Bias
--------------------------

Holding the physical node positions fixed in the single-relay layout, we can
perturb the depth or position estimate supplied to the forwarding application to
quantify sensitivity to localization error. Supplying a depth estimate 30 m
deeper adds 0.2 s to DBR delivery latency because the reduced apparent upward
progress lengthens the holding timer; setting the depth estimate equal to the
source depth eliminates upward progress entirely and stops relaying. Under VBF,
the relay still forwards when its estimate sits exactly on the 25 m pipe
boundary, but rejects packets as soon as the estimate moves 1 mm outside it—even
though all three source packets reach the relay in every run.

The :download:`README <../README.md>` lists all six bias configurations, the
summary command, and the measured results.

AODV on the Sparse Route
------------------------

With the AODV feature enabled, an alternate configuration routes unicast UDP
traffic through the single relay. Both a 200 ms acoustic traversal-time estimate
and the default 40 ms estimate deliver all three records, but the overly short
40 ms terrestrial default triggers a premature route-request retry before the
first route reply has time to return across the acoustic channel. Moving the
relay out of range prevents delivery as expected.

.. code-block:: sh

   inet --debug -u Cmdenv -f aodv.ini -c AodvAcoustic -r 0

The :download:`README <../README.md>` includes the full set of AODV controls and
the summary command.
