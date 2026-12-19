.. _ug:cha:its-g5:

ETSI ITS-G5 Vehicular Networking
================================

This chapter describes INET's ETSI ITS-G5 Release 2 stack for vehicular
(V2X) communication on the 5.9 GHz band, covering the IEEE 802.11p (OCB) and
IEEE 802.11bd (NGV) access profiles, Decentralized Congestion Control (DCC),
GeoNetworking, Basic Transport Protocol (BTP), and Facilities services (CAM,
DENM, MAPEM, and SPATEM), including coupling with Eclipse SUMO traffic. For
C++ architecture, packet formats, and extension APIs, see
:doc:`/developers-guide/ch-its-g5`.

.. _ug:sec:itsg5:overview:

Overview
--------

An ITS-G5 station in INET is modeled by the :ned:`ItsStation` compound node,
which acts as either a vehicle On-Board Unit (OBU, ``roadsideUnit = false``) or
a Roadside Unit (RSU, ``roadsideUnit = true``). It connects Facilities
applications over :ned:`Btp` and :ned:`GeoNetworking` to an
:ned:`ItsG5Interface` operating outside the context of a BSS (OCB) on a 10 MHz
channel in ``band5_9GHz``.

.. figure:: figures/itsg5_road.png
   :align: center
   :alt: A roadside mast followed by the relay, sending vehicle and receiver on a straight road.

   In the ``CamMoving`` showcase, the red car sends position reports as
   it approaches the blue receiver. The teal relay can also hear the
   reports. The mast at the left is the roadside unit.

The model is enabled by the ``ItsG5`` feature (enabled by default), with
optional ``ItsG5Showcases``, ``ItsG5OsgShowcases``, ``ItsG5SumoShowcases``, and
``ItsG5SumoOsgShowcases`` features for 2D/3D and SUMO-coupled scenarios.

.. graphviz:: figures/itsg5_stack.dot
   :align: center
   :caption: Protocol stack and congestion-control feedback inside :ned:`ItsStation`.

Key modules include:

- :ned:`ItsStation`: complete unsigned ETSI ITS-G5 station combining
  :ned:`ItsPosition`, :ned:`ItsG5Interface`, :ned:`GeoNetworking`, :ned:`Btp`,
  :ned:`CamService`, :ned:`DenmService`, optional :ned:`MapemService` and
  :ned:`SpatemService`, :ned:`DenmEventSource`, and optional
  :ned:`PcapRecorder`.
- :ned:`ItsG5Interface`: extends :ned:`Ieee80211Interface` for 10 MHz OCB
  operation with EDCA QoS, :ned:`Ieee80211MgmtOcb`, channel busy ratio
  measurement, and :ned:`ItsG5Dcc` admission control.
- :ned:`GeoNetworking` and :ned:`ItsPosition`: geographic addressing, periodic
  beacons, Single-Hop Broadcast (SHB), GeoBroadcast (GBC) forwarding, and
  multi-hop congestion reporting.
- :ned:`Btp`: ETSI Basic Transport Protocol multiplexing Facilities services
  over BTP-A and BTP-B ports.
- :ned:`CamService`, :ned:`DenmService`, :ned:`MapemService`,
  :ned:`SpatemService`: Release 2 Facilities services with UPER encoding.

.. _ug:sec:itsg5:access-profiles:

Access Layer Profiles (802.11p and 802.11bd NGV)
------------------------------------------------

:ned:`ItsG5Interface` operates in OCB mode (wildcard BSSID, no scanning or
association) with Block Ack, aggregation, and fragmentation disabled. Channels
0--6 map to 10 MHz channels starting at 5.855 GHz (default
:par:`channelNumber = 4`, 5.900 GHz). The :par:`profile` parameter selects
between two access profiles:

.. list-table:: Comparison of ITS-G5 access profiles
   :header-rows: 1
   :widths: 16 20 22 20 22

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
``legacyGeoNetworking = true`` on :ned:`ItsStation` so GeoNetworking frames are
transmitted in ``NON_NGV_10`` format with LLC/SNAP encapsulation. Profile 2
also supports 0--3 SIFS-spaced group-frame repetitions via :ned:`ItsG5Tx` with
automatic duplicate suppression in :ned:`ItsG5Mac`.

.. note::

   For Profile 1 channel busy ratio measurement (:ned:`ItsG5LocalBusyRatio`),
   configure :ned:`Ieee80211ScalarRadioMedium` with arrival filters disabled
   (``rangeFilter = ""``, ``listeningFilter = false``,
   ``macAddressFilter = false``, ``radioModeFilter = false``) so signals above
   −85 dBm are observed even during local transmission.

