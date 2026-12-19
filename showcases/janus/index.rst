JANUS Signaling
===============

NATO's **JANUS** standard (ANEP-87 Edition A, Version 1) defines a universal
digital acoustic signaling layer in the 9.44–13.6 kHz band so underwater assets
from different manufacturers can discover one another and exchange short
alerts. Start with :doc:`doc/propagation` to separate three fundamental instants
on the acoustic timeline: when transmission begins, when the leading wavefront
reaches the buoy, and when the full 1.1 s frame finishes arriving so the
receiver can verify the CRC. Carry that same timeline directly into
:doc:`doc/scheduling` to interpret 10-second single-repeat reservations.

These showcases share the same :ned:`AcousticRadioMedium` and half-duplex
:ned:`JanusNode` stack operating on the original JANUS band with 64-bit
(8-byte) baseline packets. Run the configurations from ``showcases/janus`` with
the OMNeT++ and INET environments loaded:

.. figure:: janus-frame-flow.svg
   :width: 100%
   :align: center

   NATO STANAG 4748 JANUS 64-bit baseline packet layout and end-to-end channel
   access pipeline from adaptive sensing to shore gateway ingestion.

.. toctree::
   :maxdepth: 1

   doc/propagation
   doc/contention
   doc/mobility
   doc/scheduling
   doc/wake

Reading the results and Qtenv captures
--------------------------------------

The propagation, contention, mobility and scheduling measurements use run 0,
seed set 0, over a 30 s simulation window. The wake experiment uses 12 s.
Qtenv projects the underwater scene onto the horizontal-distance and depth
plane. To reproduce the canvas views shown in these pages, use **Run Until**
with a stop time of ``2.31 s`` for ``PointToPoint`` or ``SimultaneousStart``,
or ``7.21 s`` for ``MobileNodes`` (the displayed clock shows the last processed
event). For uncluttered captures, disable next-event markers, message names,
and class names in Qtenv and pass
``'--*.visualizer.mediumVisualizer.displaySignals=false'`` so direct-send
arrows remain crisp without overlapping wave animations.

For exact microsecond timing, switch to ``Cmdenv`` with info-level logging and
query the generated scalar files with ``opp_scavetool``:

.. code-block:: sh

   inet -u Cmdenv -c PointToPoint -r 0 --cmdenv-express-mode=false --cmdenv-log-level=info > PointToPoint.log
   rg 'Transmission started:|Reception started:|Reception ended:' PointToPoint.log
   opp_scavetool query -l -T s -f 'name =~ "baselineReceived:count"' results/PointToPoint-*.sca

Join each transmission's ``id`` to the listener's reception ``transmissionId``
and subtract ``startTime`` values to verify propagation delay; read
``baselineReceived:count`` to count valid packets delivered to the application.

Reproducing the plots
---------------------

From ``showcases/janus``, using an OMNeT++ Python environment with
``omnetpp.scave``, NumPy, and Matplotlib installed, run:

.. code-block:: sh

   data=$(mktemp -d)
   for config in PointToPoint LowerSoundSpeed Contention SimultaneousStart MobileNodes; do
       inet -u Cmdenv -c "$config" -r 0 --result-dir="$data" \
           --cmdenv-express-mode=false --cmdenv-log-level=info > "$data/$config.log" || exit 1
   done
   python plot_results.py --results "$data"

The script writes three vector SVG charts into ``doc/figures``, correlating
departures and arrivals by transmission ID alongside MAC busy vectors and
listener delivery counts. Because each configuration plots a single seed-0 run,
the charts illustrate deterministic scenario mechanics rather than multi-seed
confidence intervals. Keep in mind that the straight-line acoustic medium and
abstract packet-level JANUS radio model timing and SNIR arbitration cleanly,
but require external acoustic calibration before making absolute field-range
predictions.
