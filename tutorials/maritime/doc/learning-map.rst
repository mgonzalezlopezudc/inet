Maritime Learning Map, Model Decision Matrix & Glossary
=======================================================

This reference guide helps students, researchers, and engineers navigate the
INET maritime stack — from underwater acoustic and optical physics to
reservation MACs, depth/vector routing, delay-tolerant networking (BPv7),
coastal VDES/LEO satellite constellations, and 3D OpenSceneGraph visualization.

.. contents:: On this page
   :local:
   :depth: 2

---

Learning Tracks by Role
-----------------------

.. figure:: learning-tracks.svg
   :width: 100%
   :align: center

   Four curated learning tracks spanning physical channels, MAC/routing,
   AUV localization, coastal VDES/LEO constellations, and BPv7 DTN.

Pick the track that matches your goal. To run a fleet without a GUI,
start with :ref:`lost bids in Cmdenv <maritime-fleet-cmdenv>`.

1. Networking Student (Zero to End-to-End)
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

1. Build a seabed-to-shore network step by step in
   :doc:`Maritime Seabed-to-Shore Tutorial </tutorials/maritime/doc/index>`.
2. Experiment with live underwater path loss, noise, and DBR timers in
   :doc:`Interactive Maritime Physics Explorer </tutorials/maritime/doc/explorer>`.
3. Compare single-hop and multi-hop acoustic networks in
   :doc:`Acoustic Link </showcases/acoustic/doc/index>` and
   :doc:`Acoustic Network </showcases/acousticnetwork/doc/index>`.
4. Explore coastal marine gateways and freshness policies in
   :doc:`Maritime Gateway </showcases/maritimegateway/doc/index>` and
   :doc:`Gateway Freshness </showcases/maritimegateway/freshness/doc/index>`.
5. Inspect store-and-forward delivery in
   :doc:`DTN Collection </showcases/dtncollection/doc/index>`.
6. See all tiers working together in the
   :doc:`Maritime End-to-End Capstone Showcase </showcases/maritimecapstone/doc/index>`.
7. Work through structured 60-minute assignments in
   :doc:`Classroom & Self-Study Maritime Labs </tutorials/maritime/doc/labs>`.

2. Underwater Acoustics & MAC/Routing Researcher
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

1. Compare analytical Thorp/Wenz channels with ray-traced BELLHOP replay in
   :doc:`Acoustic Channels </showcases/acousticchannels/doc/index>` and
   :doc:`BELLHOP Replay </showcases/underwater/bellhop/doc/index>`.
2. Evaluate modem presets, energy accounting, and reception models in
   :doc:`Acoustic Modems </showcases/acousticmodems/doc/index>`,
   :doc:`Acoustic Energy </showcases/acousticenergy/doc/index>`, and
   :doc:`Underwater Reception </showcases/underwater/reception/doc/index>`.
3. Study contention and reservation MACs (ALOHA, T-Lohi, Slotted FAMA) in
   :doc:`Slotted FAMA </showcases/acousticfama/doc/index>` and
   :doc:`Underwater Scheduling </showcases/underwater/scheduling/doc/index>`.
4. Benchmark Flooding, DBR, VBF, and HH-VBF multi-hop forwarding in
   :doc:`Underwater Routing </showcases/underwaterrouting/doc/index>`.
5. Explore hybrid short-range blue-green optical links in
   :doc:`Underwater Optical </showcases/underwateroptical/doc/index>`.

3. AUV / Marine Robotics Engineer
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

1. Model 3D AUV trajectories and moving acoustic channels in
   :doc:`Underwater Mobility </showcases/underwatermobility/doc/index>` and
   :doc:`Mobile Acoustic Replay </showcases/acousticmobilereplay/doc/index>`.
2. Run acoustic ranging, live 3D localization, and dead-reckoning fusion in
   :doc:`Underwater Ranging </showcases/underwaterranging/doc/index>`.
