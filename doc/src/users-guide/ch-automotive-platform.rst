.. _ug:cha:automotive-platform:

In-Vehicle Gateways, ECU Scheduling, and Connected Vehicle Integration
======================================================================

Up to this point, we have studied each automotive communication protocol in
isolation: LIN for body clusters, CAN/FD/XL for priority control, FlexRay for
dual-channel x-by-wire determinism, 10BASE-T1S and TSN for Ethernet
connectivity, and SOME/IP for service-oriented middleware.

Yet an actual safety event inside a modern vehicle almost never stays on a
single bus! Follow what happens when a lead car slams on its brakes and
broadcasts a 5.9 GHz V2X warning:

1. The rear car's wireless **On-Board Unit (OBU)** receives the radio packet.
2. It translates that warning into a **CAN** brake command (``0x100``).
3. An **ECU processor** running a real-time operating system (RTOS) schedules
   the brake task — potentially competing with background body-electronics work
   arriving from **LIN** clusters!
4. A **Central Gateway** filters, queues, and forwards the payload onto a
   scheduled **FlexRay** slot (or a time-aware **TSN Ethernet** link) to reach
   the wheel brake actuator.
5. Finally, the actuator commands the vehicle's motion model (in **SUMO**) to
   decelerate.

This chapter introduces the four system-level building blocks that glue a
complete vehicle together in INET: **cross-bus gateways**, **real-time ECU
CPU scheduling**, **industry signal/schedule databases (DBC, LDF, FIBEX)**,
and **Qtenv automotive visualizers** — culminating in a concrete end-to-end
comparison of **Distributed**, **Domain**, and **Zonal** vehicle platforms.
For C++ internals, see :doc:`/developers-guide/ch-automotive-extensions`.

.. _ug:sec:platform:gateway:

Cross-Bus Automotive Gateways
-----------------------------

Why Gateways Are Not Transparent Wires
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

A central or zonal gateway connects fundamentally different worlds — for
instance, an event-driven 500 kbit/s **CAN** bus, a cyclic 10 Mbit/s
**FlexRay** cluster, and a switched 100 Mbit/s **Ethernet / TSN** backbone.
Translating frames across those domains introduces three real-world effects
that every automotive systems engineer must model:

1. **Semantic mismatch (Queueing vs. Latest-Value State)**: On Ethernet, each
   incoming CAN frame produces a distinct outgoing packet that queues behind
   earlier packets (and may wait for a time-aware IEEE 802.1Qbv gate window).
   On FlexRay, however, the gateway writes into a fixed static transmit buffer
   that holds **only the latest value**: if two CAN updates arrive before the
   FlexRay slot opens, the second overwrites the first; conversely, if a CAN
   outage stops new updates, the FlexRay buffer keeps repeating its last value
   every cycle unless explicitly invalidated!
2. **Ingress queueing, service time, and buffer overflow**: Real gateway CPUs
   have finite routing throughput and bounded RAM. When bursts arrive faster
   than the gateway's per-frame processing time, frames incur queueing delay
   or get dropped when the buffer hits capacity.
3. **Padding and framing differences**: An 8-byte Classical CAN payload
   forwarded into a static 16-byte FlexRay slot is padded to 16 bytes; the same
   8 bytes forwarded inside an Ethernet II frame are padded to Ethernet's
   minimum 46-byte payload (64-byte minimum wire frame).

INET's :ned:`CanGateway` Module
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Enabled by the ``AutomotiveGateway`` feature, :ned:`CanGateway` (extending
:ned:`FlexRayDemoApp`) routes 8-byte base-format Classical CAN frames to
FlexRay static buffers, Ethernet (EtherType ``0x88B5``), or both
simultaneously, with configurable XML routing tables, serial FIFO processing
time, bounded capacity, and outage fault injection:

.. code-block:: xml

   <routes>
     <route canId="0x100" slot="3" channels="AB" ethernet="true"/>
     <route canId="0x200" ethernet="true"/>
   </routes>

