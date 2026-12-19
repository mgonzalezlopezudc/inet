Classroom & Self-Study Maritime Labs
====================================

This curriculum provides three structured **60-minute hands-on labs** designed
for university courses in wireless networking, ocean engineering, or marine
robotics — or for self-paced mastery of ``inet-maritime``. Each lab pairs
theoretical predictions from the :doc:`Interactive Maritime Physics Explorer <explorer>`
with reproducible ``Cmdenv`` experiments and verifiable grading checkpoints.

.. figure:: labs-roadmap.svg
   :width: 100%
   :align: center

   Curriculum progression across the three 60-minute maritime labs and their
   verifiable ``Cmdenv`` checkpoints.

.. contents:: Labs on this page
   :local:
   :depth: 1

---

Lab 1: Underwater Acoustic & Optical Link Budgets (60 min)
----------------------------------------------------------

**Learning Objectives**

- Decompose underwater end-to-end delay into propagation (:math:`d / 1500\text{ m/s}`),
  frame airtime, and queueing/gateway pacing.
- Quantify the range vs. energy trade-off between analytical underwater
  acoustics (Thorp + Wenz) and short-range blue-green optics (Beer-Lambert).

**Preparation (10 min)**

Open Tabs 1 & 2 of the :doc:`Interactive Maritime Physics Explorer <explorer>`:

1. Compute the acoustic propagation delay and transmission loss at
   :math:`d = 25\text{ m}` vs. :math:`d = 3000\text{ m}` (:math:`12\text{ kHz}`,
   :math:`k = 1.5`).
2. Compute the optical received power at :math:`d = 10\text{ m}` for clear
   ocean (:math:`c = 0.10\text{ m}^{-1}`) vs. turbid coastal water
   (:math:`c = 0.60\text{ m}^{-1}`).

**Experiments (35 min)**

From ``tutorials/maritime/``:

.. code-block:: shell

   # Part A: Acoustic propagation delay and sensitivity cutoff
   inet --release -u Cmdenv -c Step1 -r 0
   inet --release -u Cmdenv -c Step1 -r 0 --*.buoy.mobility.initialX=3000m
   inet --release -u Cmdenv -c Step1 -r 0 \
     --*.buoy.mobility.initialX=3000m \
     --**.wlan[0].radio.receiver.analogModel.defaultSensitivity=-80dBm

   # Part B: Hybrid optical+acoustic vs. acoustic-only battery drain
   inet --release -u Cmdenv -c Step3 -r 0
   inet --release -u Cmdenv -c Step3 -r 0 \
     --'*.sensor.app[0].opticalAvailability="40s 41s"'

**Deliverables & Grading Rubric (15 min)**

- **Check 1 (30%):** Report exact ``endToEndDelay`` at 25 m (``0.2055 s``) vs.
  3000 m (``2.1888 s``) and explain why ``-80 dBm`` drops all 3 frames.
- **Check 2 (40%):** Compare ``sensor.energyStorage residualEnergyCapacity:last``
  between hybrid (``997.17 J``, 2.83 J used) and acoustic-only (``993.67 J``,
  6.33 J used), explaining why optical offload cuts sensor drain by >55%.
- **Check 3 (30%):** Increase ``opticalMedium.pathLoss.extinctionCoefficient``
  until optical reception fails and verify your threshold against Tab 2 of the
  Physics Explorer.

---

Lab 2: Contention MACs & Mobile 3D Localization (60 min)
--------------------------------------------------------

**Learning Objectives**

- Diagnose why simultaneous underwater broadcasts collapse under unscheduled
  MACs and broadcast-mode Slotted FAMA, and how T-Lohi orthogonal frequency
  pilots resolve contention.
- Explain why sequential multi-anchor acoustic ranging breaks on a moving AUV
  without midpoint timestamping, motion compensation, and dead-reckoning fusion.

**Preparation (10 min)**

Open Tabs 3 & 5 of the :doc:`Interactive Maritime Physics Explorer <explorer>`:

1. For :math:`N = 5` competing nodes, compare Pure ALOHA collision probability
   against T-Lohi pilot-bank bandwidth and contention-round duration.
2. For an AUV cruising at :math:`v = 1.5\text{ m/s}` over a 3 s sequential
   ranging round, compute the uncompensated midpoint displacement error.

**Experiments (35 min)**

From ``showcases/maritimecapstone/``:

.. code-block:: shell

   # Part A: 3-source simultaneous contention (9 bursts total)
   for cfg in ContentionUnscheduled ContentionFama ContentionTLohi; do
     inet --release -u Cmdenv -c "$cfg" -r 0
   done

   # Part B: Moving 1.5 m/s relay AUV driving live HH-VBF routing
   inet --release -u Cmdenv -c MobileLocalizedVbf -r 0
   inet --release -u Cmdenv -c MobileUncompensatedVbf -r 0
   python3 analyze_capstone.py results --plot-dir doc

   # Optional 3D inspection in Qtenv
   inet --release -u Qtenv -c MobileLocalized3d -r 0

