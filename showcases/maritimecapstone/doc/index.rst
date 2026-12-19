Maritime End-to-End Capstone Showcase
=====================================

This flagship showcase unites four maritime tiers in a single reproducible
simulation:

1. **Hybrid Seabed Sensor (`sensor`, ``sourceId = 101``):** Dual blue-green
   ``OpticalInterface`` (``wlan[0]``) + ``AcousticInterface`` (``wlan[1]``)
   with adaptive energy-aware bearer selection and grounded
   ``StateBasedEpEnergyConsumer`` / ``SimpleEpEnergyStorage`` battery
   accounting.
2. **Moving Survey AUV (`auv`, ``sourceId = 202``):** Autonomous underwater
   vehicle cruising along a 1.5 m/s linear transect at :math:`z = -18\text{ m}`,
   streaming acoustic telemetry to the surface buoy while metering its own
   modem battery.
3. **Unified DTN Multi-Bearer Surface Buoy (`buoy`):** Collects observations
   from both underwater sources, admits them into ``BundleProtocolAgent`` via
   ``MarineDtnMultiBearerGateway`` (``exactRecordSelection = true``), and holds
   custody until the scheduled shore pass opens at :math:`t = 18\text{ s}`.
4. **Live 3D OpenSceneGraph Visualization (`Capstone3d`):** Attaches
   ``MaritimeOsgVisualizer`` with expanding turquoise acoustic wavefronts,
   blue-green optical beam cones, amber DTN custody beacons & transfer arcs,
   and the color-coded HUD legend (``displayLegend = true``) without altering
   any simulation outcome.

All scenario files live in ``showcases/maritimecapstone/``:
``MaritimeCapstone.ned``, ``omnetpp.ini``, ``interfaces.xml``, and
``analyze_capstone.py``.

Running the Showcase
--------------------

From ``showcases/maritimecapstone/`` with your OMNeT++ and INET environments
loaded:

.. code-block:: shell

   inet --release -u Cmdenv -c HybridDtnPass -r 0
   inet --release -u Cmdenv -c AcousticOnlyDtnPass -r 0
   inet --release -u Cmdenv -c Capstone3d -r 0
   python3 analyze_capstone.py results --plot-dir doc

To watch the full 3D seabed-to-shore mission interactively (acoustic
wavefronts, optical cones, DTN custody arcs, and the lower-left color legend),
launch ``Capstone3d`` in Qtenv:

.. code-block:: shell

   inet --release -u Qtenv -c Capstone3d -r 0

Verified Comparison Results
---------------------------

Both ``sensor`` (4 records at :math:`t = 1, 5, 9, 13\text{ s}`) and ``auv``
(4 records at :math:`t = 2.5, 7, 11.5, 16\text{ s}`) deliver all 8 observations
through the buoy's BPv7 custody store when the scheduled shore contact opens at
:math:`t = 18\text{ s}` (``pacingSeconds = "0.5"``).

.. list-table::
   :header-rows: 1
   :widths: 26 14 14 16 15 15

   * - Configuration
     - DTN Admitted
     - Shore Unique
     - Sensor Energy (J)
     - AUV Energy (J)
     - Buoy Energy (J)
   * - ``HybridDtnPass``
     - 8
     - 8
     - 4.34
     - 10.00
     - 1.92
   * - ``AcousticOnlyDtnPass``
     - 8
     - 8
     - 10.00
     - 10.00
     - 2.71
   * - ``Capstone3d``
     - 8
     - 8
     - 4.34
     - 10.00
     - 1.92

Key takeaways:

- **Optical offload cuts seabed sensor energy by 56.6%** (``4.34 J`` vs.
  ``10.00 J``) while reducing buoy underwater reception drain from ``2.71 J``
  to ``1.92 J``.
- **BPv7 store-and-forward custody** bridges the 18 s shore outage with zero
  loss across both stationary and mobile underwater sources.
- **Observer-only 3D invariance:** ``Capstone3d`` matches ``HybridDtnPass``
  scalar-for-scalar.

