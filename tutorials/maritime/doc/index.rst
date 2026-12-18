Maritime Seabed-to-Shore Tutorial
=================================

This step-by-step tutorial builds a complete **seabed-to-shore maritime sensor
network** from scratch in INET. Starting from a two-node acoustic link, each
step layers one core capability from the maritime stack (summarized in
``src/inet/Maritime.dox``):

1. **Step 1 — Seabed-to-Buoy Acoustic Link:** Configure an analytical underwater
   acoustic channel (``AcousticInterface`` + ``AcousticRadioMedium``) between a
   submerged sensor and a surface buoy.
2. **Step 2 — Observation Gateway to Shore:** Replace raw UDP traffic with the
   structured ``MarineObservationSource`` → ``MarineObservationGateway`` →
   ``MarineObservationSink`` pipeline so every observation keeps its origin ID,
   sequence number, and creation timestamp end to end.
3. **Step 3 — Hybrid Optical + Acoustic Ingress & Physical Energy:** Add a
   short-range blue-green ``OpticalInterface`` alongside the acoustic modem,
   enable adaptive bearer selection, and attach ``StateBasedEpEnergyConsumer``
   and ``SimpleEpEnergyStorage`` for grounded radio energy accounting.
4. **Step 4 — Delay-Tolerant Custody Delivery (BPv7):** Upgrade the buoy and
   shore nodes with ``BundleProtocolAgent``, ``BundleUdpCla``, and
   ``MarineDtnMultiBearerGateway`` so observations generated while shore
   connectivity is closed survive via store-and-forward custody transfers.
5. **Step 5 — 3D OpenSceneGraph Visualization:** Attach
   ``MaritimeOsgVisualizer`` to inspect expanding turquoise acoustic wavefronts,
   directional blue-green optical beam cones, and amber DTN custody transfer
   arcs in live 3D without altering simulation results.

All source files live in ``tutorials/maritime/``:
``MaritimeTutorial.ned``, ``omnetpp.ini``, and ``interfaces.xml``.

Running the Tutorial
--------------------

From the INET root with your OMNeT++ environment loaded:

.. code-block:: shell

   source setenv
   cd tutorials/maritime
   inet --release -u Cmdenv -c Step1 -r 0

Replace ``Step1`` with ``Step2``, ``Step3``, ``Step4``, or ``Step5``. To launch
the interactive 3D OpenSceneGraph scene in **Step 5**, use Qtenv:

.. code-block:: shell

   inet --release -u Qtenv -c Step5 -r 0

---

Step 1: Two-Node Acoustic Link
------------------------------

**Goal:** Send three 48-byte UDP datagrams from a seabed sensor at
:math:`z = -15\text{ m}` to a surface buoy at :math:`(20, 0, 0)\text{ m}` over
an analytical underwater acoustic medium.

``Step1AcousticLink`` in ``MaritimeTutorial.ned`` connects two ``StandardHost``
nodes through ``AcousticRadioMedium`` using ``AcousticInterface`` (10 kbps) and
``GlobalArp``:

.. code-block:: ini

   [Config Step1]
   network = Step1AcousticLink
   sim-time-limit = 12s

   *.sensor.numWlanInterfaces = 1
   *.buoy.numWlanInterfaces = 1
   **.wlan[0].typename = "AcousticInterface"
   **.wlan[0].bitrate = 10kbps
   **.wlan[0].radio.radioMediumModule = "acousticMedium"
   **.wlan[0].radio.receiver.analogModel.defaultSensitivity = -130dBm

**What to check:** After running ``Step1``, ``results/Step1-#0.sca`` records
``buoy.app[0] packetReceived:count = 3``. Because sound travels at
:math:`1500\text{ m/s}`, the 25 m slant path adds ~16.7 ms of propagation delay
on top of the acoustic frame airtime.

---

Step 2: Structured Observation Gateway to Shore
-----------------------------------------------

**Goal:** Carry structured observations with explicit identity and freshness
metadata from the seabed sensor, through a buffered surface buoy gateway, to a
coastal shore sink over Ethernet.

``Step2GatewayToShore`` extends ``Step1AcousticLink`` with a ``shore`` host
connected to ``buoy`` via a 100 Mbps ``EthernetLink``. The application stack
switches to:

- ``MarineObservationSource`` on ``sensor`` (``sourceId = 42``, 3 records of
  ``"temp=12.4C"`` every 3 s),
- ``MarineObservationGateway`` on ``buoy`` (16-record FIFO, 0.5 s pacing,
  20 s ``maxRecordAge``),
- ``MarineObservationSink`` on ``shore`` (counts unique ``(sourceId, sequence)``
  arrivals).

**What to check:** ``results/Step2-#0.sca`` reports
``shore.app[0] unique = 3`` and ``uniquePayloadBytes = 30``.

---

Step 3: Hybrid Optical + Acoustic Ingress & Grounded Energy
-----------------------------------------------------------

**Goal:** Combine a short-range blue-green optical link (``OpticalInterface``
on ``wlan[0]``) with the longer-range acoustic link (``AcousticInterface`` on
``wlan[1]``), select dynamically between them, and measure physical radio
energy consumption.