3. Compare four pairs of runs in the :doc:`autonomous survey <autonomous-survey>`.
   Measure position error, missed waypoints, task assignments and remaining energy.
4. Visualize live 3D AUV missions, acoustic wavefronts, optical cones, and DTN
   bundle transfers in
   :doc:`Ocean Survey in OpenSceneGraph </showcases/maritime-osg-underwater/doc/index>`.
5. Bridge underwater JANUS frames into IP/DTN shore pipelines in
   :doc:`JANUS Gateway </showcases/maritimegatewayjanus/doc/index>`.
6. Combine ocean-current drift, sound-speed profiles, and optical offload in
   :doc:`AUV Data-Mule Swarm, Ocean Currents & SSP </showcases/maritimeswarm/doc/index>`.

4. Maritime RF, VDES & LEO Satellite Engineer
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

1. Review coastal maritime RF propagation in
   :doc:`Maritime Propagation </showcases/wireless/maritimepropagation/doc/index>`.
2. Explore VHF Data Exchange System (AIS, ASM, VDE-TER, VDE-SAT) in
   :doc:`VDES Overview </showcases/vdes/index>`,
   :doc:`VDE-TER Terrestrial </showcases/vdes/terrestrial/doc/index>`,
   :doc:`ASM Offloading </showcases/vdes/asmoffloading/doc/index>`, and
   :doc:`Spectrum Sharing </showcases/vdes/sharing/doc/index>`.
3. Evaluate single-satellite and multi-satellite LEO pass handovers in
   :doc:`VDE-SAT Satellite </showcases/vdes/satellite/doc/index>` and
   :doc:`VDE-SAT LEO Constellation Pass Handover </showcases/vdes/constellation/doc/index>`.
4. Combine multi-bearer gateways (UDP, VDE-TER, VDE-SAT, BPv7 DTN) in
   :doc:`Adaptive Maritime Gateway </showcases/maritimegatewayvde/adaptive/doc/index>`,
   :doc:`DTN TCPCLv4 </showcases/dtncollection/tcpcl/doc/index>`, and
   :doc:`BPSec Protection </showcases/dtncollection/protection/doc/index>`.
5. Visualize coastal vessels, AIS/VDE-TER links, and LEO satellite sky arcs in
   :doc:`North Light in OpenSceneGraph </showcases/maritime-osg-vdes/doc/index>`.

---

Which Model Should I Pick? (Decision Matrix)
--------------------------------------------

Underwater Channels & Physical Layer
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

.. list-table::
   :header-rows: 1
   :widths: 24 28 24 24

   * - Model
     - Physics / Fidelity
     - Best For
     - Trade-Offs
   * - ``AcousticPathLoss`` + ``AcousticBackgroundNoise``
     - Analytical Thorp absorption, geometric spreading (:math:`k`), and Wenz ambient noise (1–50 kHz).
     - Fast parameter sweeps, protocol design, teaching, and unit tests.
     - Ignores sound-speed profiles (SSP), seabed reflections, and multipath fading.
   * - BELLHOP v1 / v2 Replay (``AcousticChannelReplay``)
     - Offline ray-traced arrivals (eigenrays, delay spread, bathymetry) replayed from external datasets.
     - Site-specific oceanography, shadow zones, and high-fidelity PHY validation.
     - Requires pre-computed BELLHOP tables for the scenario geometry.
   * - ``OpticalPathLoss`` (``OpticalInterface``)
     - 3D directional cone geometry (``beamHalfAngle``, ``fieldOfViewHalfAngle``) + Beer-Lambert exponential extinction.
     - High-rate short-range AUV-to-dock or sensor-to-buoy offloading (5–50 m).
     - Requires line-of-sight alignment and degrades rapidly in turbid coastal water.

Underwater MAC Protocols
~~~~~~~~~~~~~~~~~~~~~~~~

