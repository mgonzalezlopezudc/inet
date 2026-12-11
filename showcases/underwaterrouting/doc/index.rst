Underwater Forwarding at a Coastal Observatory
==============================================

A sensor at 200 m depth sends three observations to a sink 20 m below
the surface. Flooding forwards the first copy at each relay after
seeded jitter. Depth-based routing (DBR) prefers progress toward the
surface and can cancel a
transmission after hearing an eligible forwarder.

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
   for config in FloodingSparse DbrSparse FloodingDense DbrDense FloodingVoid DbrVoid; do
       inet --debug -u Cmdenv -c "$config" -r 0 --result-dir="$result_dir" || exit 1
   done
   python3 summarize.py "$result_dir"

Results
-------

Both approaches deliver all three records with one or two relays.
With two relays, flooding sends nine frames and produces three extra
receipts at the sink. DBR sends six frames and produces no extra
receipts. Without a relay, both configurations deliver nothing.

The README reports the latency and airtime for each configuration.
:download:`README <../README.md>`