``Step3HybridOpticalAcoustic`` adds ``OpticalRadioMedium`` (520 nm, 20° beam
half-angle) and places ``sensor`` and ``buoy`` 10 m apart facing each other at
:math:`z = -5\text{ m}`:

- **Adaptive selection:** ``opticalAvailability = "0s 6s"`` keeps the optical
  link open for the first two observations (t = 1 s and t = 4 s) and closes it
  before the third (t = 7 s). With ``bearerSelectionMode = "adaptive"`` and
  ``bearerUtilityMetric = "energy"``, the source prefers optical when available
  and automatically falls back to acoustic for the third record.
- **Physical radio energy:** Both ``sensor`` and ``buoy`` mount
  ``SimpleEpEnergyStorage`` (1000 J) and ``StateBasedEpEnergyConsumer`` on both
  transceivers (optical TX 2.5 W / idle 0.05 W; acoustic TX 10.0 W / idle
  0.10 W). Notice that ``OpticalInterface`` explicitly sets
  ``energySourceModule = "^.energyStorage"`` so its consumer draws from the
  host battery.

**What to check:** All 3 records still reach ``shore.app[0]`` (``unique = 3``),
while ``results/Step3-#0.sca`` records exact residual battery energy:
``sensor.energyStorage residualEnergyCapacity:last ≈ 997.17 J`` (2.83 J
consumed) and ``buoy.energyStorage residualEnergyCapacity:last ≈ 999.17 J``
(0.83 J consumed).

---

Step 4: Delay-Tolerant Custody Delivery (BPv7)
----------------------------------------------

**Goal:** Survive intermittent shore connectivity by storing observations as
BPv7 bundles on the surface buoy until a scheduled contact opens.

``Step4DtnScheduledDelivery`` upgrades ``buoy`` to ``TutorialDtnBuoy`` and
``shore`` to ``TutorialDtnShore``:

- ``buoy.app[0]`` uses ``MarineDtnMultiBearerGateway`` with
  ``exactRecordSelection = true`` and ``bearerSelectionMode = "adaptive"``,
  unified across UDP, VDE-TER, and DTN.
- Direct UDP and VDE-TER windows are closed during ``[0, 20s)``, while
  ``dtnAvailability = "0s 20s"`` admits observations into the local
  ``BundleProtocolAgent``.
- ``buoy.app[1]`` (``BundleUdpCla``) holds bundle custody until its scheduled
  contact ``"0 10.0 14.0"`` opens at :math:`t = 10\text{ s}`, then forwards all
  three bundles to ``shore.app[0]`` → ``shore.agent`` →
  ``MarineDtnObservationSink`` (``shore.app[1]``).

**What to check:** ``results/Step4-#0.sca`` records
``buoy.app[0] dtnAdmitted = 3`` and ``shore.app[1] unique = 3``.

---

Step 5: Live 3D Visualization in OpenSceneGraph
-----------------------------------------------

**Goal:** Inspect acoustic wavefronts, directional optical beam cones, and DTN
custody transfers simultaneously in 3D while preserving exact simulation
invariance.

``Step5Osg3dVisualization`` adds ``MaritimeOsgVisualizer`` with all three
overlays enabled:

.. code-block:: ini

   [Config Step5]
   extends = Step4
   network = Step5Osg3dVisualization

   *.visualizer.radioMediumModule = "^.acousticMedium"
   *.visualizer.opticalMediumModule = "^.opticalMedium"
   *.visualizer.opticalBeamHalfAngle = 20deg
   *.visualizer.opticalBeamLength = 12m
   *.visualizer.opticalBeamPersistence = 1.5s
   *.visualizer.displayDtnTransfers = true
   *.visualizer.dtnTransferPersistence = 3.5s

When launched in Qtenv (switch to the **3D scene** tab):

- At **t = 1 s** and **t = 4 s**, translucent **blue-green optical beam cones**
  flash from ``sensor`` toward ``buoy`` as records 0 and 1 use the optical leg,
  while an **amber custody ring** pulses around ``buoy`` as ``BundleProtocolAgent``
  holds the bundles.
- At **t = 7 s**, after the optical window closes, an expanding **turquoise
  acoustic wavefront** (clipped at the sea surface) carries record 2 from
  ``sensor`` to ``buoy``.
- At **t = 10 s**, when the scheduled DTN contact opens, elevated **amber-gold
  parabolic transfer arcs** bridge ``buoy`` to ``shore`` as custody transfers
  complete, logged live in the lower-left HUD ticker.

**Simulation invariance check:** Running ``Step4`` and ``Step5`` in Cmdenv
produces identical ``dtnAdmitted``, ``unique``, and ``residualEnergyCapacity``
scalars byte for byte.

Next Steps
----------

- Explore 3D underwater wavefronts and moving AUVs in
  :doc:`Ocean survey in OpenSceneGraph <../../showcases/maritime-osg-underwater/doc/index>`.
- Explore 3D coastal VDES/AIS/satellite links in
  :doc:`North Light in OpenSceneGraph <../../showcases/maritime-osg-vdes/doc/index>`.
- Compare full multi-bearer policies (UDP, VDE-TER, VDE-SAT) with grounded
  energy in ``showcases/maritimegatewayvde/adaptive/energy.ini``.