Key parameters on :ned:`CanGateway`:

- :par:`routes`: XML routing table mapping each CAN ID to a FlexRay ``slot``,
  ``channels`` (``"A"``, ``"B"``, or ``"AB"``), and/or ``ethernet="true"``.
- :par:`processingTime` and :par:`capacity`: Models serial gateway CPU service
  time per admitted frame and finite queue + service capacity (``-1`` for
  unlimited).
- :par:`outageStart` and :par:`outageEnd`: Drops new CAN arrivals during the
  half-open interval ``[outageStart, outageEnd)`` to study transient gateway
  interruptions without shutting down the attached buses.

Pair :ned:`CanGateway` with :ned:`GatewayPayloadVerifier` (which checks the
useful 8 data bytes inside padded Ethernet frames) and
:ned:`SignalFlexRayReceiver` on peer FlexRay nodes. Signals
``gatewayForwarded``, ``gatewayRejected``, ``gatewayOutageDropped``,
``gatewayOverflowDropped``, ``gatewayIngressDelay``, and
``gatewayResidenceTime`` provide complete latency and loss accounting.

.. _ug:sec:platform:ecu:

Real-Time ECU Scheduling Theory and Modeling
--------------------------------------------

Why Network Latency Is Only Half the Story
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Communication engineers often focus exclusively on wire bitrates and bus
arbitration, forgetting that every frame must be *processed* by an embedded
microcontroller running a fixed-priority real-time operating system (such as
OSEK/VDX or AUTOSAR OS). In real-time scheduling theory (Liu & Layland), each
ECU task :math:`i` is characterized by four parameters: its **Worst-Case
Execution Time (WCET, :math:`C_i`)**, its **Period or Minimum Inter-Arrival
Time (:math:`T_i`)**, its **Relative Deadline (:math:`D_i`)**, and its
**Fixed Priority**.

A classic pitfall for newcomers is judging CPU safety by **average CPU
utilization** (:math:`U = \sum_i C_i / T_i`) alone! Even at moderate CPU
utilization, the **scheduling policy** dramatically decides whether deadlines
are met when a **high-priority urgent brake event** collides with
**lower-priority periodic or LIN body-electronics tasks**:

- **Fixed-priority Preemptive scheduling**: As soon as a higher-priority job
  arrives, the CPU immediately suspends the lower-priority job, saves its
  remaining execution demand, runs the urgent job to completion, and then
  resumes the suspended job.
- **Fixed-priority Non-Preemptive scheduling**: Once a lower-priority task
  holds the CPU, even a life-critical brake command must sit in the ready queue
  until the running task finishes — incurring **non-preemptive priority
  blocking** up to the longest lower-priority task's WCET.

.. figure:: figures/automotive_gateway_ecu_platform.png
   :align: center
   :width: 100%

   Top (A): End-to-end emergency brake warning chain across V2X radio, CAN,
   ECU CPU, Central Gateway, FlexRay/Ethernet, and SUMO motion. Bottom (B):
   Fixed-priority :ned:`AutomotiveEcu` Gantt comparison showing how the exact
   same 8 ms CPU load meets the 4 ms brake deadline under preemption but misses
   it under non-preemptive execution.

Look closely at Panel B above: a 6 ms periodic background job starts at
``t = 0 ms`` (due at 7 ms), and a 2 ms urgent foreground brake job arrives at
``t = 2 ms`` (due at 4 ms, followed by 0.5 ms FIFO output service):

- With **preemption enabled**, the brake job interrupts the background task at
  ``t = 2 ms``, finishes CPU execution right on time at **4.0 ms**, and leaves
  the ECU at **4.5 ms**. (Only the lower-priority periodic task misses its 7 ms
  deadline, finishing at 8.0 ms.)
- With **preemption disabled**, the brake job waits helplessly until
  ``t = 6 ms``, **misses its 4 ms safety deadline**, and departs only at
  **8.5 ms** — nearly doubling end-to-end processing latency under the *exact
  same* CPU utilization!

