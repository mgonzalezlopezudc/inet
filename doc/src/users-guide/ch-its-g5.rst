.. _ug:cha:its-g5:

ETSI ITS-G5 Vehicular Networking
================================

Radar, cameras, and lidar give an automated vehicle *"line-of-sight eyes"* —
yet they cannot see around a blind urban corner, through a tall freight truck
blocking the lane ahead, or three cars up a foggy motorway where an emergency
brake event just started. **Vehicle-to-Everything (V2X)** wireless
communication gives vehicles *"cooperative vision"*: cars broadcast their own
kinematics (V2V), roadside traffic lights announce upcoming signal phases
(V2I), and hazards propagate instantaneously around corners and through
occluding traffic.

In Europe, direct short-range V2X on the dedicated **5.9 GHz ITS spectrum** is
standardized as **ETSI ITS-G5**, built on **IEEE 802.11p** (Access Profile 1)
and its next-generation evolution **IEEE 802.11bd NGV** (Access Profile 2).
If you already know ordinary IEEE 802.11 Wi-Fi, you might wonder why cars
cannot just use standard 20 MHz Wi-Fi. This chapter explains the physics and
networking principles that make vehicular wireless uniquely challenging —
Doppler spread, OCB mode, NGV midambles, Decentralized Congestion Control
(DCC), geographic routing (**GeoNetworking**), **BTP**, and cooperative
**Facilities** services — and shows how to configure and experiment with
INET's ETSI ITS-G5 Release 2 stack. For C++ architecture, packet formats, and
extension APIs, see :doc:`/developers-guide/ch-its-g5`.

.. _ug:sec:itsg5:theory:

Theoretical Foundations of Vehicular Wireless (V2X)
---------------------------------------------------

Why Standard Wi-Fi Fails at Highway Speeds
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Ordinary indoor IEEE 802.11a/g/n/ac Wi-Fi breaks down in three distinct ways
when mounted on moving vehicles:

1. **Association takes far too long → OCB mode**: Two cars passing in opposite
   highway lanes at 130 km/h each have a relative closing speed of **260 km/h
   (72 m/s)**. Within a typical 300 m radio range, they stay in contact for
   barely 8 seconds — and in an urban intersection, less than 2 seconds!
   Standard Wi-Fi scanning, authentication, BSS association, and DHCP take
   hundreds of milliseconds to several seconds. ITS-G5 therefore operates
   **Outside the Context of a BSS (OCB)**: every station tunes directly to the
   shared 5.9 GHz control channel with a wildcard BSSID and transmits data
   frames **immediately with zero association handshake**.
2. **Outdoor multipath delay spread → 10 MHz half-clocked OFDM**: Inside an
   office, radio reflections bounce off nearby walls within ~50–100 ns. On a
   highway with trucks, bridges, and buildings, delayed echoes arrive up to
   **1 µs** after the direct ray — exceeding standard 20 MHz Wi-Fi's 0.8 µs
   OFDM cyclic prefix (guard interval) and causing severe Inter-Symbol
   Interference (ISI). IEEE 802.11p halves the channel bandwidth from 20 MHz
   to **10 MHz**, which **doubles every OFDM time parameter**: the cyclic
   prefix stretches to **1.6 µs** and the symbol duration doubles to **8 µs**,
   making the signal resilient to outdoor reflections.
3. **High relative velocity → Doppler spread and 802.11bd NGV midambles**:
   At carrier frequency :math:`f_c = 5.9\text{ GHz}` and relative speed
   :math:`v = 72\text{ m/s}`, the maximum Doppler shift is:

   .. math::

      f_d = \frac{v \cdot f_c}{c} \approx \frac{72 \times 5.9 \times 10^9}{3 \times 10^8} \approx 1{,}416\text{ Hz}

   The wireless channel's **coherence time** (:math:`T_c \approx 0.423 / f_d`)
   shrinks to just **~300 µs**! In legacy IEEE 802.11p, the receiver estimates
   the channel *only once* during the frame's opening preamble — so long frames
   suffer degrading channel estimates near the tail. **IEEE 802.11bd (Next
   Generation V2X, Profile 2)** directly fixes this by inserting periodic
   **midambles** (fresh training symbols every 4, 8, or 16 OFDM symbols) inside
   the data payload, upgrading coding to LDPC, and optionally transmitting up
   to **3 SIFS-spaced group-frame repetitions** to boost broadcast reliability
   without waiting for ACKs (which broadcasts cannot use).