.. figure:: energy_comparison.svg
   :width: 90%
   :align: center

   Physical radio energy consumed by the seabed sensor, moving AUV, and surface
   buoy in ``HybridDtnPass`` vs. ``AcousticOnlyDtnPass`` (all 8 observations
   delivered to shore).

Multi-Hop Underwater Routing over Reservation MACs
--------------------------------------------------

``MaritimeCapstoneMultiHop`` adds a two-hop underwater collection tier
(``deepAuv`` at :math:`z = -90\text{ m}` → ``relay`` at
:math:`z = -40\text{ m}` → ``buoy`` at :math:`z = 0\text{ m}`) running U8
``UnderwaterDbr`` broadcast forwarding over two reservation MACs, while
``MaritimeCapstoneLocalizedVbf`` adds over-the-air 4-anchor acoustic ranging
driving live 3D ``UnderwaterForwarder`` (``hhVbf``) for both stationary and
moving relay AUVs:

- ``MultiHopFama``: ``AcousticFamaInterface`` with ``allowBroadcast = true``.
- ``MultiHopTLohi``: ``AcousticToneAccessInterface`` with a 4-channel
  orthogonal pilot bank (``pilotCount = 4``).
- ``MultiHopVbfLocalized``: stationary relay with over-the-air 4-anchor
  sequential acoustic ranging (``SyntheticRangingEndpoint`` →
  ``RuntimeRangePositionEstimator`` → ``RuntimePositionAdapter``) driving
  ``UnderwaterForwarder`` (``algorithm = "hhVbf"``, ``useLivePosition = true``)
  over Slotted FAMA. Static ``vbfX/Y/Z`` is deliberately ``(0, 0, 0)``, proving
  forwarding relies strictly on the live 3D fix (``estimateUnavailable = 0``).
- ``MobileLocalizedVbf``: moving relay AUV cruising at ``1.5 m/s`` with
  ``timestampAtMidpoint = true``, ``motionCompensation = true``, and
  ``deadReckoningFusion = true`` — maintains valid live 3D fixes and delivers
  **3 / 3** deep-AUV packets.
- ``MobileUncompensatedVbf``: identical moving relay AUV without motion
  compensation or DR fusion — static trilateration rejects the motion-skewed
  sequential ranges (``estimateUnavailable = 3``), dropping delivery to
  **0 / 3**.
- ``MobileLocalized3d``: attaches ``MaritimeOsgVisualizer`` following the
  moving relay AUV (``followMobility = "^.relay.mobility"``) through the
  4-anchor ranging field in Qtenv 3D while preserving exact ``3 / 3`` delivery
  invariance.

.. code-block:: shell

   for cfg in MultiHopFama MultiHopTLohi MultiHopVbfLocalized MobileLocalizedVbf MobileUncompensatedVbf MobileLocalized3d; do
     inet --release -u Cmdenv -c "$cfg" -r 0
   done
   python3 analyze_capstone.py results --plot-dir doc

.. figure:: multihop_comparison.svg
   :width: 92%
   :align: center

   Unique deep-AUV observations delivered to the surface buoy across all five
   multi-hop configurations, highlighting the 3/3 vs. 0/3 impact of mobile
   motion compensation and dead-reckoning fusion.

.. video:: maritimecapstone-packets.mp4
   :width: 100%
   :align: center

   ``MobileLocalizedVbf``, run 0. Follow the three observations through the
   moving relay. The first hop gets longer and the second gets shorter.
   Ranging exchanges are omitted.

.. video:: capstone-3d.mp4
   :width: 100%
   :align: center

   Live Qtenv 3D OpenSceneGraph recording of ``MobileLocalized3d`` showing all
   four non-coplanar ranging anchors, the moving relay AUV with live violet
   ranging fix overlays, expanding turquoise HH-VBF acoustic wavefronts, and
   the surface buoy sink.

3-Source Simultaneous Contention Study
--------------------------------------