.. list-table::
   :header-rows: 1
   :widths: 24 26 26 24

   * - MAC Module
     - Channel Access Mechanism
     - Best For
     - Watch Out For
   * - ``AckingMac`` (default in ``AcousticInterface``)
     - Unscheduled transmit-immediately (no contention resolution).
     - Point-to-point links, PHY/routing isolation, and tutorials.
     - No collision avoidance when multiple transmitters share a channel.
   * - ``AcousticSlottedAlohaMac``
     - Time-slotted random access with backoff.
     - Lightly loaded sensor fields and simple multi-node baselines.
     - Throughput saturates quickly under hidden terminals and long propagation delays.
   * - ``AcousticToneAccessMac`` (T-Lohi)
     - Tone-based contention rounds with orthogonal frequency pilot contender counting.
     - Contested underwater channels and U8 broadcast/multicast routing.
     - Adds contention-round overhead proportional to max propagation delay.
   * - ``AcousticFamaMac`` (Slotted FAMA)
     - Slotted RTS/CTS floor acquisition with broadcast support.
     - Moderate-to-heavy traffic with hidden terminals and multi-hop U8 forwarding.
     - Slot length scales with propagation delay; inefficient for tiny payloads.

Underwater Multi-Hop Routing (U8)
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

.. list-table::
   :header-rows: 1
   :widths: 22 26 26 26

   * - Protocol
     - Forwarding Criterion
     - Required Node Knowledge
     - Strengths / Limits
   * - ``UnderwaterFlooding``
     - Duplicate-suppressed broadcast flood.
     - None.
     - Highest delivery baseline; highest redundant transmissions and energy cost.
   * - ``UnderwaterDbr`` (DBR)
     - Depth progress toward the surface (holding time inversely proportional to depth gain).
     - Own depth (:math:`z`) only — no 3D localization needed.
     - Simple and resilient for bottom-to-surface collection; cannot route horizontally.
   * - ``UnderwaterVbf`` (VBF)
     - Virtual routing pipe from source to sink using a desirableness factor.
     - 3D node position (ground truth or live ``RuntimePositionAdapter`` estimate).
     - Energy-efficient in dense 3D networks; sensitive to sparse voids near the pipe.
   * - ``UnderwaterHhVbf`` (HH-VBF)
     - Hop-by-hop virtual pipe re-anchored at each forwarder.
     - 3D node position (ground truth or live estimate).
     - Recovers from voids better than VBF; slightly higher per-hop overhead.

Surface & Shore Backhaul Bearers
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

.. list-table::
   :header-rows: 1
   :widths: 24 26 26 24

   * - Backhaul Option
     - Typical Range & Latency
     - Best For
     - Key INET Modules
   * - Wired Ethernet / Direct UDP
     - Local / cabled shore link, < 10 ms.
     - Cabled observatories and baseline gateway testing.
     - ``MarineObservationGateway``, ``EthernetLink``
   * - Coastal VDE-TER (VHF)
     - 10–50 km coastal line-of-sight, ~100 ms–1 s.
     - Near-shore buoys, vessels, and AIS/ASM offloading.
     - ``VdesVessel``, ``VdeTerMac``, ``MarineMultiBearerGateway``
   * - LEO VDE-SAT Constellation
     - Global ocean coverage, intermittent multi-satellite passes.
     - Open-ocean buoys and vessels beyond VHF horizon.
     - ``VdeSatMac``, ``VdesOsgVisualizer``
   * - BPv7 DTN Store-and-Forward
     - Arbitrary disruption windows (seconds to hours).
     - Surviving intermittent contacts with local storage and optional BPSec.
     - ``BundleProtocolAgent``, ``BundleUdpCla``, ``BundleTcpCla``, ``MarineDtnMultiBearerGateway``

---

Maritime Glossary & Units Reference
-----------------------------------

Acronyms & Protocols
~~~~~~~~~~~~~~~~~~~~

