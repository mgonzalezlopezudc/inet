Charted Underwater Monitoring
=============================

Two underwater sensors transmit timestamped temperature observations to a
surface buoy, which buffers and forwards them over Ethernet to shore. Four
paired configurations isolate three core phenomena in maritime telemetry:
acoustic channel contention, a closed surface service window, and sensor
mobility along a charted survey track.

.. figure:: media/qtenv-maritimegateway.png
   :align: center
   :width: 580px
   :alt: Survey track, fixed sensor and buoy with an Ethernet link to shore.

   ``ChartedMobility`` at initialization in Qtenv. The black line shows the
   wired shore link, and the orange polyline traces the underwater survey
   route.

.. video:: maritimegateway-packets.mp4
   :width: 100%
   :align: center

   ``DirectPathUdp``, run 0. Follow two rounds of reports from the survey
   vehicle and the fixed sensor. The buoy sends each report on to shore over
   Ethernet.

Keeping a Ledger at the Buoy
----------------------------

The surface buoy bridges two links with very different service schedules. An
underwater hydrophone may finish receiving an acoustic frame while the shore
uplink is closed; by buffering the observation in local storage, the buoy
decouples acoustic reception from surface forwarding. The cost of that
decoupling is latency—an observation can grow stale while waiting for the
surface window to open.

To attribute end-to-end delay accurately for each observation identity, record
four timestamps—generation (:math:`t_{\text{gen}}`), buoy receipt
(:math:`t_{\text{buoy}}`), gateway submission (:math:`t_{\text{sub}}`), and
shore receipt (:math:`t_{\text{shore}}`)—and decompose the total age at shore
into three additive intervals:

.. math::

   D_{\text{e2e}} =
   \underbrace{(t_{\text{buoy}} - t_{\text{gen}})}_{\text{acoustic access, tx \& flight}} +
   \underbrace{(t_{\text{sub}} - t_{\text{buoy}})}_{\text{gateway queueing}} +
   \underbrace{(t_{\text{shore}} - t_{\text{sub}})}_{\text{shore hop}}

**Verify counts before computing averages.** Starting from an empty queue,
buffer conservation requires that admitted observations equal served records
plus queue drops plus remaining backlog:

.. math::

   Q(t) = N_{\text{admit}}(t) - N_{\text{served}}(t) - N_{\text{drop}}(t)

If no acoustic frames reach the buoy in the first place, opening the surface
service window earlier cannot recover them. Likewise, in the contention run
there are zero delivered records to average—reporting a zero delay would
falsely make total packet loss resemble instantaneous delivery. Across the
successful runs below, the paired means differ by roughly 12 s; inspecting the
records file confirms that nearly all of that increase lives in the gateway
queueing term.

Setting Up the Observatory
--------------------------

The network contains five hosts, though only ``survey`` (source 42) and
``sensor`` (source 43) generate measurements in the comparison; the surface
vessel serves as a chart landmark. The buoy carries an acoustic interface
facing the seabed instruments and an Ethernet interface facing shore, with an
IP configurator assigning addresses on both subnets.

Each instrument sends four temperature observations at five-second intervals.
Because both sources transmit identical payload bytes, every measurement is
uniquely identified by its *(source ID, sequence number)* pair—sequence 0 from
source 42 and sequence 0 from source 43 are independent observations.

At the buoy, ``MarineObservationGateway`` terminates the incoming underwater
UDP transfer, validates the observation, and admits it into a FIFO queue when
both entry and byte budgets permit. A separate outbound socket later submits
queued records on the shore subnet. Terminating and re-originating UDP at the
gateway gives the buoy explicit control over service windows—behavior an
ordinary IP router forwarding datagrams immediately could not replicate.

.. literalinclude:: ../omnetpp.ini
   :language: ini
   :lines: 92-106

Reconstructing the First Service Window
---------------------------------------

In ``DirectPathUdp``, the first instrument begins transmitting at 2 s and the
second at 4 s. Because both acoustic paths have equal slant range, propagation
preserves their 2 s separation at the buoy. In ``ContendedAcoustic``, the
second instrument instead starts at 2.2 s. With no random per-report jitter to
break phase lock, that 0.2 s offset repeats every five seconds so the second
equal-power frame consistently collides with the first while reception is still
underway.

