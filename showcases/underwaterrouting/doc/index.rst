Underwater Forwarding at a Coastal Observatory
==============================================

A sensor at 200 m depth sends three observations to a sink 20 m below
the surface. Flooding forwards the first copy at each relay after
seeded jitter. Depth-based routing (DBR) prefers progress toward the
surface and can cancel a transmission after hearing an eligible
forwarder. Vector-based forwarding
(VBF) uses a fixed source-to-target pipe and a configured position estimate.

.. figure:: media/dense-forwarding.svg
   :align: center
   :width: 100%
   :alt: Both relays forward under flooding. Only relay A forwards under DBR.

   Forwarding paths for the three records in the dense runs. Horizontal
   spacing is exaggerated. The frame counts include the source transmissions.

What happens if the relay has to measure its depth? Compare these
configured positions with :doc:`live acoustic ranging <../../underwaterranging/doc/index>`.

Which relay should spend airtime?
---------------------------------

Start with a single observation in the dense layout. Flooding with
duplicate detection lets each relay transmit once. With two relays
that gives one source frame plus two relay frames. Repeat for three
observations and expect nine frames. Saving one relay transmission
per observation brings the total down to six. The saving depends on
whether the remaining relay can reach the sink.

**DBR uses a vertical difference.** Subtract the candidate's depth
from the depth in the received packet. A relay at 100 m hearing a
sender at 200 m makes 100 m of upward progress. A relay estimating
its depth as 130 m sees only 70 m of progress. Less progress means
a longer hold here. The hold gives a better candidate time to send
first. Suppression succeeds only if that copy can reach the waiting
relay before its timer fires.

**VBF uses a horizontal offset in this vertical layout.** Imagine
stretching a string from source to target. Measure the shortest
distance from the estimated relay position to that line. A 25 m
pipe admits a relay right on its edge in this experiment. Moving
the estimate just outside can remove the only available path while
leaving the physical radio link unchanged.

Try the void topology last. No timer or duplicate rule can repair a
gap when there is no reachable forwarder.

Following a broadcast through the network
-----------------------------------------

Start with the dense layout in ``UnderwaterRoutingComparison.ned``.
The sensor does not have a precomputed IP route through the relays.
The common configuration disables automatic static and default routes.
Each node instead runs ``MeasuredUnderwaterForwarder``. The application
decides what to do with a received observation. This makes the choice
of relay visible independently of IP route discovery.

.. literalinclude:: ../omnetpp.ini
   :language: ini
   :lines: 38-50

The source uses identifier 42 and offers the five-byte string
``water`` at 1, 6 and 11 s. A new sequence number distinguishes each
sample even though their payloads are identical. A forwarder preserves
that origin and sequence when it transmits a copy. Counting packets
by payload would collapse all three measurements. Counting all
receptions would credit duplicates as new data.

The initial forwarding budget permits one relay step. The two
candidates are alternatives. A route that needs both relays in
succession would require a different budget. Watch the submission
vectors at A and B alongside the sink's delivery vector. For DBR,
a reception at B followed by silence can be a successful suppression.
A missing reception at B is a different explanation for the same
silence.

Three controls for one forwarding decision
------------------------------------------

First remove B from useful range. With a single candidate there is
little opportunity to suppress a redundant transmission. This is the
best topology for studying how the holding time translates into
delay. Next restore B and look for additional frames per distinct
delivery. Finally remove both candidates from useful range. Counting
source submissions in this case distinguishes a routing void from
an application that never generated a record.

The VBF configuration expresses its pipe radius in millimeters.
Its 25,000 mm radius is only one part of the decision. Passing the
geometry test allows a node to compete. Its score and timer then
determine whether it actually sends. Avoid inferring pipe membership
just from which icon transmits first.

Compare efficiencies using both frames and airtime. The forwarding
profiles carry different information in their headers. Equal frame
counts need not occupy equal amounts of channel time. The later
AODV control changes the forwarding mechanism again by discovering
a unicast route before sending application data.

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

All three approaches deliver all records with one or two relays.
With two relays, flooding and VBF each send nine frames and produce three extra
receipts at the sink. DBR sends six frames and produces no extra
receipts. Without a relay, all three configurations deliver nothing.

The README reports the latency and airtime for each configuration.
:download:`README <../README.md>`

Static Relay Estimate Bias
--------------------------

With one relay, vary the position or depth supplied to the forwarding
application and keep the physical node fixed. A depth estimate 30 m
deeper adds 0.2 s to DBR delivery. A depth estimate equal to the source
depth prevents relaying. VBF forwards at the 25 m pipe boundary and
rejects an estimate 1 mm outside it. All three source packets reach the
relay in every run.

The :download:`README <../README.md>` contains the six configurations,
the summary command, and the measured results.

AODV on the Sparse Route
------------------------

With the AODV feature enabled, the alternate configuration forwards
unicast UDP through the single relay. The 200 ms acoustic estimate and
the default 40 ms estimate each deliver all three records. The shorter
estimate triggers a retry before the first route reply arrives. Moving
the relay out of range prevents delivery.

.. code-block:: sh

   inet --debug -u Cmdenv -f aodv.ini -c AodvAcoustic -r 0

The :download:`README <../README.md>` includes the controls and summary
command.