Modeling an ECU with :ned:`AutomotiveEcu`
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

:ned:`AutomotiveEcu` (under ``inet.applications.automotive.gateway``) models a
single-core fixed-priority ECU processor with full node lifecycle support
(``Shutdown`` and ``Crash`` cleanly abort in-flight jobs).
Foreground packets enter on :gate:`in` and exit on :gate:`out` with all INET
tags intact, while background jobs — triggered periodically (:par:`period`), by
packets on :gate:`backgroundIn`, or automatically by ``linFrame`` signals from
a LIN cluster (:par:`backgroundSignalSourceModule`) — consume CPU cycles
without emitting foreground packets:

.. code-block:: ini

   *.gateway.ecu.executionTime = 2ms
   *.gateway.ecu.deadline = 4ms
   *.gateway.ecu.priority = 0        # smaller number = higher priority
   *.gateway.ecu.preemptive = true
   *.gateway.ecu.outputTime = 0.5ms
   *.gateway.ecu.capacity = 16
   *.gateway.ecu.outputCapacity = 16

   # Background periodic or LIN-driven body workload
   *.gateway.ecu.backgroundExecutionTime = 6ms
   *.gateway.ecu.backgroundDeadline = 7ms
   *.gateway.ecu.backgroundPriority = 1
   *.gateway.ecu.period = 10ms

Key observability signals include ``ecuBusy`` (CPU utilization),
``ecuReleased``, ``ecuPreempted``, ``ecuCompleted``, ``ecuSent``,
``ecuDeadlineMissed`` (recorded at the due time while work continues),
``ecuDropped`` (input or output buffer overflow), ``ecuAborted``,
``ecuResponseTime`` (release to CPU completion), and ``ecuLatency`` (release to
output departure).

.. _ug:sec:platform:databases:

Signal Databases and Industry Tooling (DBC, LDF, FIBEX)
-------------------------------------------------------

In production vehicles, engineers rarely hand-code raw hex payloads. Instead,
entire vehicle networks are described in standardized machine-readable
databases that map human-meaningful **physical signals** (like ``VehicleSpeed``
in km/h or ``CoolantTemp`` in °C) into packed raw bitfields inside wire frames:

.. math::

   \text{physical\_value} = \text{raw\_integer} \times \text{factor} + \text{offset}

Notice two crucial low-level details when packing signals onto wires:

- **Endianness (Bit Ordering)**: Automotive databases mix **Intel
  (little-endian)** and **Motorola (big-endian)** bit numbering across
  multi-byte signals. For example, a 12-bit ``VehicleSpeed = 54.0 km/h`` with
  ``factor = 0.05`` encodes to raw integer ``1080 = 0x0438`` — which lands in
  Bytes 0–1 as ``[0x38, 0x04]`` in Intel order, but ``[0x04, 0x38]`` in
  Motorola order! Swapping endianness is one of the most notorious real-world
  automotive integration bugs, turning a gentle speed into a nonsensical spike.
- **Unused bit padding**: CAN frames conventionally pad unused bits with ``0``,
  whereas LIN 2.2A fills unused bits in a frame with ``1`` (the recessive wire
  state).

.. figure:: figures/automotive_signal_packing_and_gateway.png
   :align: center
   :width: 100%

   Top (A): Physical-to-raw signal packing comparing Intel little-endian vs.
   Motorola big-endian byte layouts and CAN vs. LIN unused-bit fill rules.
   Bottom (B): Cross-bus :ned:`CanGateway` semantic mismatch between Ethernet
   FIFO packet queueing and FlexRay latest-value static buffer overwriting.

INET includes three lightweight Python codecs under ``python/inet/automotive/``
that bridge industry database files directly into INET simulations:

