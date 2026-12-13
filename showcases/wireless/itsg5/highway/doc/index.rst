ETSI ITS-G5 3D SUMO Highway Showcase
===================================

This showcase demonstrates the complete ``inet-automotive`` V2X simulation
stack in a sunlit European motorway interchange rendered in 3D with
OpenSceneGraph (OSG) and coupled bidirectionally to Eclipse SUMO. A two-by-three
lane mainline, metered on-ramp, concrete overpass, steel VMS hazard gantry,
emergency breakdown bay, acoustic barriers, and custom multi-color 3D vehicles
combine physical-layer radio propagation, ETSI ITS-G5 GeoNetworking and BTP-B,
all four Facilities services (CAM, DENM, MAPEM, SPATEM), access-layer DCC with
CAM congestion feedback, closed-loop SUMO hazard speed adaptation, and dual
TraCI / embedded libsumo execution.

.. contents:: Table of contents
   :local:
   :depth: 2

Goals and Feature Coverage
--------------------------

Most introductory ITS-G5 examples isolate one protocol mechanism on a synthetic
linear road. This showcase exercises how those layers interact on a realistic
highway corridor where 3D structural obstacles, partial V2X market penetration,
radio range limits, dynamic vehicle kinematics, and closed-loop SUMO control all
operate simultaneously.

.. figure:: media/qtenv-3d-overview.png
   :align: center
   :alt: Panoramic 3D Qtenv view of the motorway interchange with expanding ITS-G5 radio wave rings across the concrete overpass and metered on-ramp.

   Panoramic 3D view (``ViewOverview``) at ``t ≈ 4.250857 s`` during multi-hop
   GeoBroadcast DENM dissemination across the motorway overpass.

Every major subsystem provided by ``inet-automotive`` is represented in one
network (`ItsG5Highway <../ItsG5Highway.ned>`__) and ten reproducible
configurations (`omnetpp.ini <../omnetpp.ini>`__):

.. list-table:: Feature coverage across showcase configurations and modules
   :header-rows: 1
   :widths: 24 38 38

   * - Subsystem
     - Feature Demonstrated
     - Showcase Realization
   * - 3D Scenery & Vehicles
     - Co-registered OSG bridge, gantry, barriers, breakdown bay, and car models
     - Procedural assets from `generate_highway.cc <../../../../images/3d/automotive/generate_highway.cc>`__ + ``SumoRoadNetworkOsgVisualizer`` + ``SumoTrafficOsgVisualizer``
   * - Co-Simulation Backends
     - Identical execution over socket TraCI vs. in-process ``libsumo``
     - ``HighwayProfile1`` (TraCI) vs. ``HighwayEmbedded`` (``backend = "embedded"``)
   * - Partial Equipment Rate
     - Mixed equipped and unequipped traffic interacting in SUMO
     - ``*.nodeManager.vehicleTypeIds`` equips ``connected_*`` while ``legacy_car`` remains RF-silent
   * - Obstacle Attenuation
     - Dynamic + static RF dielectric occlusion and 3D ray intersections
     - ``SumoPhysicalEnvironment`` + ``DielectricObstacleLoss`` (`highway_env.xml <../highway_env.xml>`__) vs. ``HighwayNoObstacles``
   * - Access Profiles & Interop
     - ITS-G5 10 MHz OFDM (Profile 1), 802.11bd NGV (Profile 2), mixed ``NON_NGV_10`` fallback
     - ``HighwayProfile1``, ``HighwayProfile2``, ``HighwayMixed``, ``HighwayMixedNgvControl``
   * - Facilities Services
     - Kinematic CAM, rectangular GeoBroadcast DENM, MAPEM/SPATEM ramp metering
     - ``CamService``, ``DenmService``, ``DenmEventSource``, ``SumoIntersectionStateProvider``, ``IntersectionObservationApp``
   * - Closed-Loop Control
     - V2X hazard deceleration and expiration recovery inside SUMO
     - Custom ``DenmHazardResponseApp`` + ``SumoMobility::requestSpeed()`` vs. ``HighwayNoHazardResponse``
   * - Congestion Control
     - Access-layer DCC queue admission + Facilities-layer CAM interval adaptation
     - ``HighwayCongestionDccOff``, ``HighwayCongestionDccOn``, ``HighwayCongestionCamFeedback``
   * - Packet Inspection & Analysis
     - Standard Wireshark PCAPNG dissections and OMNeT++ Python scalar/vector plots
     - ``PcapRecorder`` with ``fcsMode = "computed"``, ``tshark``, and `plot_highway.py <../plot_highway.py>`__

