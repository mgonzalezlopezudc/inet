.. _dg:cha:automotive-extensions:

LIN, SOME/IP, Automotive Gateways, ECU Scheduling, and Visualizers
==================================================================

This chapter documents the C++ architecture and Python companion tooling for
INET's additional automotive subsystems: the **LIN 2.2A** master-slave sub-bus,
**SOME/IP** service discovery and RPC middleware, **cross-bus gateways**,
**fixed-priority real-time ECU processors**, **connected vehicle brake
adapters**, **automotive Qtenv canvas visualizers**, and **DBC / LDF / FIBEX** database codecs. For theoretical
background and user-level network assembly, see :doc:`/users-guide/ch-lin`,
:doc:`/users-guide/ch-automotive-ethernet`, :doc:`/users-guide/ch-someip`,
:doc:`/users-guide/ch-automotive-platform`, and
:doc:`/users-guide/ch-cooperative-driving`.

.. figure:: figures/dev_automotive_extensions.png
   :align: center
   :width: 100%

   Architectural map of INET's LIN, SOME/IP, Automotive Gateway/ECU/Vehicle,
   Canvas Visualizer, and Python database-importer subsystems.

All four subsystems integrate cleanly through INET's standard protocol, signal,
socket, lifecycle, and visualizer extension points with **zero modifications
to the INET core kernel**.

.. _dg:sec:autoext:lin:

LIN Sub-Bus Architecture (``src/inet/linklayer/lin/``)
------------------------------------------------------

Unlike CAN (which simulates distributed wired-AND arbitration across peers), a
LIN cluster is strictly single-master. INET reflects that ownership cleanly in
three classes:

- :cpp:`LinBus`: Acts simultaneously as the shared single-wire medium and the
  master schedule engine. At initialization, it parses either the legacy
  :par:`frameIds` / :par:`dataLengths` arrays or the XML :par:`schedule`
  document via ``LinSchedule.{h,cc}``, validating LIN 2.2A slot duration bounds
  (both actual duration including :par:`responseDelay` and
  :math:`1.4 \times T_{\text{nominal}}`, where
  :math:`T_{\text{nominal}} = (34 + 10(n+1)) / \text{bitrate}`). At each slot
  start, :cpp:`LinBus` emits ``linHeader``, delivers the header to every
  connected :cpp:`LinNode`, collects responses at header completion (detecting
  simultaneous event-frame collisions or missing/corrupt responses), schedules
  frame completion at the exact wire end time, and broadcasts the valid
  :cpp:`Packet` (carrying ``[sync, PID, data..., checksum]``) via both
  ``linFrame`` and its ``port[]`` gates.
- :cpp:`LinNode`: Models a slave publisher, event-triggered responder, or
  passive monitor. It maintains ordered timestamped :par:`dataUpdates` plus a
  mutable :par:`data` buffer (or optional live updates arriving on its loose
  :gate:`dataIn` gate). When responding to an event header (:par:`eventId`), it
  automatically writes its own unconditional PID into byte 0 and clears its
  updated flag once transmitted. Fault injection hooks (:par:`suppressResponse`,
  :par:`corruptChecksum`) and wakeup pulses (:par:`wakeTime`,
  :par:`wakeDuration`) let protocol tests exercise error and sleep paths
  deterministically.
- ``LinFrame.h`` & ``LinSchedule.{h,cc}``: Pure, stateless helpers implementing
  6-bit-to-8-bit Protected ID parity calculation (``P0``, ``P1``), classic and
  enhanced inverted-sum checksums, and schedule-table switching / collision
  resolution state.

.. _dg:sec:autoext:someip:

SOME/IP Middleware Architecture (``src/inet/applications/someip/``)
-------------------------------------------------------------------

:cpp:`SomeIpApp` derives from :cpp:`ApplicationBase` (supporting full
:cpp:`OperationalBase` start/stop/crash lifecycle) and owns two independent
:cpp:`UdpSocket` instances:

- ``discoverySocket`` bound to :par:`discoveryPort` (default ``30490``) for
  ``FindService`` / ``OfferService`` SOME/IP-SD packets.
- ``methodSocket`` bound to :par:`localPort` (default ``30500``) for RPC
  ``REQUEST`` / ``RESPONSE`` exchanges.

``SomeIpMessage.h`` provides compact wire serialization and validation for the
16-byte big-endian AUTOSAR SOME/IP header and single-entry SOME/IP-SD packets
with an IPv4 Endpoint Option. Notice a subtle lifecycle invariant: on a client,
an active RPC transaction ends at the *earlier* of :par:`rpcTimeout` and the
cached offer's ``ttlSeconds`` expiry timer — ensuring a client never hangs
waiting on an expired provider endpoint. Stopping or crashing either peer
cleanly cancels all timers, closes both sockets, and emits
``serviceAvailable = false``.

.. _dg:sec:autoext:gateway-ecu:

Gateways, Real-Time ECU Scheduling, and Connected Vehicle Adapters
------------------------------------------------------------------

Located under ``src/inet/applications/automotive/``, these modules connect
external V2X events to multi-bus in-vehicle platforms:

