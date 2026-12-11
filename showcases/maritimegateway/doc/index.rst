Charted Underwater Monitoring
=============================

Two underwater sensors send timestamped observations to a buoy, which
queues and forwards them over Ethernet. The configurations isolate the
effects of acoustic contention, a closed shore service window, and
mobility along a prepared track.

.. figure:: media/qtenv-maritimegateway.png
   :align: center
   :width: 580px
   :alt: Survey track, fixed sensor and buoy with an Ethernet link to shore.

   ``ChartedMobility`` at initialization in Qtenv. The black line is
   the wired shore link. The orange line traces the survey route.

Running the Showcase
--------------------

Enable ``MaritimeObservationGatewayShowcases`` and run from
``showcases/maritimegateway``.

.. code-block:: sh

   result_dir=$(mktemp -d)
   for config in DirectPathUdp ContendedAcoustic BufferedSurface ChartedMobility; do
       inet -u Cmdenv -c "$config" -r 0..4 --result-dir="$result_dir" || exit 1
   done
   python3 analyze_gateway.py "$result_dir" --plot "$result_dir/comparison.png" \
       --records "$result_dir/records.csv" > "$result_dir/metrics.csv"

Open ``ChartedMobility`` in Qtenv to see the static track overlay.
Run ``inet -u Cmdenv -f survey-collection.ini`` for the separate
sensor-to-survey-vehicle collection scenario.

Results
-------

.. figure:: media/comparison.png
   :align: center
   :width: 100%
   :alt: Contention prevents delivery and buffering adds about 12 s of queueing.

   Five runs per configuration. Only delivered records contribute
   to the delay breakdown. The wired hop is too short to see at this scale.

The direct-path, buffered, and mobile cases each deliver all eight
offered observations. In the contention case, the equal-power frames
overlap at the buoy and no observation reaches shore. The buffered
case retains successful acoustic receptions until the surface service
window opens. Its mean end-to-end delay rises from 0.971 s to 13.000 s.

The README lists the configuration changes and recorded metrics.
:download:`README <../README.md>`
The :download:`coastal observatory <../SurfaceObservatory.md>` comparison
uses the same workloads over separate wired UDP and VDE-TER shore paths.