The Hidden Danger of Traffic Jams: Decentralized Congestion Control (DCC)
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Every vehicle broadcasts safety status beacons (CAMs) up to **10 times per
second**. On an empty country road that consumes less than 1% of the 10 MHz
channel. Now place **200 vehicles** inside radio range during a multi-lane
highway traffic jam: :math:`200 \times 10 = 2{,}000` unacknowledged broadcast
packets per second fight over one contention-based channel! Collisions surge,
the channel enters **congestion collapse**, and an urgent emergency brake
warning gets drowned out by routine beacons.

ETSI ITS-G5 prevents channel collapse through **Decentralized Congestion
Control (DCC)** driven by the **Channel Busy Ratio (CBR)** — the fraction of
each 100 ms window during which the radio detects channel energy above
−85 dBm (or transmits locally). Because congestion is a neighborhood problem
(including hidden terminals two hops away), INET implements **three
coordinated DCC layers**:

.. figure:: figures/itsg5_dcc_mechanism.png
   :align: center
   :width: 100%

   How ETSI EN 303 797 Access-Layer DCC off-time (:math:`t_{\text{off}}`) and
   Facilities CAM rate adaptation stretch smoothly above the ``CBR = 0.62``
   threshold to prevent channel collapse in dense traffic jams.

1. **Access-Layer Admission Gate**: Enforces a hard **4 ms** per-frame airtime
   cap, a **30 ms rolling 1-second airtime budget** per station, and an
   adaptive quiet **off-time** :math:`t_{\text{off}}` between successive
   transmissions (25 ms when :math:`\text{CBR} \le 0.62`, ramping steeply up to
   1,000 ms as :math:`\text{CBR} \to 1.0`).
2. **Network-Layer 2-Hop Global CBR**: Stations piggyback their local and
   1-hop neighbor CBR values inside Single-Hop Broadcast headers so every
   station learns the worst-case congestion across its **2-hop interference
   neighborhood** (``globalChannelBusyRatio``).
3. **Facilities-Layer CAM Feedback**: Rather than letting the application keep
   generating 10 Hz CAMs only to watch them stall or drop at the MAC gate,
   ``CamService`` reads the effective CBR and smoothly stretches its minimum
   CAM generation interval from 100 ms up to 1,000 ms — keeping queues clear so
   high-priority hazard warnings (**DENMs**) sail straight onto the air!

Why Geographic Routing Replaces IP: GeoNetworking and BTP
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Suppose an icy bridge or stalled car appears at GPS coordinates
``(43.3328° N, 8.4106° W)``. Who needs that warning? **Not** a specific IP
address — you do not even know the IP addresses of approaching cars! You want
to reach **every vehicle currently inside a 100-meter geographic zone upstream
of the hazard**, even if the hazard is beyond your own single-hop radio range.

**ETSI GeoNetworking** (EtherType ``0x8947``) replaces topological IP routing
with **position-based geographic routing**. Every station maintains a
**Location Table** of nearby neighbors' coordinates (refreshed by periodic
beacons and Single-Hop Broadcast headers) and supports two key dissemination
modes in INET:

- **Single-Hop Broadcast (SHB)**: Broadcasts directly to all 1-hop radio
  neighbors (used for CAM, MAPEM, and SPATEM).
- **GeoBroadcast (GBC)**: Targets a geographic **circle**, **rectangle**, or
  **ellipse** destination area (used for DENM hazard warnings):

  1. **Outside the target area (Greedy Unicast)**: The sender looks up its
     Location Table and unicasts the packet to the neighbor physically closest
     to the center of the destination area. If no neighbor is closer yet,
     optional **store-carry-forward** buffers the packet until a moving car
     carries it into range of a better forwarder!
  2. **Inside the target area (Simple Broadcast)**: Once the packet crosses
     into the target zone, receiving stations deliver it upward to the
     Facilities layer and rebroadcast it across the area — bounded by hop
     limit, duplicate sequence filtering, and per-source rate limits so
     broadcast storms never form.

