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
4. **Step 4 — Scheduled Bundle Delivery (BPv7):** Upgrade the buoy and
   shore nodes with ``BundleProtocolAgent``, ``BundleUdpCla``, and
   ``MarineDtnMultiBearerGateway`` to retain observations until a shore contact opens.
5. **Step 5 — 3D OpenSceneGraph Visualization:** Attach
   ``MaritimeOsgVisualizer`` to inspect expanding turquoise acoustic wavefronts,
   directional blue-green optical beam cones, and amber DTN transfer arcs.
   Compare the recorded results with Step 4.

.. figure:: tutorial-progression.svg
   :width: 100%
   :align: center

   Architecture progression across the five tutorial steps—from a single
   acoustic link to hybrid optical/acoustic energy accounting, BPv7 storage,
   and live 3D OpenSceneGraph visualization.

The five tutorial steps use files in ``tutorials/maritime/``:
``MaritimeTutorial.ned``, ``omnetpp.ini``, and ``interfaces.xml``.

Companion guides in this tutorial:

- :doc:`Maritime Learning Map, Model Decision Matrix & Glossary <learning-map>` —
  curated reading tracks by role, a "which model should I pick?" decision
  matrix, and a units/coordinates reference.
- :doc:`Interactive Maritime Physics Explorer <explorer>` — live in-browser
  calculators for Thorp/Wenz acoustic link budgets, Beer-Lambert underwater
  optical budgets, DBR holding times, LEO VDE-SAT passes, and MAC contention
  with live ``omnetpp.ini`` snippet export.
- :doc:`Classroom & Self-Study Maritime Labs <labs>` — three structured
  60-minute lab assignments with verifiable ``Cmdenv`` grading checkpoints.
- :doc:`Autonomous survey <autonomous-survey>` — compare drift, waypoint
  accuracy, lost bids and battery use in four pairs of showcase runs.

.. toctree::
   :maxdepth: 1
   :hidden:

   learning-map
   explorer
   labs
   autonomous-survey

Running the Tutorial
--------------------

Load OMNeT++ and build INET in release mode. Step 1 uses
``AcousticNetworking``. For all five steps enable ``MaritimeObservationGateway``,
``OpticalNetworking``, ``Power``, ``MaritimeDtnGateway``, ``VisualizationOsg``
and their dependencies. Start in the INET root in Bash. Keep the same shell
for the variations below. The loop writes a separate baseline for each step.

.. code-block:: bash

   source ./setenv
   cd tutorials/maritime
   results=$(mktemp -d)
   echo "$results"
   for step in Step1 Step2 Step3 Step4 Step5; do
       inet --release -u Cmdenv -c "$step" -r 0 --result-dir="$results/$step" || break
   done

For Step 1 alone, use just ``Step1`` in the loop. Optional interactive viewing
uses a separate directory.

.. code-block:: bash

   inet --release -u Qtenv -c Step5 -r 0 --result-dir="$results/view"

Checking results and continuing toward fleet missions
-----------------------------------------------------

Step1 delivers three 48-byte datagrams with a mean application delay of about
0.2055 s under the default synthetic configuration. To check the complete
tutorial and its controls, run the following in a separate shell from the
INET root with both environments loaded.

.. code-block:: shell

   python3 tests/maritime/maritime.py tutorial --mode release

The output includes the simulation commands, logs, scalar and vector results
and CSV exports. A failure identifies the affected run directory. Continue
with the :doc:`maritime learning path </showcases/maritime/index>` for checked
navigation and cooperative fleet experiments. The runner guide
``tests/maritime/README.md`` gives the commands and the study-specific source
and checker paths.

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

**What to check:** After running ``Step1``, ``$results/Step1/Step1-#0.sca`` records
``buoy.app[0] packetReceived:count = 3`` with mean ``endToEndDelay = 0.2055 s``.
Because sound travels at :math:`1500\text{ m/s}`, the 25 m slant path adds
~16.7 ms of propagation delay on top of ~188.8 ms of acoustic frame airtime.

.. code-block:: bash

   awk '/buoy.app\[0\] packetReceived:count / {print $NF, "received"}
        /buoy.app\[0\] endToEndDelay:histogram/ {delay=1}
        delay && /^field mean / {print $3, "s"; delay=0}' "$results"/Step1/*.sca

.. admonition:: Try It Yourself — Propagation Delay vs. Link Budget

   1. Move the surface buoy 3 km away and compare the mean end-to-end delay:

      .. code-block:: shell

         inet --release -u Cmdenv -c Step1 -r 0 --result-dir="$results/distant" \
           '--*.buoy.mobility.initialX=3000m'

      **Expected result:** ``packetReceived:count = 3`` and
      ``endToEndDelay:histogram`` mean jumps to ``2.1888 s`` (+1.983 s of
      underwater acoustic propagation delay at 1500 m/s).

   2. Now tighten the receiver sensitivity at 3 km to ``-80 dBm``:

      .. code-block:: shell

         inet --release -u Cmdenv -c Step1 -r 0 --result-dir="$results/cutoff" \
           '--*.buoy.mobility.initialX=3000m' \
           '--**.wlan[0].radio.receiver.analogModel.defaultSensitivity=-80dBm'

      **Expected result:** ``packetReceived:count = 0`` because geometric
      spreading and Thorp absorption push received power below ``-80 dBm``.
      Use the :doc:`Interactive Maritime Physics Explorer <explorer>` to explore
      how distance changes transmission loss.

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