``MaritimeCapstoneContention`` places three deep seabed sources (``srcA``,
``srcB``, ``srcC`` at :math:`z = -90\text{ m}`) transmitting simultaneously at
:math:`t = 1, 7, 13\text{ s}` (9 observations total) through ``relay`` to
``buoy`` via ``UnderwaterDbr``:

- ``ContentionUnscheduled`` (``AcousticInterface`` / ``AckingMac``): **0 / 9**
  delivered — simultaneous acoustic bursts collide completely.
- ``ContentionFama`` (``AcousticFamaInterface`` with ``allowBroadcast = true``):
  **0 / 9** delivered — broadcast frames bypass RTS/CTS floor acquisition in
  Slotted FAMA, so slot-aligned simultaneous broadcasts still collide.
- ``ContentionTLohi`` (``AcousticToneAccessInterface`` with a 5-channel
  orthogonal pilot bank): **9 / 9 (100%)** delivered — each contender detects
  the orthogonal pilot count, backs off across contention rounds, and transmits
  collision-free.

.. code-block:: shell

   for cfg in ContentionUnscheduled ContentionFama ContentionTLohi; do
     inet --release -u Cmdenv -c "$cfg" -r 0
   done
   python3 analyze_capstone.py results --plot-dir doc

.. figure:: contention_comparison.svg
   :width: 90%
   :align: center

   3-source simultaneous underwater contention comparison: orthogonal-pilot
   T-Lohi resolves all 9 bursts cleanly while unscheduled and broadcast-FAMA
   transmissions collide.

.. video:: mac-contention.mp4
   :width: 100%
   :align: center

   Synchronized animation comparing ``ContentionUnscheduled`` (0/9),
   ``ContentionFama`` (0/9), and ``ContentionTLohi`` (9/9 resolved via
   distinct-frequency pilot tones).

Smart Ocean Observatory
-----------------------

The seabed sensor and a mobile AUV send six observations through a buoy.
Five take a coastal link. The oldest waits for an allocated satellite
transfer and arrives last. A ground relay stores both streams until
the scheduled contact with shore.

.. figure:: ../report/path.svg
   :width: 100%
   :align: center

   The gateway chooses a service for each record. The shore sink checks
   its original source, sequence number and age.

From ``showcases/maritimecapstone``, run the paired controls with the
release library and the OMNeT++ and INET environments loaded.

.. code-block:: shell

   out=$(mktemp -d)
   python3 observatory.py --run "$out/runs"

Open the :download:`illustrated report <../report/index.html>` for the
recorded example, or load ``Observatory.json`` from the run directory in
the :download:`interactive replay <../replay.html>`. Compare ``Waves`` with
``WaveFallback`` to see when acoustic transmission recovers a missed optical
observation and how much additional energy the radios draw.

Eight paired maritime missions
------------------------------

Open the :download:`illustrated mission report <../missions/index.html>`
or its :download:`print edition <../missions/report.pdf>`. The
:download:`interactive comparison <../missions/compare.html>`
includes all eight pairs. In the storm pair, follow the first seabed record at 64 s, then compare
the vehicle's transmission at 71 s during the acoustic noise pulse.

To reproduce the eight pairs from ``showcases/maritimecapstone/missions``,
run the following commands with the INET and OMNeT++ environments loaded.

.. code-block:: shell

   out=$(mktemp -d)
   python3 run.py --run "$out/runs" --report "$out/report"

Open ``runs/compare.html`` and load ``runs/missions.json`` to select
any pair. The source and buoy trajectories are reconstructed from the
configuration. Packet arrivals and battery levels come from INET results.

Related Guides
--------------

- :doc:`Maritime Seabed-to-Shore Tutorial </tutorials/maritime/doc/index>`
- :doc:`Maritime Learning Map, Model Decision Matrix & Glossary </tutorials/maritime/doc/learning-map>`
- :doc:`Interactive Maritime Physics Explorer </tutorials/maritime/doc/explorer>`
- :doc:`VDE-SAT LEO Constellation Pass Handover </showcases/vdes/constellation/doc/index>`