.. figure:: figures/itsg5_geobroadcast_forwarding.png
   :align: center
   :width: 100%

   Multi-hop GeoBroadcast (GBC) hazard delivery: an RSU outside the target
   zone sends greedy unicast hops via a relay vehicle until the warning enters
   the circular destination area, where it is accepted and broadcast to all
   vehicles inside the zone.

Sitting right above GeoNetworking is the **Basic Transport Protocol (BTP)** —
an ultra-lean 4-byte alternative to UDP that multiplexes Facilities messages by
16-bit destination port (``BTP-B``): ``2001`` for CAM, ``2002`` for DENM,
``2003`` for MAPEM, and ``2004`` for SPATEM.

Facilities Layer: Cooperative Awareness, Hazards, and Smart Intersections
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

The **Facilities layer** defines the standardized cooperative messages encoded
compactly via **ASN.1 Unaligned Packed Encoding Rules (UPER)** (bit-packed with
zero wasted alignment bytes):

- **CAM (Cooperative Awareness Message, port 2001)**: *"Here I am!"* —
  announces station type, position, speed, and heading over SHB. Rather than
  blindly sending at a fixed rate, a vehicle checks **kinematic triggers**
  every 100 ms and transmits whenever its position moved **> 4 m**, its heading
  changed **> 4°**, or its speed changed **> 0.5 m/s** (clamped between
  ``dccMinimumInterval`` and a 1 s heartbeat). Stopped cars naturally slow down
  to 1 Hz, while fast-turning cars report up to 10 Hz!
- **DENM (Decentralized Environmental Notification Message, port 2002)**:
  *"Watch out ahead!"* — event-driven hazard alerts (e.g., stationary vehicle
  or emergency electronic brake engagement, Cause 99 / SubCause 1) identified
  by a globally unique **Action ID** ``(originatingStationId, sequenceNumber)``,
  with configurable geographic destination area, validity duration,
  repetitions, and explicit cancellation.
- **MAPEM (MAP Extended Message, port 2003)** and **SPATEM (Signal Phase and
  Timing Extended Message, port 2004)**: Broadcast by an RSU at a signalized
  intersection. MAPEM describes the digital lane geometry and which traffic
  movements map to which signal groups; SPATEM broadcasts the live signal
  color (red/yellow/green) and remaining phase timing bounds so approaching
  vehicles can optimize green-wave speed (GLOSA) or request emergency-vehicle
  corridor priority.

.. _ug:sec:itsg5:overview:

ETSI ITS-G5 Modeling in INET
----------------------------

An ITS-G5 station in INET is modeled by the :ned:`ItsStation` compound node,
which acts as either a vehicle **On-Board Unit (OBU)**
(``roadsideUnit = false``) or a **Roadside Unit (RSU)**
(``roadsideUnit = true``). It connects Facilities services over :ned:`Btp` and
:ned:`GeoNetworking` to an :ned:`ItsG5Interface` operating in OCB mode on a
10 MHz channel in ``band5_9GHz``.

.. figure:: figures/itsg5_stack.png
   :align: center
   :width: 100%

   Complete protocol stack, Facilities services, BTP-B ports, GeoNetworking,
   Access Profiles 1 & 2, and the three-layer closed-loop DCC architecture
   inside :ned:`ItsStation`.

The model is enabled by the ``ItsG5`` feature (enabled by default), with
optional ``ItsG5Showcases``, ``ItsG5OsgShowcases``, ``ItsG5SumoShowcases``, and
``ItsG5SumoOsgShowcases`` features for 2D/3D and SUMO-coupled scenarios.

.. figure:: figures/itsg5_road.png
   :align: center
   :width: 82%
   :alt: A roadside mast followed by the relay, sending vehicle and receiver on a straight road.

   Qtenv view of an ITS-G5 road scenario using INET's realistic icons: the
   roadside unit (left) overlooks the relay car, sending vehicle, and receiver
   sharing ``radioMedium`` and ``coordinateSystem``.

Key modules inside :ned:`ItsStation` include:

- :ned:`ItsStation`: complete unsigned ETSI ITS-G5 Release 2 station combining
  :ned:`ItsPosition`, :ned:`ItsG5Interface`, :ned:`GeoNetworking`, :ned:`Btp`,
  :ned:`CamService`, :ned:`DenmService`, optional :ned:`MapemService` and
  :ned:`SpatemService`, :ned:`DenmEventSource`, and optional
  :ned:`PcapRecorder`.