Scenario Architecture and Co-Registered 3D Geometry
---------------------------------------------------

The SUMO road network (`highway.sumocfg <../highway.sumocfg>`__, compiled from
`highway.nod.xml <../highway.nod.xml>`__, `highway.edg.xml <../highway.edg.xml>`__,
`highway.con.xml <../highway.con.xml>`__, and `highway.tll.xml <../highway.tll.xml>`__)
models a 700 m east–west motorway corridor (``x ∈ [0, 700] m``) with:

* **Mainline carriageways**: three eastbound lanes (``y = -4.0, -7.5, -11.0 m``)
  and three westbound lanes (``y = +4.0, +7.5, +11.0 m``) separated by a
  continuous New Jersey concrete median barrier.
* **Metered on-ramp**: merges from the south-west (``n_ramp_meter`` at
  ``(130, -26) m``) onto eastbound lane 0 under a cyclical ``'G' / 'y' / 'r'``
  SUMO signal controller (2 s phase periods) supervised by
  ``rampRsu`` (``stationId = 101``, cantilevered at ``(134, -30) m``,
  antenna height ``5.40 m``).
* **Concrete overpass**: spans the highway perpendicularly at ``x = 340 m`` with
  four thick concrete support piers that partition line-of-sight RF paths near
  median height.
* **Overhead hazard gantry & emergency bay**: ``hazardRsu`` (``stationId = 102``)
  is mounted on the steel VMS portal gantry at ``(505, -7.5) m`` (antenna
  height ``6.10 m``) just upstream of a shoulder work-zone/breakdown bay holding
  a parked hazard vehicle and traffic cones.

.. figure:: media/highway-topology-map.png
   :align: center
   :alt: Plan-view map showing SUMO motorway lanes, concrete overpass, acrylic noise barriers, metered ramp RSU, hazard RSU gantry, and the 220 m by 30 m rectangular DENM target zone.

   Plan-view topology (from `highway_env.xml <../highway_env.xml>`__ and
   `highway.net.xml <../highway.net.xml>`__): roadside infrastructure, physical
   obstacles, and the upstream ``220 m × 30 m`` rectangular DENM target zone
   covering ``x ∈ [140, 360] m``.

Each coordinate in SUMO (meters east–north) maps onto the WGS-84 geographic
plane anchored by ``Wgs84AnchoredGeographicCoordinateSystem`` at
``(48.1351° N, 11.5820° E)`` (``sceneHeading = 90°``, ``sceneBank = 180°``).
Vehicle radios use ``AttachedMobility`` with ``offsetX = -2.65 m`` and
``offsetZ = 1.57 m`` so rooftop antennas sit cleanly at roof height while
GeoNetworking retains each node's top-level ``SumoMobility`` position.

Dielectric Obstacle Loss and Mixed-Autonomy Traffic
---------------------------------------------------

All concrete piers, median walls, acrylic acoustic barriers, control hut, trees,
and dynamic SUMO vehicle bodies are registered in ``SumoPhysicalEnvironment``
using exact dimensions from `highway_env.xml <../highway_env.xml>`__ matching the
OSG meshes in ``images/3d/automotive/``. Because ``SumoPhysicalEnvironment``
tracks every SUMO vehicle (equipped and unequipped alike), even the four
background ``legacy_car`` vehicles (``eb_legacy0``, ``eb_legacy1``,
``wb_legacy0``, ``wb_legacy1``) that carry no OMNeT++ radio still cast dynamic
metallic RF shadows across neighbor links.

.. figure:: media/qtenv-3d-overpass-waves.png
   :align: center
   :alt: Close-up 3D view of the concrete highway overpass with concentric cyan ITS-G5 wave rings and spheres propagating over moving vehicles.

   Close-up of the concrete overpass (``ViewOverpass`` at ``t ≈ 4.250857 s``)
   with ``MediumOsgVisualizer`` configured for ``signalShape = "both"``.