``BufferedSurface`` restores the 2 s spacing but holds the surface service
window closed until 20 s. Because the final reports leave at 17 s and 19 s and
take just under 1 s to reach the buoy, all eight observations arrive before the
window opens. The gateway queue enforces two simultaneous limits—8 entries and
2,048 bytes—so larger payloads can trigger the byte cap before the entry cap.

With one submission per second starting at 20 s, the eight observations depart
at :math:`t_{\text{sub}} \in \{20, 21, \dots, 27\}\text{ s}` (mean
:math:`\bar{t}_{\text{sub}} = 23.5\text{ s}`), while their generation times
average :math:`\bar{t}_{\text{gen}} = 10.5\text{ s}`. Arrival order and service
rate alone therefore predict the mean end-to-end delay at shore:

.. math::

   \bar{D}_{\text{e2e}} \approx \bar{t}_{\text{sub}} - \bar{t}_{\text{gen}}
   = 23.5\text{ s} - 10.5\text{ s} = 13.0\text{ s}

As a quick diagnostic experiment, reduce the queue capacity to four entries:
always inspect admission losses before interpreting any apparent drop in mean
age among the surviving records.

Inspecting an Observation Packet in Qtenv
-----------------------------------------

Run ``DirectPathUdp`` in Qtenv to ``2.15 s`` to observe the first acoustic
observation crossing the charted bay from ``survey`` to ``buoy``:

.. figure:: media/qtenv-gateway-packet.png
   :align: center
   :width: 92%
   :alt: Live Qtenv capture of DirectPathUdp at 2.15 s showing (WirelessSignal)observation departing survey (10.1.0.1:1000) toward buoy and overheard by sensor.

   Live Qtenv view of ``DirectPathUdp`` at ``2.15 s``. Event ``#10`` at
   ``2.000 s`` transmits ``(WirelessSignal)observation`` from ``survey``
   (``10.1.0.1:1000``) across ``acousticMedium``; both ``buoy`` and the fixed
   ``sensor`` receive the physical signal, while only ``buoy`` delivers it up
   to ``MarineObservationGateway``.

Inspecting ``observation`` in Qtenv reveals the 23-byte Version 1 marine
observation header carried inside the UDP payload—including ``sourceId``
(``42`` for ``survey``, ``43`` for ``sensor``), ``sequence`` (``0``), original
creation timestamp (``2.000 s``), and payload length. Once ``buoy`` admits the
record, watch for a *second*, separate Ethernet/UDP packet departing ``buoy``
for ``shore`` carrying the exact same ``(sourceId, sequence)`` and original
creation timestamp.

Running the Showcase
--------------------

Enable ``MaritimeObservationGatewayShowcases`` and run from
``showcases/maritimegateway``:

.. code-block:: sh

   result_dir=$(mktemp -d)
   for config in DirectPathUdp ContendedAcoustic BufferedSurface ChartedMobility; do
       inet -u Cmdenv -c "$config" -r 0..4 --result-dir="$result_dir" || exit 1
   done
   python3 analyze_gateway.py "$result_dir" --plot "$result_dir/comparison.png" \
       --records "$result_dir/records.csv" > "$result_dir/metrics.csv"

Open ``ChartedMobility`` in Qtenv to inspect the static survey track overlay,
or run ``inet -u Cmdenv -f survey-collection.ini`` to explore the separate
sensor-to-survey-vehicle collection scenario.

Results
-------

.. figure:: media/comparison.png
   :align: center
   :width: 100%
   :alt: Contention prevents delivery and buffering adds about 12 s of queueing.

   Five runs per configuration. Only delivered records contribute to the delay
   breakdown; at this scale the wired Ethernet hop is too brief to resolve.

``DirectPathUdp``, ``BufferedSurface``, and ``ChartedMobility`` each deliver
all eight offered observations. In ``ContendedAcoustic``, equal-power acoustic
frames overlap at the buoy and zero observations reach shore. In
``BufferedSurface``, the buoy successfully holds all eight acoustic receptions
until the 20 s service window opens, raising the mean end-to-end delay from
0.971 s to 13.000 s—matching the analytical prediction above.

The README details the configuration overrides and recorded metrics:
:download:`README <../README.md>`.
The :download:`coastal observatory <../SurfaceObservatory.md>` comparison
evaluates the same workloads over separate wired UDP and VDE-TER shore paths.