- :ned:`ItsG5Interface`: extends :ned:`Ieee80211Interface` for 10 MHz OCB
  operation with EDCA QoS, :ned:`Ieee80211MgmtOcb`, channel busy ratio
  measurement, and :ned:`ItsG5Dcc` admission control.
- :ned:`GeoNetworking` and :ned:`ItsPosition`: geographic addressing, periodic
  beacons, SHB, GBC forwarding, and 2-hop global congestion reporting.
- :ned:`Btp`: ETSI Basic Transport Protocol multiplexing Facilities services
  over BTP-A and BTP-B ports.
- :ned:`CamService`, :ned:`DenmService`, :ned:`MapemService`,
  :ned:`SpatemService`: Release 2 Facilities services with ASN.1 UPER encoding.

.. _ug:sec:itsg5:access-profiles:

Access Layer Profiles (802.11p and 802.11bd NGV)
------------------------------------------------

:ned:`ItsG5Interface` operates in OCB mode with Block Ack, aggregation, and
fragmentation disabled by default. Channels ``0..6`` map to 10 MHz channels
starting at 5.855 GHz (default :par:`channelNumber = 4`, 5.900 GHz). Select
between Profile 1 and Profile 2 via :par:`profile`:

.. list-table:: Comparison of ITS-G5 access profiles in INET
   :header-rows: 1
   :widths: 15 21 20 22 22

   * - Profile
     - Radio Mode Set
     - Default Bitrate
     - LLC / Framing
     - Busy Ratio Observer
   * - Profile 1 (``profile = 1``)
     - ``"p"`` (IEEE 802.11p, 10 MHz OFDM)
     - 6 Mbps
     - :ned:`Ieee80211LlcLpd` (LLC/SNAP, EtherType ``0x8947``)
     - :ned:`ItsG5LocalBusyRatio` (medium arrivals > −85 dBm)
   * - Profile 2 (``profile = 2``)
     - ``"bd"`` (IEEE 802.11bd, 10 MHz NGV)
     - 6.5 Mbps (MCS 1, QPSK)
     - :ned:`ItsG5Llc` (EPD for native NGV; LLC/SNAP for legacy)
     - :ned:`ItsG5RadioEnvironmentMeasurement` (100 ms radio states)

When a Profile 2 station must interoperate with Profile 1 stations, set
``legacyGeoNetworking = true`` on :ned:`ItsStation` so GeoNetworking frames
(including forwarded relays) use legacy ``NON_NGV_10`` format with LLC/SNAP
encapsulation. Profile 2 also models NGV midamble periodicity (4, 8, or 16
symbols) and 0–3 SIFS-spaced group-frame repetitions via :ned:`ItsG5Tx` with
automatic duplicate suppression in :ned:`ItsG5Mac`.

.. note::

   For Profile 1 channel busy ratio measurement (:ned:`ItsG5LocalBusyRatio`),
   configure :ned:`Ieee80211ScalarRadioMedium` with arrival filters disabled
   (``rangeFilter = ""``, ``listeningFilter = false``,
   ``macAddressFilter = false``, ``radioModeFilter = false``) so signals above
   −85 dBm are observed even during local transmission.

.. _ug:sec:itsg5:dcc:

Configuring Decentralized Congestion Control (DCC)
--------------------------------------------------

All three DCC layers can be toggled and observed independently:

1. **Access-layer admission (:ned:`ItsG5Dcc`)**: Enabled by default
   (``wlan.dccEnabled = true``). Enforces the 4 ms per-exchange cap, 30 ms
   rolling 1 s airtime budget, and ETSI EN 303 797 off-time curve.
2. **Network-layer global CBR (:ned:`GeoNetworking`)**: Enabled by default
   (``globalCongestionEnabled = true``). Computes ``globalChannelBusyRatio``
   from 1-hop neighbor reports, which :ned:`ItsG5Dcc` prefers over local CBR
   when available.
3. **Facilities CAM feedback (:ned:`CamService`)**: Enabled by setting
   ``camCongestionFeedbackEnabled = true`` on :ned:`ItsStation`. Scales the
   minimum CAM interval linearly from :par:`dccMinimumInterval` (default
   ``100ms``) at CBR ≤ 0.62 up to 1 s at CBR 1.0.