With ``1.26 mW`` transmit power and ``-85 dBm`` sensitivity, ``DielectricObstacleLoss``
creates measurable shadowing without breaking V2X connectivity:

.. figure:: media/qtenv-3d-obstacle-rays.png
   :align: center
   :alt: 3D view of the concrete overpass piers and acoustic barriers showing crimson DielectricObstacleLoss intersection chords passing through the median pier.

   ``TracingObstacleLossOsgVisualizer`` (``ViewObstacleRays`` at
   ``t ≈ 4.250857 s``) drawing crimson line-of-sight penetration segments through
   the concrete median overpass pier and acoustic barriers.

Disabling obstacle loss in ``HighwayNoObstacles`` increases total 16-second CAM
receptions across the corridor from **4,484** (``HighwayProfile1``) to
**4,511** (+27 successful decodes). The 27 recovered packets sit directly behind
overpass piers, median walls, and platoon shadowing: ``eb_platoon1`` (+6),
``wb_sedan0`` (+6), ``wb_estate1`` (+5), ``eb_tail0`` (+2), ``wb_coupe1`` (+2),
``eb_platoon2`` (+2), ``eb_tail1`` (+2), ``eb_tail2`` (+1), and ``wb_patrol0``
(+1).

Kinematic CAM Generation across Diverse Traffic Roles
-----------------------------------------------------

``CamService`` follows ETSI EN 302 637-2 kinematic triggering rules (checking
heading deltas ``> 4°``, position displacement ``> 4 m``, and speed deltas
``> 0.5 m/s`` against bounded generation intervals in ``[100 ms, 1000 ms]``),
while roadside stations emit stationary CAMs at a fixed ``roadsideInterval = 500 ms``.

.. figure:: media/cam-kinematics.png
   :align: center
   :alt: Two-panel plot of vehicle speed trajectories and cumulative generated CAM counts over 16 seconds showing faster CAM accumulation on fast mainline cruisers than on merging ramp cars.

   SUMO vehicle kinematics and cumulative CAM generation over ``16 s`` in
   ``HighwayProfile1``. Fast mainline cruisers cross the 4 m displacement rule
   every ``100–200 ms``, whereas merging ramp vehicles generate CAMs at a lower
   cadence until accelerating onto the mainline.

Across ``16 s`` (``seed-set = 0``, ``sumoSeed = 42``), the 18 SUMO-managed
equipped vehicles plus 2 RSUs generate and transmit **1,174** CAMs and log
**4,484** total CAM receptions (including **227** at ``hazardRsu`` and **315**
at ``rampRsu``).

Multi-Hop Rectangular GeoBroadcast DENM & Closed-Loop SUMO Braking
------------------------------------------------------------------

At ``t = 3.0 s``, ``hazardRsu`` begins broadcasting a hazard DENM targeting an
upstream **220 m × 30 m** rectangle centered at scene ``(250, -3, 0) m``
(``48.13507297° N, 11.58535885° E``; ``distanceA = 110 m``, ``distanceB = 15 m``,
``azimuth = 90°``), repeating every ``250 ms`` for ``2.0 s`` with
``validity = 8 s`` (expiring at ``t = 11.0 s``).

.. figure:: media/qtenv-3d-hazard-gantry.png
   :align: center
   :alt: 3D view looking east toward the overhead steel VMS hazard gantry, emergency breakdown bay with parked hazard vehicle and cones, and propagating blue ITS-G5 wave.

   Overhead VMS hazard gantry (``ViewHazardGantry`` at ``t ≈ 4.500429 s``) near
   the emergency breakdown bay while westbound relay traffic forwards DENM
   warnings upstream.

Because ``1.26 mW`` at ``-85 dBm`` sensitivity (~198 m theoretical free-space
limit, further attenuated by barriers) prevents ``hazardRsu`` at ``x = 505 m``
from reaching vehicles west of the overpass directly, GeoNetworking routes each
DENM across multiple westbound and eastbound hops. For repetition
``geonw.seq_num = 5`` emitted at ``t = 4.250000 s``:

