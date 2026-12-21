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

Start each lab in a fresh Bash shell at the INET root with OMNeT++ and
INET environments loaded. Build INET in release mode with the listed
features and their dependencies. Each lab prints a new results directory.
Keep it for the grading checks. Counts must match exactly. Round delays to
four decimal places in seconds and energy to two decimal places in joules.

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

Open the :ref:`acoustic <maritime-explorer-acoustic>` and
:ref:`optical <maritime-explorer-optical>` link budgets in the explorer:

1. Compute the acoustic propagation delay and transmission loss at
   :math:`d = 25\text{ m}` vs. :math:`d = 3000\text{ m}` (:math:`12\text{ kHz}`,
   :math:`k = 1.5`).
2. Compute the optical received power at :math:`d = 10\text{ m}` for clear
   ocean (:math:`c = 0.10\text{ m}^{-1}`) vs. turbid coastal water
   (:math:`c = 0.60\text{ m}^{-1}`).

**Experiments (35 min)**

Enable ``AcousticNetworking``, ``OpticalNetworking``, ``Power`` and
``MaritimeObservationGateway``. Compare each change with its saved baseline.

.. code-block:: bash

   cd tutorials/maritime
   results=$(mktemp -d)
   echo "$results"
   inet --release -u Cmdenv -c Step1 -r 0 --result-dir="$results/near"
   inet --release -u Cmdenv -c Step1 -r 0 --result-dir="$results/far" \
       '--*.buoy.mobility.initialX=3000m'
   inet --release -u Cmdenv -c Step1 -r 0 --result-dir="$results/cutoff" \
       '--*.buoy.mobility.initialX=3000m' \
       '--**.wlan[0].radio.receiver.analogModel.defaultSensitivity=-80dBm'
   awk '/buoy.app\[0\] packetReceived:count / {print FILENAME, $NF, "received"}
        /buoy.app\[0\] endToEndDelay:histogram/ {delay=1}
        delay && /^field mean / {print FILENAME, $3, "s"; delay=0}' "$results"/*/Step1-*.sca

   inet --release -u Cmdenv -c Step3 -r 0 --result-dir="$results/hybrid"
   inet --release -u Cmdenv -c Step3 -r 0 --result-dir="$results/acoustic" \
       '--*.sensor.app[0].opticalAvailability="40s 41s"'
   for rate in 0.32 0.34; do
       inet --release -u Cmdenv -c Step3 -r 0 --result-dir="$results/ext-$rate" \
           "--*.opticalMedium.pathLoss.extinctionCoefficient=${rate}per_m"
   done
   grep -E 'sensor.energyStorage residualEnergyCapacity:last |shore.app\[0\] unique ' \
       "$results"/*/Step3-*.sca

**Deliverables & Grading Rubric (15 min)**

- **Check 1 (30%):** Report mean ``endToEndDelay`` at 25 m (``0.2055 s``) vs.
  3000 m (``2.1888 s``) and explain why ``-80 dBm`` drops all 3 frames.
- **Check 2 (40%):** Compare ``sensor.energyStorage residualEnergyCapacity:last``
  between hybrid (``997.17 J``, 2.83 J used) and acoustic-only (``993.67 J``,
  6.33 J used), explaining why optical offload cuts sensor drain by >55%.
- **Check 3 (30%):** Increase ``opticalMedium.pathLoss.extinctionCoefficient``
  from 0.32 to 0.34 per metre. Explain why three deliveries become one.
  Check the 10 µW detection threshold in the optical calculator at 10 m. A cutoff run
  with zero receptions has no mean delivery delay.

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

Open :ref:`maritime-explorer-dbr` and :ref:`maritime-explorer-mac` in the explorer:

1. For :math:`N = 5` competing nodes, compare Pure ALOHA collision probability
   against T-Lohi pilot-bank bandwidth and contention-round duration.
2. For an AUV cruising at :math:`v = 1.5\text{ m/s}` over a 3 s sequential
   ranging round, compute the uncompensated midpoint displacement error.

**Experiments (35 min)**

Enable the tutorial features plus ``AcousticReservationMac``, ``AcousticToneMac``,
``SyntheticAcousticRangingExchange`` and ``UnderwaterForwarding``. Install NumPy and Matplotlib for the plots.

.. code-block:: bash

   cd showcases/maritimecapstone
   results=$(mktemp -d)
   echo "$results"
   for cfg in ContentionUnscheduled ContentionFama ContentionTLohi \
              MobileLocalizedVbf MobileUncompensatedVbf MobileLocalized3d; do
       inet --release -u Cmdenv -c "$cfg" -r 0 --result-dir="$results" || break
   done
   python3 analyze_capstone.py "$results" --plot-dir "$results/plots"
   grep -E 'relay.app\[0\] estimateUnavailable |buoy.app\[0\] sinkUnique ' "$results"/Mobile*.sca

To inspect the 3D scene interactively, optionally run the following command.

.. code-block:: bash

   inet --release -u Qtenv -c MobileLocalized3d -r 0 --result-dir="$results/view"

**Deliverables & Grading Rubric (15 min)**

- **Check 1 (40%):** Explain why ``ContentionUnscheduled`` (``0 / 9``) and
  ``ContentionFama`` (``0 / 9``) collapse while ``ContentionTLohi`` achieves
  ``9 / 9`` (100% delivery).
- **Check 2 (40%):** Contrast ``MobileLocalizedVbf`` (``estimateUnavailable = 0``,
  ``sinkUnique = 3``) against ``MobileUncompensatedVbf`` (``estimateUnavailable = 3``,
  ``sinkUnique = 0``), referencing the static ``vbfX/Y/Z = (0, 0, 0)`` control.
- **Check 3 (20%):** Attach the generated ``contention_comparison.svg`` and
  ``multihop_comparison.svg`` plots. Check that the relay's unavailable
  estimate count and the buoy's unique delivery count match for
  ``MobileLocalized3d`` and ``MobileLocalizedVbf`` in Cmdenv.

---

.. _lab-3-dtn-custody-multi-satellite-leo-handover-60-min:

Lab 3: DTN Storage & Multi-Satellite LEO Handover (60 min)
----------------------------------------------------------

**Learning Objectives**

- Size BPv7 contact schedules (``pacingSeconds`` and
  ``maxRecordAge``) against intermittent satellite revisit gaps.
- Verify multi-satellite LEO VDE-SAT pass handovers and generate custom
  Keplerian ECEF pass schedules.

**Preparation (10 min)**

Open :ref:`maritime-explorer-vdesat` in the explorer:

1. For a 600 km LEO orbit at 10° minimum elevation, compare the overhead pass
   duration and in-plane revisit gap for :math:`N = 2` vs. :math:`N = 4`
   satellites.
2. Estimate the remaining age budget after each gap. Allow extra time for delivery.

**Experiments (35 min)**

Enable the full :doc:`tutorial <index>` feature set plus ``VdesShowcases``
and dependencies. The orbit calculator assumes overhead passes. The
generator below samples trajectories and selects visibility windows.

.. code-block:: bash

   cd tutorials/maritime
   results=$(mktemp -d)
   echo "$results"
   inet --release -u Cmdenv -c Step4 -r 0 --result-dir="$results/default"
   inet --release -u Cmdenv -c Step4 -r 0 --result-dir="$results/expiry" \
       '--*.shore.app[1].maxRecordAge=8s'
   grep -E 'dtnAdmitted |shore.app\[1\] (unique|expiredAtDestination) ' "$results"/*/Step4-*.sca

   cd ../../showcases/vdes/constellation
   for cfg in ConstellationHandover ConstellationTwoPassDelivery ConstellationTwoPassMissedContact; do
       inet --release -u Cmdenv -c "$cfg" -r 0 --result-dir="$results" || break
   done
   grep -F 'satelliteHandovers:last' "$results/ConstellationHandover-#0.sca"
   awk '$1=="vector" && $3 ~ /ship\[0\]\.satMac$/ && $4=="activeSatelliteId:vector" {id=$2}
        id && $1==id {print $3, "s, active satellite", $4}' "$results/ConstellationHandover-#0.vec"
   grep -F 'shore.app[1] unique ' "$results"/ConstellationTwoPass*.sca

   config="$results/passes.ini"
   printf 'include %s/omnetpp.ini\n\n[Config GeneratedPasses]\nextends = ConstellationObservation\n' "$PWD" > "$config"
   python3 generate_leo_pass.py \
       --altitude-km 600 --inclination-deg 97.8 --num-sats 4 \
       --min-elevation-deg 10 --duration-s 3600 --sample-step-s 30 >> "$config"
   grep -E '^# Satellite|groundRelay.app\[0\].contacts' "$config"
   inet --release -u Cmdenv -f "$config" -c GeneratedPasses -r 0 --result-dir="$results"
   grep -F 'shore.app[1] unique ' "$results/GeneratedPasses-#0.sca"