.. list-table:: Industry database helpers in ``python/inet/automotive/``
   :header-rows: 1
   :widths: 18 16 26 40

   * - Format
     - Bus Target
     - Helper Module
     - What It Translates for INET
   * - **DBC**
     - CAN / CAN FD
     - ``inet.automotive.dbc``
     - Parses ``BO_`` / ``SG_`` messages (signed/unsigned, Intel/Motorola, linear scale/offset), encodes/decodes SocketCAN payloads, and generates :ned:`CanSignalApp` layouts.
   * - **LDF**
     - LIN 2.2A
     - ``inet.automotive.ldf``
     - Parses LIN Description File signals and frames, packing physical samples with LIN's ``1``-bit unused-bit fill convention for :ned:`LinNode` / :ned:`LinBus`.
   * - **FIBEX**
     - FlexRay
     - ``inet.automotive.fibex``
     - Translates FIBEX output ports, frame triggerings, base cycles, cycle repetitions, and 11-bit header CRCs into :ned:`FlexRayClusterConfiguration` XML schedules.

With :ned:`CanSignalApp`, you can feed time-varying physical dictionaries
directly into ``omnetpp.ini`` (``signalLayout`` + ``signalUpdates``) and record
decoded physical quantities automatically on receivers via
``signalReceived<FieldName>`` vectors!

.. _ug:sec:platform:comparison:

Comparing Distributed, Domain, and Zonal Vehicle Platforms End-to-End
---------------------------------------------------------------------

Armed with every in-vehicle bus, gateway, ECU scheduler, ITS-G5 V2X stack, and
SUMO traffic coupling, INET allows you to run **controlled apples-to-apples
experiments** comparing all three major vehicle E/E architectures against the
*exact same* driving incident:

- **Distributed layout**: The rear car's radio hands the warning over CAN
  directly to a local brake ECU (:ned:`BrakeCanApp` → :ned:`CanBus` →
  :ned:`AutomotiveEcu` → :ned:`BrakeCommandSink` → SUMO).
- **Domain layout**: The CAN command passes through a domain ECU and
  :ned:`CanGateway` onto a cyclic 5 ms **FlexRay** slot 3 (plus a parallel
  Ethernet diagnostic mirror) before reaching :ned:`BrakeActuator`.
- **Zonal layout**: A front-left zonal gateway forwards the CAN command over a
  100 Mbit/s Ethernet uplink to a **Central Vehicle Computer** (which also
  receives competing rear-zone **LIN** body telemetry via :ned:`LinTelemetry`
  and :ned:`VehicleCommandAdapter`), and dispatches the brake command through a
  time-aware **IEEE 802.1Qbv** Ethernet gate (optionally replicated on a
  redundant second link) to the front-right brake zone.

To survive dropped packets, overlapping hazards, and FlexRay latest-value
overwrites without losing state transitions, INET's multi-event brake protocol
encodes **numbered 8-byte state snapshots** (``serial``, ``generationTimeMs``,
``remainingValidityMs``, and ``deceleration``/withdrawal flag) so that any
receiving actuator knows the exact current braking demand even if an earlier
slot was missed or overwritten.

.. admonition:: Key Systems Insight: Milliseconds vs. Traffic Step Boundaries

   In a matched three-car highway braking scenario (100 ms SUMO traffic step),
   an emergency warning sent at **810 ms** reached the brake actuator in:

   - **1.484 ms** (Distributed)
   - **1.507 ms** (Zonal with 0.5 ms time-aware Ethernet gate)
   - **2.146 ms** (Domain over a 5 ms FlexRay cycle)

   All three layouts arrived well before the **900 ms** SUMO step, so all three
   showed their first deceleration at **1.000 s**. Yet shifting the exact same
   incident just 88 ms later to **898 ms** revealed a dramatic threshold: the
   Distributed (899.5 ms) and Zonal (899.5 ms) layouts still caught the 900 ms
   step (braking at **1.000 s**), whereas the Domain layout's cyclic 5 ms
   FlexRay Slot 3 happened to fall **4.146 ms** after the incident at
   **902.1 ms** (2 ms more slot-phase waiting than at 810 ms!) — missing the
   900 ms boundary and delaying observed braking by a full **100 ms** to
   **1.100 s**! (See :doc:`ch-sumo` for the full step-boundary quantization
   diagram.)