**Deliverables & Grading Rubric (15 min)**

- **Check 1 (40%):** Explain why ``ContentionUnscheduled`` (``0 / 9``) and
  ``ContentionFama`` (``0 / 9``) collapse while ``ContentionTLohi`` achieves
  ``9 / 9`` (100% delivery).
- **Check 2 (40%):** Contrast ``MobileLocalizedVbf`` (``estimateUnavailable = 0``,
  ``sinkUnique = 3``) against ``MobileUncompensatedVbf`` (``estimateUnavailable = 3``,
  ``sinkUnique = 0``), referencing the static ``vbfX/Y/Z = (0, 0, 0)`` control.
- **Check 3 (20%):** Attach the generated ``contention_comparison.svg`` and
  ``multihop_comparison.svg`` plots and verify ``MobileLocalized3d`` is
  scalar-invariant with ``MobileLocalizedVbf``.

---

Lab 3: DTN Custody & Multi-Satellite LEO Handover (60 min)
----------------------------------------------------------

**Learning Objectives**

- Size BPv7 store-and-forward custody schedules (``pacingSeconds`` and
  ``maxRecordAge``) against intermittent satellite revisit gaps.
- Verify multi-satellite LEO VDE-SAT pass handovers and generate custom
  Keplerian ECEF pass schedules.

**Preparation (10 min)**

Open Tab 4 of the :doc:`Interactive Maritime Physics Explorer <explorer>`:

1. For a 600 km LEO orbit at 10° minimum elevation, compare the overhead pass
   duration and in-plane revisit gap for :math:`N = 2` vs. :math:`N = 4`
   satellites.
2. Identify the minimum ``maxRecordAge`` needed to survive the revisit gap.

**Experiments (35 min)**

.. code-block:: shell

   # Part A: DTN delay vs. destination freshness in tutorials/maritime/
   cd tutorials/maritime
   inet --release -u Cmdenv -c Step4 -r 0
   inet --release -u Cmdenv -c Step4 -r 0 --*.shore.app[1].maxRecordAge=8s

   # Part B: Two-satellite LEO pass handover in showcases/vdes/constellation/
   cd ../../showcases/vdes/constellation
   inet --release -u Cmdenv -c ConstellationHandover -r 0
   grep -F 'satelliteHandovers' results/ConstellationHandover-#0.sca

   # Follow two observations into separate ground contacts.
   for cfg in ConstellationTwoPassDelivery ConstellationTwoPassMissedContact; do
     inet --release -u Cmdenv -c "$cfg" -r 0
     grep -F 'shore.app[1] unique ' "results/$cfg-#0.sca"
   done

   # Part C: Run a custom four-satellite circular orbit schedule
   config=$(mktemp --suffix=.ini)
   printf 'include %s/omnetpp.ini\n\n[Config GeneratedPasses]\nextends = ConstellationObservation\n' "$PWD" > "$config"
   python3 generate_leo_pass.py \
     --altitude-km 600 --inclination-deg 97.8 --num-sats 4 \
     --min-elevation-deg 10 --duration-s 3600 --sample-step-s 30 >> "$config"
   inet --release -u Cmdenv -f "$config" -c GeneratedPasses -r 0
   grep -F 'shore.app[1] unique ' results/GeneratedPasses-#0.sca

**Deliverables & Grading Rubric (15 min)**

- **Check 1 (30%):** Explain why ``maxRecordAge = 8s`` in ``Step4`` delivers
  ``unique = 2`` and ``expiredAtDestination = 1`` while admitting all 3 bundles
  at the buoy.
- **Check 2 (35%):** Confirm ``satelliteHandovers:last = 2`` on both vessels in
  ``ConstellationHandover`` and describe the Pass 1 → Pass 2 bulletin expiry
  transition. Explain why the two delivery runs both acquire the second
  satellite but only one delivers the second record to shore.
- **Check 3 (35%):** Inspect the generated 4-satellite Keplerian pass windows
  and explain how ``BundleUdpCla.pacingSeconds`` bounds the maximum observations
  drainable per pass.

Related Guides
--------------

- :doc:`Maritime Seabed-to-Shore Tutorial <index>`
- :doc:`Maritime Learning Map, Model Decision Matrix & Glossary <learning-map>`
- :doc:`Interactive Maritime Physics Explorer <explorer>`
- :doc:`Maritime End-to-End Capstone Showcase </showcases/maritimecapstone/doc/index>`
- :doc:`VDE-SAT LEO Constellation Pass Handover </showcases/vdes/constellation/doc/index>`