**Deliverables & Grading Rubric (15 min)**

- **Check 1 (30%):** Explain why ``maxRecordAge = 8s`` in ``Step4`` delivers
  ``unique = 2`` and ``expiredAtDestination = 1`` while admitting all 3 bundles
  at the buoy.
- **Check 2 (35%):** Confirm ``satelliteHandovers:last = 2`` on both vessels in
  ``ConstellationHandover`` and describe the Pass 1 → Pass 2 bulletin expiry
  transition for ship 0 (1 → 0 → 2 → 0, where 0 means no active board).
  Explain why the two delivery runs both acquire the second
  satellite but only one delivers the second record to shore. Expect two
  unique records for the delivery run and one for the missed contact.
- **Check 3 (35%):** Inspect the generated 4-satellite Keplerian pass windows
  and explain how ``BundleUdpCla.pacingSeconds`` limits submissions per ground
  contact. Count the opening instant and exclude the closing instant.
  The generated example delivers one unique record. Visibility alone does
  not determine how many observations are ready to send.

Related Guides
--------------

- :doc:`Maritime Seabed-to-Shore Tutorial <index>`
- :doc:`Maritime Learning Map, Model Decision Matrix & Glossary <learning-map>`
- :doc:`Interactive Maritime Physics Explorer <explorer>`
- :doc:`Maritime End-to-End Capstone Showcase </showcases/maritimecapstone/doc/index>`
- :doc:`VDE-SAT LEO Constellation Pass Handover </showcases/vdes/constellation/doc/index>`