.. _ug:sec:platform:visualizers:

Automotive Visualization in Qtenv
---------------------------------

Debugging multi-bus and V2X interactions solely from text logs can be tedious.
INET provides four specialized canvas visualizers designed specifically for
automotive simulations (all configurable inside
:ned:`IntegratedCanvasVisualizer` or :ned:`IntegratedMultiCanvasVisualizer`):

1. :ned:`AutomotiveBusCanvasVisualizer`: Draws a live compact status panel for
   ``busType = "CAN"``, ``"LIN"``, or ``"FlexRay"`` — highlighting the most
   recent event category in orange and drawing an outline around the latest
   transmitting ECU or LIN header source directly on the 2D network canvas.
2. :ned:`AutomotiveEventChainCanvasVisualizer`: Traces a single emergency brake
   command across packet boundaries — linking the originating ITS-G5 DENM
   packet tree to the numbered 8-byte CAN command, ECU job release/completion,
   gateway disposition, FlexRay actuator acceptance, parallel Ethernet monitor
   verification, and SUMO vehicle speed!
3. :ned:`ItsPacketExchangeCanvasVisualizer`: Preset compound visualizer drawing
   color-coded curved delivery arcs and live counters for **CAM** (teal),
   **DENM** (orange), and optionally **MAPEM** (blue) and **SPATEM** (purple),
   maintaining separate histories so frequent 10 Hz CAMs never hide a rare
   safety-critical DENM.
4. :ned:`PacketExchangeCanvasVisualizer`: Generic application-level exchange
   visualizer usable for SOME/IP UDP discovery/RPC exchanges or any custom
   ``startSignal`` / ``endSignal`` pair carrying an INET ``Packet``.

.. code-block:: ini

   # Enable live CAN bus status panel on IntegratedCanvasVisualizer
   *.visualizer.automotiveBusVisualizer.typename = "AutomotiveBusCanvasVisualizer"
   *.visualizer.automotiveBusVisualizer.displayBus = true
   *.visualizer.automotiveBusVisualizer.busType = "CAN"

   # Enable ITS-G5 Facilities arcs (CAM, DENM, plus intersection MAPEM/SPATEM)
   *.visualizer.packetExchangeVisualizer.typename = "ItsPacketExchangeCanvasVisualizer"
   *.visualizer.packetExchangeVisualizer.displayExchanges = true
   *.visualizer.packetExchangeVisualizer.displayIntersectionMessages = true
   *.visualizer.packetExchangeVisualizer.displayDelays = true

.. _ug:sec:platform:next:

Where to Go Next
----------------

.. admonition:: Chapter Check — Make Sure You Can Explain

   1. Why does bridging an event-driven CAN burst to a cyclic FlexRay static
      slot lose intermediate updates (while repeating the last value during a
      CAN outage), whereas bridging the same burst to Ethernet preserves every
      packet?
   2. Why can two ECU schedules with the **exact same 8 ms CPU utilization**
      produce opposite safety outcomes (meeting vs. missing a 4 ms brake
      deadline) depending solely on **preemption**?
   3. Why do Intel vs. Motorola bit ordering and CAN ``0``-fill vs. LIN
      ``1``-fill matter when packing physical signals via DBC/LDF databases?

We have now mastered the entire network *inside* the vehicle — from a 19.2 kbps
door wire to a central zonal computer. Next, we step *outside* the vehicle's
metal shell to explore **Vehicular (V2X) Wireless Communications**: how cars
talk to each other and to traffic lights at highway speeds over 5.9 GHz radio
in :doc:`ch-its-g5`, and how those packets couple bidirectionally with live
microscopic road traffic in :doc:`ch-sumo`.
