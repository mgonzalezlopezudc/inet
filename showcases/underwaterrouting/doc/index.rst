Underwater Forwarding at a Coastal Observatory
==============================================

A sensor at 200 m depth sends three observations to a sink 20 m below
the surface. Flooding forwards the first copy at each relay after
seeded jitter. Depth-based routing (DBR) prefers progress toward the
surface and can cancel a
transmission after hearing an eligible forwarder. Vector-based forwarding
(VBF) uses a fixed source-to-target pipe and a configured position estimate.

.. figure:: media/dense-forwarding.svg
   :align: center
   :width: 100%
   :alt: Both relays forward under flooding. Only relay A forwards under DBR.

   Forwarding paths for the three records in the dense runs. Horizontal
   spacing is exaggerated. The frame counts include the source transmissions.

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
