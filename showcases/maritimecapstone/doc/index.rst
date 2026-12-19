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
   python3 analyze_capstone.py results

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

Multi-Hop Underwater Routing over Reservation MACs
--------------------------------------------------

``MaritimeCapstoneMultiHop`` adds a two-hop underwater collection tier
(``deepAuv`` at :math:`z = -90\text{ m}` → ``relay`` at
:math:`z = -40\text{ m}` → ``buoy`` at :math:`z = 0\text{ m}`) running U8
``UnderwaterDbr`` broadcast forwarding over two reservation MACs:

- ``MultiHopFama``: ``AcousticFamaInterface`` with ``allowBroadcast = true``.
- ``MultiHopTLohi``: ``AcousticToneAccessInterface`` with a 4-channel
  orthogonal pilot bank (``pilotCount = 4``).
- ``MultiHopVbfLocalized`` (``MaritimeCapstoneLocalizedVbf``): combines
  over-the-air 4-anchor sequential acoustic ranging
  (``SyntheticRangingEndpoint`` → ``RuntimeRangePositionEstimator`` →
  ``RuntimePositionAdapter``) with ``UnderwaterForwarder``
  (``algorithm = "hhVbf"``, ``useLivePosition = true``) over Slotted FAMA.
  The relay's static ``vbfX/Y/Z`` is deliberately set to ``(0, 0, 0)``, proving
  forwarding relies strictly on the live 3D acoustic fix (``estimateUnavailable = 0``).

.. code-block:: shell

   inet --release -u Cmdenv -c MultiHopFama -r 0
   inet --release -u Cmdenv -c MultiHopTLohi -r 0
   inet --release -u Cmdenv -c MultiHopVbfLocalized -r 0
   python3 analyze_capstone.py results

All three multi-hop configurations deliver **3 / 3** deep-AUV observations via
``relay.app[0]`` (``relaySubmitted = 3``) to ``buoy.app[0]``
(``sinkUnique = 3``).

Related Guides
--------------

- :doc:`Maritime Seabed-to-Shore Tutorial </tutorials/maritime/doc/index>`
- :doc:`Maritime Learning Map, Model Decision Matrix & Glossary </tutorials/maritime/doc/learning-map>`
- :doc:`Interactive Maritime Physics Explorer </tutorials/maritime/doc/explorer>`
- :doc:`VDE-SAT LEO Constellation Pass Handover </showcases/vdes/constellation/doc/index>`