.. figure:: figures/itsg5_cam_congestion_feedback.png
   :align: center
   :width: 86%

   Measured transmitted and decoded CAM counts across Profile 1 (802.11p) and
   Profile 2 (802.11bd NGV) with and without Facilities congestion feedback
   under sustained background channel load.

.. _ug:sec:itsg5:geonet-btp:

Configuring GeoNetworking and BTP
---------------------------------

:ned:`GeoNetworking` automatically constructs its 64-bit GN address from
:par:`stationType` and the interface MAC address, maps Traffic Classes ``0..3``
to IEEE 802.11 EDCA User Priorities ``{7, 5, 3, 1}``, and maintains its
neighbor Location Table automatically.

:ned:`Btp` demultiplexes upper-layer services using its :par:`localPorts`
array, pre-configured on :ned:`ItsStation` to ``2001`` (:ned:`CamService`),
``2002`` (:ned:`DenmService`), ``2003`` (:ned:`MapemService` when
``mapemEnabled = true``), and ``2004`` (:ned:`SpatemService` when
``spatemEnabled = true``).

.. _ug:sec:itsg5:facilities:

Configuring Facilities Services
-------------------------------

A minimal ``omnetpp.ini`` setup for an RSU triggering a circular DENM hazard
zone alongside moving vehicles on a 5.9 GHz scalar medium:

.. code-block:: ini

   *.coordinateSystem.sceneLatitude = 43.3328deg
   *.coordinateSystem.sceneLongitude = -8.4106deg

   *.radioMedium.rangeFilter = ""
   *.radioMedium.listeningFilter = false
   *.radioMedium.macAddressFilter = false
   *.radioMedium.radioModeFilter = false

   *.rsu.roadsideUnit = true
   *.rsu.wlan.profile = 1
   *.rsu.eventSource.triggerTime = 1s
   *.rsu.eventSource.destinationShape = "circle"
   *.rsu.eventSource.radius = 50m

   *.car*.wlan.profile = 1
   *.car*.camCongestionFeedbackEnabled = true

To inspect multi-hop forwarding visually in Qtenv, attach
:ned:`ItsPacketExchangeCanvasVisualizer` (see :doc:`ch-automotive-platform`),
which draws separate color-coded delivery curves and live latency tooltips for
CAM, DENM, MAPEM, and SPATEM right over the moving cars.

.. _ug:sec:itsg5:sumo:

Coupling ITS-G5 with Eclipse SUMO and Cooperative Driving Applications
----------------------------------------------------------------------

ITS-G5 stations come alive when driven by real microscopic road traffic from
**Eclipse SUMO** (detailed next in :doc:`ch-sumo`). Replace :ned:`ItsStation`'s
mobility submodule with :ned:`SumoMobility` (or spawn vehicles dynamically via
:ned:`SumoNodeManager`), and add INET's cooperative driving applications under
``inet.applications.its.sumo``:

- :ned:`EmergencyBrakeApp` and :ned:`DenmHazardResponseApp`: Trigger an
  electronic brake DENM (Cause 99 / SubCause 1) with optional congestion- and
  stopping-margin-aware repetition scheduling, and react on following vehicles
  with multi-event speed arbitration.
- :ned:`SumoIntersectionStateProvider` and :ned:`IntersectionObservationApp`:
  Bridge live SUMO traffic-light timing into an RSU's :ned:`MapemService` and
  :ned:`SpatemService`, enabling approaching vehicles to calculate Green Light
  Optimal Speed Advisory (GLOSA) or emergency-vehicle :ned:`CorridorPriorityApp`
  preemption.
- :ned:`CooperativeCruiseControl` and :ned:`CooperativeMergeApp`: Model
  CAM-driven platoon following and highway on-ramp gap coordination.

.. _ug:sec:itsg5:next:

Where to Go Next
----------------

In V2X simulations, wireless packets do not merely observe cars moving along
fixed tracks — a brake warning or green-wave advisory actively *changes* how
drivers accelerate, brake, and change lanes, which in turn changes future radio
distances, truck shadowing, and channel congestion! Chapter :doc:`ch-sumo`
explains the theory and mechanics of **bidirectional traffic co-simulation with
Eclipse SUMO**.
