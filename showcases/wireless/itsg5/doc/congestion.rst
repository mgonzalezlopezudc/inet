Decentralized congestion control
================================

Replay the same burst at an ITS-G5 interface with local decentralized
congestion control (DCC) enabled and disabled. The sender offers 40
broadcast packets of 1,200 bytes at 4 ms intervals starting at 120 ms.
The receiver sits 60 m away. This one-way access-level replay holds the
traffic fixed so that the effect of admission is visible.

.. figure:: figures/load-topology.png
   :align: center
   :alt: Qtenv canvas showing the shared radio medium above the sending and receiving vehicles.

   The two-station replay topology in Qtenv.

.. code-block:: sh

   for run in 0 1 2 3 4 5; do
       inet --debug -u Cmdenv -c Load -r "$run" \
           --cmdenv-express-mode=false --cmdenv-log-level=info \
           > "load-$run.log"
   done

Runs 0–2 enable local DCC at the sender. Runs 3–5 disable it. Pair runs
0 and 3, 1 and 4, and 2 and 5 to match seed sets across the 2.2 s runs.
The log lines beginning with ``ITS-G5 offered`` record the packet ID,
submission time, destination, class, and length. Within each pair, the
40 records match.

.. list-table:: Results per run, identical across the three seed pairs
   :header-rows: 1

   * - Metric
     - DCC enabled
     - DCC disabled
   * - Packets delivered
     - 23
     - 40
   * - Sender airtime (ms)
     - 39.008
     - 67.840
   * - Sender deferral events
     - 39
     - 0
   * - Packets expired in the sender's MAC queue
     - 17
     - 0
   * - Peak receiver channel busy ratio
     - 6.784%
     - 33.920%
   * - Mean delay of delivered packets (ms)
     - 390.396
     - 1.696

DCC spaces out the transmissions to enforce the airtime budget and
minimum off-time. Here that reduces channel occupancy and delays queued
packets long enough for some to expire. The receiver's peak channel
busy ratio is the maximum of the measurements over 100 ms windows. The
sender's measured busy ratio stays at zero because profile 1 measures
received energy and the receiver sends no traffic.

.. figure:: media/channel-busy-ratio.png
   :align: center
   :alt: DCC spreads the burst over a longer interval and lowers the peak receiver channel busy ratio from about 34 percent to about 7 percent.

   The busy-ratio trace for the matched seed set 0 pair.

Open :download:`ItsG5Congestion.anf <../ItsG5Congestion.anf>` in the
OMNeT++ IDE to compare the two busy-ratio traces at seed set 0. The chart
shows each 100 ms measurement at its report time and holds it until the
next report. Export the chart as an image or query the scalar results
for the per-run counts, airtime and delay.

.. code-block:: sh

   opp_charttool imageexport ItsG5Congestion.anf -f png -d results -o channel-busy-ratio
   opp_scavetool query -l -T s \
       -f 'module =~ "**.endpoint" OR (module =~ "**.sender.wlan.mac.hcf" AND name =~ "packetDropLifetimeExpired:count")' \
       results/Load-*.sca

In the :doc:`live road runs <profiles>`, GeoNetworking also exchanges
congestion information in single-hop broadcasts and computes a global
channel busy ratio. Inspect ``globalChannelBusyRatio:vector`` under each
station's ``router`` to follow that estimate.