- :cpp:`CanGateway` (``gateway/CanGateway.{h,cc}``): Subclasses
  :cpp:`FlexRayDemoApp` so it natively participates in FlexRay startup and
  static buffer writes while also accepting CAN ingress on :gate:`canIn` and
  emitting Ethernet packets (EtherType ``0x88B5``) on :gate:`ethernetOut`. It
  owns a serial FIFO service queue (:par:`processingTime`, :par:`capacity`) and
  an optional outage window (``[outageStart, outageEnd)``). Because FlexRay
  buffers overwrite rather than queue, each admitted CAN frame updates the
  target static buffer immediately upon gateway service completion while
  emitting a distinct packet onto Ethernet.
- :cpp:`AutomotiveEcu` (``gateway/AutomotiveEcu.cc``): Models a single-core
  fixed-priority real-time processor using :cpp:`OperationalBase` lifecycle
  hooks. It separates **CPU execution** (priority queue ordered by smaller
  priority number, FIFO within equal priority, with optional preemption saving
  remaining CPU time) from **FIFO output service** (:par:`outputTime`,
  :par:`outputCapacity`). Foreground packets pass through with all original
  INET tags preserved; background jobs (from periodic timers,
  :gate:`backgroundIn`, or subscribed ``linFrame`` signals via
  :par:`backgroundSignalSourceModule`) consume CPU cycles without emitting
  output packets. Deadline timers emit ``ecuDeadlineMissed`` at the exact due
  time without aborting work, allowing researchers to measure lateness
  distributions.
- **Connected Vehicle Brake Adapters** (``vehicle/``): ``BrakeCommand.h``
  defines the 8-byte numbered state-snapshot codec (``serial``,
  ``generationTimeMs``, ``remainingValidityMs``, and ``deceleration`` /
  withdrawal bit) shared by :cpp:`BrakeCanApp`, :cpp:`BrakeActuator` (FlexRay),
  :cpp:`BrakeCommandSink` (Ethernet/CAN), :cpp:`VehicleCommandAdapter`, and
  :cpp:`LinTelemetry`. Encoding the complete active demand in every 8-byte
  snapshot makes the control loop resilient to FlexRay buffer overwrites and
  transient bus losses.

.. _dg:sec:autoext:visualizers:

Automotive Canvas Visualizers (``src/inet/visualizer/canvas/automotive/``)
--------------------------------------------------------------------------

All three automotive canvas visualizers extend :cpp:`VisualizerBase` and obey
INET's strict **passive observer** rule — enabling or disabling a visualizer
never alters simulation events, RNG streams, or timings:

- :cpp:`AutomotiveBusCanvasVisualizer`: Subscribes to CAN, LIN, or FlexRay
  signals under :par:`moduleFilter`, rendering a compact live status panel and
  drawing an activity highlight around the latest transmitting node.
- :cpp:`AutomotiveEventChainCanvasVisualizer`: Correlates events across packet
  boundaries where OMNeT++ packet tree IDs reset (e.g., radio DENM → new CAN
  frame → ECU job → FlexRay slot / Ethernet copy). It links the radio DENM to
  the command via ``brakeCommandSerial`` details, matches downstream stages by
  ``(generationTimeMs, serial)``, and tracks ECU milestones by released job ID.
- :ned:`ItsPacketExchangeCanvasVisualizer`: Composes up to four independent
  :ned:`PacketExchangeCanvasVisualizer` instances (``cam``, ``denm``,
  ``mapem``, ``spatem``) with distinct ``panelIndex`` values and arc curvatures
  so frequent CAMs never evict rare DENM deliveries from the display history.

.. _dg:sec:autoext:python:

Python Signal and Schedule Tooling (``python/inet/automotive/``)
----------------------------------------------------------------

The companion Python package translates industry automotive description files
into INET configurations and verifies wire captures:

- ``dbc.py``: Parses CAN ``BO_`` / ``SG_`` definitions (Intel little-endian and
  Motorola big-endian bit layouts, signed/unsigned integers, linear
  ``factor``/``offset`` scaling) and emits exact ``signalLayout`` parameter
  structures for :ned:`CanSignalApp`.
- ``ldf.py``: Parses LIN Description Files (LDF) and packs physical signal
  values into LIN frames using LIN 2.2A's ``1``-filled unused-bit convention.
- ``fibex.py``: Resolves FIBEX ECU output ports, frame triggerings, base
  cycles, and repetitions against an INET cluster template XML, automatically
  computing compliant 11-bit FlexRay header CRCs.

.. admonition:: Architectural Invariant: Zero Edits to Core INET

   Across all four extension subsystems — LIN, SOME/IP, Gateways/ECUs/Vehicle
   adapters, and Canvas Visualizers — every integration uses INET's public
   extension points (:cpp:`ApplicationBase`, :cpp:`OperationalBase`,
   :cpp:`UdpSocket`, OMNeT++ signals, :cpp:`VisualizerBase`, and feature
   descriptors). Keeping automotive extensions strictly modular means any
   subset of features can be enabled or disabled independently via
   ``opp_featuretool`` without disturbing core Internet or wireless models.