1. **Hop 1 (``t = 4.250104 s``, RHL 10)**: ``hazardRsu`` (``0a:aa:00:00:00:02``)
   transmits Contention-Based/greedy unicast to ``vehicle[9]`` (``wb_sedan0``,
   ``0a:aa:00:00:00:0c``).
2. **Hop 2 (``t = 4.250415 s``, RHL 9)**: ``vehicle[9]`` forwards unicast to
   ``vehicle[8]`` (``wb_patrol0``, ``0a:aa:00:00:00:0b``).
3. **Hop 3 (``t = 4.250856 s``, RHL 8)**: ``vehicle[8]``, now inside the target
   rectangle, delivers the DENM to its local ``denm`` service and rebroadcasts
   inside the GeoBroadcast area.
4. **Hop 4 (``t = 4.264486 s``, RHL 7)**: Eastbound platoon leader ``vehicle[1]``
   (``eb_platoon0``) receives and rebroadcasts downstream across the westbound
   lanes and bridge piers.
5. **Hop 5 (``t = 4.264806 .. 4.265564 s``, RHL 6 → 5)**: ``vehicle[3]``,
   ``vehicle[2]``, ``vehicle[4]``, and ``vehicle[10]`` deliver and re-disseminate
   inside the rectangle. Meanwhile, out-of-area ``vehicle[7]`` (``ramp0``) and
   ``rampRsu`` drop forwarding with ``FORWARDING_DISABLED``.

Closed-Loop SUMO Adaptation
^^^^^^^^^^^^^^^^^^^^^^^^^^^

Every ``SumoHighwayVehicle`` instantiates the new ``DenmHazardResponseApp``
(`src/inet/applications/its/sumo/DenmHazardResponseApp.ned <../../../../src/inet/applications/its/sumo/DenmHazardResponseApp.ned>`__),
connecting Facilities hazard lifecycle signals to live SUMO vehicle control:

* On receiving an active (non-cancellation) DENM, if ``respondToHazard = true``,
  the app invokes ``SumoMobility::requestSpeed(warningSpeed)`` (here
  ``16.67 m/s ≈ 60 km/h``) and emits ``hazardReactionTriggered``.
* On receiving ``denmExpired`` (or a cancellation DENM, or after an optional
  ``releaseDelay``), it calls ``SumoMobility::releaseSpeedControl()`` and emits
  ``hazardReactionCleared``, restoring free-flow SUMO car-following behavior.

.. figure:: media/denm-closed-loop-braking.png
   :align: center
   :alt: Two-panel comparison showing vehicles decelerating from ~36 m/s to 16.67 m/s upon DENM reception at 4.25 s and re-accelerating after expiration at 11.0 s, versus flat high-speed cruise in the open-loop control.

   Closed-loop SUMO braking in ``HighwayProfile1`` versus open-loop reception in
   ``HighwayNoHazardResponse``. In both runs all 6 target-zone vehicles log
   ``denmReceived = 6``; only ``HighwayProfile1`` triggers **6** SUMO speed
   adaptations (between ``t = 4.2507 s`` and ``4.2651 s``), holding ``16.67 m/s``
   until ``t = 11.0 s`` when the DENM expires and SUMO smoothly accelerates back
   toward ``22.0–29.9 m/s``.

Metered On-Ramp MAPEM/SPATEM and Infrastructure-to-Vehicle Observation
----------------------------------------------------------------------

At the southwest on-ramp, ``SumoIntersectionStateProvider`` reads live phase
timing and topology from SUMO (``trafficLightIds = "n_ramp_meter"`` +
`ramp_intersection.xml <../ramp_intersection.xml>`__) and drives ``rampRsu``'s
``MapemService`` (BTP-B port 2003, ``its.messageId = 5``, 1 Hz) and
``SpatemService`` (BTP-B port 2004, ``its.messageId = 4``, 10 Hz). On-ramp
vehicles ``ramp0``, ``ramp1``, and ``ramp2`` instantiate
``IntersectionObservationApp`` to correlate received V2I SPATEM indications
against local SUMO signal phase ground truth.