.. glossary::

   AIS
      Automatic Identification System — maritime VHF broadcast system for vessel
      position, identity (MMSI), and safety messages.

   AoI
      Age of Information — elapsed time since the latest successfully received
      observation was generated at its source.

   ASM
      Application-Specific Messages — maritime VHF messaging offloaded onto
      VDES channels to relieve AIS congestion.

   BELLHOP
      Gaussian beam acoustic ray-tracing model used offline to generate
      site-specific underwater arrival tables replayed by INET.

   BPv7 / BPSec
      Bundle Protocol version 7 (RFC 9171) and Bundle Protocol Security
      (RFC 9172) for delay-tolerant store-and-forward networking and
      integrity/confidentiality blocks.

   DBR
      Depth-Based Routing — greedy underwater forwarding where shallower nodes
      use shorter holding timers to suppress deeper redundant forwarders.

   JANUS
      NATO STANAG 4748 standard digital underwater acoustic coding format for
      interoperable baseline discovery and short telemetry.

   MMSI
      Maritime Mobile Service Identity — 9-digit vessel or shore station
      identifier used in AIS and VDES addressing (e.g., ``244000001``).

   Slotted FAMA
      Slotted Floor Acquisition Multiple Access — RTS/CTS reservation MAC
      synchronized to slots longer than the maximum propagation delay.

   T-Lohi
      Tone-Lohi — energy-efficient underwater reservation MAC using short
      wake-up / contention tones (and orthogonal pilot frequencies in INET)
      before data transmission.

   TCPCLv4
      TCP Convergence-Layer Protocol version 4 (RFC 9174) for reliable BPv7
      bundle transfer over TCP with residence-time expiry.

   VBF / HH-VBF
      Vector-Based Forwarding / Hop-by-Hop VBF — 3D geographic underwater
      routing along a virtual cylindrical pipe toward the sink.

   VDES (VDE-TER / VDE-SAT)
      VHF Data Exchange System — ITU-R M.2092 maritime radio standard uniting
      AIS, ASM, terrestrial VHF data (VDE-TER), and LEO satellite data
      (VDE-SAT).

Units & Coordinate Conventions
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

- **Simulation time resolution (``simtime-resolution = ns``):** Most maritime
  scenarios set nanosecond ticks (``ns``) so acoustic ranging timestamps,
  optical propagation delays, and TDMA/VDES slot boundaries remain exact without
  rounding drift.
- **Depth & local 3D coordinates (ENU / depth-down):** In INET's local Cartesian
  frame used by underwater scenarios and ``MaritimeOsgVisualizer``, the sea
  surface sits at :math:`z = 0\text{ m}` (or ``surfaceZ``) and submerged nodes
  have **negative** :math:`z` coordinates (e.g., :math:`z = -15\text{ m}` is
  15 m deep).
- **Global coordinates (WGS84 / ECEF):** ``VdesOsgVisualizer`` and LEO
  ``VdeSatMac`` constellation scenarios map geographic latitude/longitude and
  orbital altitude onto Earth-centered coordinates for accurate elevation-angle
  and pass-handover geometry.
- **Power vs. spectral density (``dBm`` vs. ``dBmWpMHz``):** Narrowband
  receiver sensitivity and TX power are specified in ``dBm`` or ``W``
  (e.g., ``defaultSensitivity = -130dBm``), while wideband noise spectral
  density uses power per unit frequency (``WpHz`` / ``dBmWpMHz``). In
  ``AcousticBackgroundNoise``, Stojanovic/Wenz ambient noise levels in
  dB re 1 µPa²/Hz are converted to ``WpHz`` via the seawater acoustic impedance
  reference :math:`P_{\text{ref}} = 10^{-12} / (1025 \times 1500)\text{ W/Hz}`.
- **Optical extinction coefficient (``per_m``):** Beer-Lambert attenuation
  :math:`e^{-c d}` uses ``extinctionCoefficient`` :math:`c` in :math:`\text{m}^{-1}`
  (typical values: ~0.05 /m in pure open-ocean water, ~0.10–0.15 /m in clear
  ocean, ~0.30–0.50 /m in coastal water, >1.0 /m in turbid harbor water).