**What to check:** ``$results/Step2/Step2-#0.sca`` reports
``shore.app[0] unique = 3`` and ``uniquePayloadBytes = 30``.

.. admonition:: Try It Yourself — Freshness Expiry in the Buoy FIFO

   Slow down the gateway egress pacing to 5 s while tightening ``maxRecordAge``
   to 2 s:

   .. code-block:: shell

      inet --release -u Cmdenv -c Step2 -r 0 --result-dir="$results/queue" \
        '--*.buoy.app[0].serviceInterval=5s' \
        '--*.buoy.app[0].maxRecordAge=2s'

   **Expected result:** ``buoy.app[0] expiredInQueue = 1``,
   ``shore.app[0] unique = 2``, and ``uniquePayloadBytes = 20``. One observation
   waited longer than its freshness budget in the buoy FIFO and was dropped
   before shore transmission.

   .. code-block:: bash

      grep -E 'expiredInQueue |unique |uniquePayloadBytes ' "$results"/{Step2,queue}/*.sca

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
while ``$results/Step3/Step3-#0.sca`` records residual battery energy:
``sensor.energyStorage residualEnergyCapacity:last ≈ 997.17 J`` (2.83 J
consumed) and ``buoy.energyStorage residualEnergyCapacity:last ≈ 999.17 J``
(0.83 J consumed).

.. admonition:: Try It Yourself — Quantify the Optical Energy Savings

   Force all three observations onto the acoustic modem by moving the optical
   availability window past ``sim-time-limit``:

   .. code-block:: shell

      inet --release -u Cmdenv -c Step3 -r 0 --result-dir="$results/acoustic" \
        --'*.sensor.app[0].opticalAvailability="40s 41s"'

   **Expected result:** All 3 records still arrive (``unique = 3``), but
   ``sensor.energyStorage residualEnergyCapacity:last`` drops to ``993.67 J``
   (**6.33 J** consumed vs. **2.83 J** in the hybrid run — more than 2.2× the
   sensor battery drain), and ``buoy.energyStorage`` drops to ``998.82 J``
   (**1.18 J** vs. **0.83 J**).

   .. code-block:: bash

      grep -E 'residualEnergyCapacity:last |shore.app\[0\] unique ' "$results"/{Step3,acoustic}/*.sca

---

.. _step-4-delay-tolerant-custody-delivery-bpv7:

Step 4: Scheduled Bundle Delivery (BPv7)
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
- The agent retains the bundles in ``BundleStore``. At 10 s the contact
  ``"0 10.0 14.0"`` opens. The UDP adapter ``buoy.app[1]`` submits one
  bundle per second at 10, 11 and 12 s. The receiver ``shore.app[0]``
  passes incoming bundles to ``shore.agent``. The observation sink
  ``shore.app[1]`` checks each record's original creation time.

**What to check:** ``$results/Step4/Step4-#0.sca`` records
``buoy.app[0] dtnAdmitted = 3``, ``buoy.app[1] submitted = 3`` and
``shore.app[1] unique = 3``. Each count measures a different event.

.. admonition:: Try It Yourself — DTN Delay vs. End-to-End Freshness

   Tighten the shore sink's ``maxRecordAge`` to 8 s while the DTN contact still
   opens at :math:`t = 10\text{ s}`:

   .. code-block:: shell

      inet --release -u Cmdenv -c Step4 -r 0 --result-dir="$results/expiry" \
        '--*.shore.app[1].maxRecordAge=8s'

   **Expected result:** The buoy still admits all three bundles
   (``buoy.app[0] dtnAdmitted = 3``), but at the shore sink
   ``shore.app[1] unique = 2`` and ``expiredAtDestination = 1``. Record 0
   (created at :math:`t = 1\text{ s}`, age ~9 s at delivery) exceeds the 8 s
   freshness threshold, while records 1 (:math:`t = 4\text{ s}`) and 2
   (:math:`t = 7\text{ s}`) arrive fresh.

   The first record reaches shore at 10.0010116 s, so its age is
   9.0010116 s. Setting the limit to that exact age still rejects it.
   Increasing the limit by one simulation tick (1 ns) admits it.

   .. code-block:: bash

      grep -E 'dtnAdmitted |buoy.app\[1\] submitted |unique |expiredAtDestination ' \
          "$results"/{Step4,expiry}/*.sca

---

Step 5: Live 3D Visualization in OpenSceneGraph
-----------------------------------------------

**Goal:** Inspect acoustic wavefronts, directional optical beam cones, and DTN
transfers in 3D. Check whether selected results match Step 4.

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
  while an **amber storage ring** pulses around ``buoy`` as ``BundleProtocolAgent``
  retains the bundles. The legend calls this overlay ``DTN CUSTODY``.
  Check the sink's counters to confirm delivery.
- At **t = 7 s**, after the optical window closes, an expanding **turquoise
  acoustic wavefront** (clipped at the sea surface) carries record 2 from
  ``sensor`` to ``buoy``.
- At **t = 10 s**, when the scheduled DTN contact opens, elevated **amber-gold
  parabolic transfer arcs** bridge ``buoy`` to ``shore`` during bundle forwarding.

Compare admissions, adapter submissions, unique deliveries and final battery
energy in the two baseline runs. The following Bash commands remove the
different network names before comparing the selected scalar rows.

.. code-block:: bash

   for step in Step4 Step5; do
       awk '$1=="scalar" && ($3=="dtnAdmitted" || $3=="unique" ||
            $3=="residualEnergyCapacity:last" || ($2 ~ /buoy\.app\[1\]$/ && $3=="submitted")) {
            sub(/^[^.]+\./, "", $2); print $2, $3, $4
       }' "$results/$step/$step-#0.sca" | sort | tee "$results/$step.txt"
   done
   diff -u "$results/Step4.txt" "$results/Step5.txt"

Expect five rows per run and an empty diff. Agreement covers these values
for run 0. Packet timing requires a separate event or vector comparison.

---

How to Debug a Dropped Maritime Packet
--------------------------------------

.. figure:: debug-funnel.svg
   :width: 100%
   :align: center

   Five-stage bottom-up diagnostic flow for locating dropped maritime packets
   across PHY, MAC, IPv4/ARP, gateway freshness, and DTN storage layers.

When an observation or datagram fails to reach its sink in a maritime scenario,
walk the stack bottom-up in Cmdenv (add ``--cmdenv-express-mode=false`` for
event-level traces):

1. **PHY sensitivity & SNIR:** Check whether the receiver's
   ``defaultSensitivity`` (acoustic) or ``sensitivity`` (optical) is tighter
   than the received power, or whether ``mediumLimitCache.maxTransmissionDuration``
   is shorter than the slow acoustic frame airtime. For optical links, verify
   both nodes' ``initialHeading``/orientation keep the partner inside
   ``beamHalfAngle`` and ``fieldOfViewHalfAngle`` and beyond ``minimumDistance``.
2. **MAC deferral, contention, or broadcast support:** Check MAC drop counters
   and queue overflow scalars. Long acoustic propagation delays amplify
   hidden-terminal collisions in ALOHA; switch to ``AcousticToneAccessMac``
   (T-Lohi) or ``AcousticFamaMac`` (Slotted FAMA) for contested channels.
3. **IPv4 MTU & ARP:** Acoustic and optical links often configure small MTUs
   (e.g., ``100B``–``256B``). Ensure ``egressIpv4Mtu`` and payload sizes fit
   without unexpected fragmentation, and verify ``GlobalArp`` or static routes
   match ``interfaces.xml``.
4. **Gateway queue & freshness:** Inspect ``expiredOnArrival``,
   ``expiredInQueue``, ``overflow``, and ``admissionRefused`` on
   ``MarineObservationGateway`` / ``MarineDtnMultiBearerGateway``.
5. **DTN contact and storage:** On ``BundleProtocolAgent`` and ``BundleUdpCla`` /
   ``BundleTcpCla``, verify ``contacts`` overlap ``sim-time-limit``, EIDs
   (``dtn://...``) match ``routes`` and ``localServiceEids``, and
   ``maxRecordAge`` at the sink accommodates the scheduled contact delay.

Next Steps
----------

- Browse the :doc:`Maritime Learning Map, Model Decision Matrix & Glossary <learning-map>`
  to choose the right MAC, routing, channel, and backhaul models for your own
  scenario.
- Experiment with live link-budget and DBR formulas in the
  :doc:`Interactive Maritime Physics Explorer <explorer>`.
- Explore 3D underwater wavefronts and moving AUVs in
  :doc:`Ocean survey in OpenSceneGraph </showcases/maritime-osg-underwater/doc/index>`.
- Explore 3D coastal VDES/AIS/satellite links in
  :doc:`North Light in OpenSceneGraph </showcases/maritime-osg-vdes/doc/index>`.
- Explore multi-satellite LEO VDE-SAT pass handovers in
  :doc:`VDE-SAT LEO Constellation Pass Handover </showcases/vdes/constellation/doc/index>`.
- Compare full multi-bearer policies (UDP, VDE-TER, VDE-SAT) with grounded
  energy in ``showcases/maritimegatewayvde/adaptive/energy.ini``.