.. figure:: media/qtenv-3d-ramp-meter.png
   :align: center
   :alt: 3D view of the metered on-ramp showing the blue sedan approaching a green traffic signal under the roadside RSU cantilever radiating cerulean SPATEM waves.

   Metered on-ramp (``ViewRampMeter`` at ``t ≈ 3.300000 s``) with
   ``SumoTrafficLightOsgVisualizer`` showing the live green signal aspect while
   ``rampRsu`` radiates a ``SPATEM`` wave over approaching vehicle ``ramp0``.

.. figure:: media/ramp-spatem-observation.png
   :align: center
   :alt: Timeline of SUMO ramp signal phase states and IntersectionObservationApp V2I SPATEM observations for ramp0, ramp1, and ramp2 showing sub-50 ms observation age.

   Ground-truth SUMO ramp meter state aligned with ``IntersectionObservationApp``
   observed movement phases (``-1`` before ramp entry, then cycling through ``3``
   Stop-And-Remain, ``6`` Protected-Movement-Allowed, and ``8`` Protected-Clearance).

Over the 16-second run, ``rampRsu`` transmits **16 MAPEMs** and **160 SPATEMs**,
yielding **72** total MAPEM and **694** total SPATEM vehicle receptions with
``movementObservationAge <= 50 ms`` throughout the active on-ramp window.

Access Profiles, Mixed-Mode Interop, Obstacles, and Embedded Backend Parity
---------------------------------------------------------------------------

Four profile and backend configurations isolate IEEE 802.11p vs. IEEE 802.11bd
NGV behavior, obstacle sensitivity, and simulator coupling fidelity:

.. figure:: media/profiles-and-obstacles.png
   :align: center
   :alt: Grouped bar chart comparing CAM transmissions, CAM receptions, RSU CAM receipts, and DENM reactions across Profile 1, Profile 2, Mixed NON_NGV_10, Mixed NGV Control, No Obstacles, and Embedded libsumo configurations.

   Aggregate 16-second scalar comparison across access profiles, mixed-mode
   fallback, free-space obstacle control, and embedded ``libsumo`` execution.

.. list-table:: Quantitative 16-second results across core highway configurations
   :header-rows: 1
   :widths: 24 12 12 12 12 12 16

   * - Configuration
     - CAM Gen/Tx
     - CAM Rx (Total)
     - RSU CAM Rx
     - DENM Rx
     - Hazard Reactions
     - MAPEM / SPATEM Rx
   * - ``HighwayProfile1`` (TraCI)
     - 1,174
     - 4,484
     - 542
     - 6
     - 6
     - 72 / 694
   * - ``HighwayProfile2`` (11bd NGV)
     - 1,174
     - 4,484
     - 542
     - 6
     - 6
     - 72 / 694
   * - ``HighwayMixed`` (``NON_NGV_10``)
     - 1,174
     - 4,484
     - 542
     - 6
     - 6
     - 72 / 694
   * - ``HighwayMixedNgvControl``
     - 1,171
     - 3,989
     - **0**
     - 6
     - 6
     - 72 / 693
   * - ``HighwayNoHazardResponse``
     - 1,174
     - 4,484
     - 542
     - 6
     - **0**
     - 72 / 694
   * - ``HighwayNoObstacles``
     - 1,174
     - **4,511**
     - 542
     - 6
     - 6
     - 72 / 694
   * - ``HighwayEmbedded`` (libsumo)
     - 1,174
     - 4,484
     - 542
     - 6
     - 6
     - 72 / 694

Notice three decisive outcomes:

* **Full backwards-compatible interoperability**: ``HighwayMixed`` pairs Profile 1
  RSUs with Profile 2 vehicles using ``legacyGeoNetworking = true``
  (``NON_NGV_10`` modulation fallback) and recovers all **542** RSU CAM receipts
  (227 at ``hazardRsu``, 315 at ``rampRsu``). Turning off fallback in
  ``HighwayMixedNgvControl`` drops RSU CAM receipts to **0** because legacy
  Profile 1 radios cannot decode native IEEE 802.11bd NGV frames.
* **Bit-for-bit TraCI vs. Embedded equivalence**: ``HighwayEmbedded`` runs
  the identical scenario inside the host process via ``libsumocpp`` and produces
  the exact same scalar totals (**1,174 / 4,484 / 542 / 6 / 6 / 72 / 694**) as
  socket-based ``HighwayProfile1``.