.. _ug:sec:itsg5:dcc:

Decentralized Congestion Control (DCC)
--------------------------------------

Congestion control spans three coordinated layers:

1. **Access-layer admission (:ned:`ItsG5Dcc`)**: Enabled by default
   (``wlan.dccEnabled = true``). Enforces a 4 ms per-exchange data airtime
   limit, a 30 ms rolling 1 s airtime budget, and ETSI EN 303 797 off-time
   between transmissions (25 ms below CBR 0.62, scaling up to 1 s above 0.62).
2. **Network-layer global CBR (:ned:`GeoNetworking`)**: Enabled by default
   (``globalCongestionEnabled = true``). Piggybacks local and 1-hop CBR reports
   in SHB packets to compute ``globalChannelBusyRatio``, which :ned:`ItsG5Dcc`
   prefers over local CBR when available.
3. **Facilities CAM feedback (:ned:`CamService`)**: Enabled by setting
   ``camCongestionFeedbackEnabled = true`` on :ned:`ItsStation`. Scales the
   minimum CAM generation interval linearly from :par:`dccMinimumInterval`
   (default ``100ms``) at CBR ≤ 0.62 up to 1 s at CBR 1.0.

.. figure:: figures/itsg5_cam_congestion_feedback.png
   :align: center
   :width: 85%

   Transmitted and received CAM counts across access profiles with and without
   Facilities congestion feedback under sustained channel load.

.. _ug:sec:itsg5:geonet-btp:

GeoNetworking and BTP
---------------------

:ned:`GeoNetworking` auto-configures its 64-bit address from :par:`stationType`
and the interface MAC address, maps Traffic Classes ``0..3`` to IEEE 802.11
User Priorities ``{7, 5, 3, 1}``, and maintains a neighbor Location Table
refreshed by periodic beacons and SHB headers.

- **Single-Hop Broadcast (SHB)**: Used by CAM, MAPEM, and SPATEM for local
  one-hop dissemination.
- **GeoBroadcast (GBC)**: Targets a geographic **circle**, **rectangle**, or
  **ellipse** area. Outside the destination area, :ned:`GeoNetworking` applies
  **greedy** unicast forwarding toward the closest neighbor to the area center
  (with optional store-carry-forward buffering). Inside the area, it delivers
  locally to :ned:`Btp` and performs **simple** broadcast forwarding subject to
  hop limit, duplicate suppression, and per-source rate limits.

.. figure:: figures/itsg5_denm_forwarding.png
   :align: center
   :width: 85%

   Example multi-hop DENM delivery: two greedy unicast hops toward the
   destination area followed by an in-area broadcast.

:ned:`Btp` demultiplexes upper-layer services using its :par:`localPorts`
array. :ned:`ItsStation` pre-configures standard ETSI BTP-B ports:

- ``2001``: :ned:`CamService`
- ``2002``: :ned:`DenmService`
- ``2003``: :ned:`MapemService` (when ``mapemEnabled = true``)
- ``2004``: :ned:`SpatemService` (when ``spatemEnabled = true``)

.. _ug:sec:itsg5:facilities:

Facilities Services and Configuration
-------------------------------------

- **CAM (:ned:`CamService`)**: Vehicle stations check kinematic triggers every
  ``100ms`` (Δposition > 4 m, Δheading > 4°, or Δspeed > 0.5 m/s) within
  ``[dccMinimumInterval, 1s]``. RSUs transmit periodically at
  :par:`roadsideInterval` (default ``500ms``).
- **DENM (:ned:`DenmService` and :ned:`DenmEventSource`)**: Disseminates hazard
  alerts into a geographic area with configurable validity duration and
  repetition schedule.
- **MAPEM and SPATEM (:ned:`MapemService`, :ned:`SpatemService`)**: Publish
  intersection lane geometry and live signal phase/timing snapshots over SHB.

A minimal configuration for two ITS-G5 stations on a 5.9 GHz scalar medium:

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

.. _ug:sec:itsg5:sumo:

Coupling ITS-G5 with Eclipse SUMO
---------------------------------

ITS-G5 stations can be driven by live SUMO traffic (see
:ref:`ug:sec:mobility:sumo`) by replacing the mobility submodule of
:ned:`ItsStation` with :ned:`SumoMobility` and spawning vehicles through
:ned:`SumoNodeManager`. For signalized intersections,
:ned:`SumoIntersectionStateProvider` bridges :ned:`SumoScenarioManager` traffic
light timing into an RSU's :ned:`MapemService` and :ned:`SpatemService`, while
:ned:`IntersectionObservationApp` on equipped vehicles correlates incoming
MAPEM and SPATEM packets to track movement phase and minimum end-time bounds.