Channel Congestion, DCC Gatekeeping, and CAM Feedback
-----------------------------------------------------

Starting at ``t = 4.0 s``, ``backgroundLoad`` (stationed at ``(250, -22, 2) m``
with ``5 mW`` TX power) injects 1,200-byte frames every ``1.5 ms``, driving local
CBR measured at ``eb_platoon0`` up to a peak around **90.2%**, well above the
**62%** congestion feedback threshold.

.. figure:: media/congestion-dcc-feedback.png
   :align: center
   :alt: Channel Busy Ratio time series and grouped CAM load comparison showing CAM feedback reducing generated CAMs by 40.5% under heavy channel saturation.

   Access-layer CBR trajectory (``eb_platoon0``) and 16-second CAM load comparison
   between ``HighwayCongestionDccOff``, ``HighwayCongestionDccOn``, and
   ``HighwayCongestionCamFeedback``.

* With **DCC only** (``HighwayCongestionDccOn``), ``CamService`` keeps
  triggering kinetically (**1,562** CAMs generated), while DCC rate gating
  admits only **1,186** transmissions (**3,389** total CAM receptions).
* With **DCC + Facilities CAM Feedback** (``HighwayCongestionCamFeedback``),
  ``CamService`` scales back its own generation interval when effective CBR
  exceeds the threshold, cutting generated CAMs by **40.5%** to **929** and
  transmissions by **22.3%** to **921** (**2,657** total CAM receptions),
  preventing redundant queue buildup before packets ever reach the MAC.

Reproducing the Showcase
------------------------

Run interactive 3D visual presets or execute the full 16-second verification matrix
from ``showcases/wireless/itsg5/highway``:

.. code-block:: sh

   cd showcases/wireless/itsg5/highway

   # Interactive 3D OpenSceneGraph presets (SUMO must be installed)
   inet --release -u Qtenv -c ViewOverview -r 0
   inet --release -u Qtenv -c ViewOverpass -r 0
   inet --release -u Qtenv -c ViewRampMeter -r 0
   inet --release -u Qtenv -c ViewHazardGantry -r 0
   inet --release -u Qtenv -c ViewObstacleRays -r 0

   # Headless release batch run of all experimental configurations
   for cfg in HighwayProfile1 HighwayProfile2 HighwayMixed HighwayMixedNgvControl \
              HighwayNoHazardResponse HighwayNoObstacles HighwayEmbedded \
              HighwayCongestionDccOff HighwayCongestionDccOn HighwayCongestionCamFeedback; do
       inet --release -u Cmdenv -c "$cfg" -r 0
   done

   # Regenerate Matplotlib figures (inside the OMNeT++ Python environment)
   python3 plot_highway.py

   # Optional: rebuild SUMO network or procedural 3D OSG assets
   netconvert --node-files highway.nod.xml --edge-files highway.edg.xml \
       --connection-files highway.con.xml --tllogic-files highway.tll.xml \
       --offset.disable-normalization true --no-turnarounds true \
       --write-metadata false --output-file highway.net.xml

To inspect the PCAPNG traces recorded by ``hazardRsu`` and ``rampRsu`` in
``HighwayProfile1`` (note ``frame.time_relative`` is measured relative to each
capture's first frame near ``t = 0.1 s``):

.. code-block:: sh

   # Inspect the DENM seq_num=5 emission from hazardRsu (simtime t = 4.250104 s)
   tshark -n -r results/HighwayProfile1-hazard.pcapng \
       -Y 'geonw.ch.htype == 0x41 && geonw.seq_num == 5' \
       -T fields -e frame.time_relative -e wlan.sa -e wlan.da \
       -e geonw.bh.rhl -e geonw.seq_num -e btpb.dstport -e its.messageId

   # Inspect MAPEM (port 2003, msgId 5) and SPATEM (port 2004, msgId 4) on rampRsu
   tshark -n -r results/HighwayProfile1-ramp.pcapng \
       -Y 'btpb.dstport == 2003 || btpb.dstport == 2004' \
       -T fields -e frame.time_relative -e wlan.sa -e wlan.da \
       -e btpb.dstport -e geonw.ch.htype -e its.messageId | head -n 12
