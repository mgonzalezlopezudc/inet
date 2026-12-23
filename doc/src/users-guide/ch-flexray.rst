.. _ug:cha:flexray:

FlexRay
=======

In the previous chapter we saw why CAN's event-driven arbitration is so
successful for general powertrain and body control — and where it hits a wall
for **x-by-wire** safety systems (brake-by-wire, steer-by-wire, active chassis
damping). When mechanical linkages between the steering wheel and the front
axle are replaced by wires, an automotive architect needs four guarantees that
Classical CAN cannot offer simultaneously:

1. **Strict microsecond determinism**: Control messages must arrive on an exact
   pre-planned time grid with near-zero jitter, completely unaffected by
   sporadic traffic bursts elsewhere in the car.
2. **High bandwidth**: **10 Mbit/s** per channel (20× faster than a 500 kbit/s
   CAN bus), with up to two independent channels (**Channel A** and
   **Channel B**).
3. **Fault tolerance with no single point of failure**: A broken cable, a
   short-circuited ECU branch, or a drifting quartz crystal must never take
   down the cluster.
4. **A shared global timebase**: Every ECU in the cluster must agree on the
   exact current time within a few microseconds — *without* relying on a single
   master clock whose failure would paralyze the network.

The **FlexRay Consortium v3.0.1** protocol was purpose-built to satisfy all
four requirements. This chapter teaches the core concepts behind FlexRay —
hybrid TDMA/FTDMA cycles, dual-channel active stars, distributed
**Fault-Tolerant Midpoint (FTM)** clock synchronization, and Time-Triggered
Distributed (TT-D) startup — and shows how to configure and analyze FlexRay
clusters in INET. For C++ internals, the 17-state POC state machine, and
extension APIs, see :doc:`/developers-guide/ch-flexray`.

.. _ug:sec:flexray:theory:

Theoretical Foundations of FlexRay
----------------------------------

Hybrid Medium Access: Static TDMA + Dynamic FTDMA
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Pure **Time-Division Multiple Access (TDMA)** gives every ECU fixed recurring
time slots — ideal for periodic brake and steering loops, but wasteful for
occasional diagnostic or event messages that sit idle 99% of the time. Pure
event-triggered access (like CAN) is bandwidth-efficient, but cannot bound
jitter cleanly under heavy load.

FlexRay achieves the best of both worlds by dividing every repeating
**communication cycle** (numbered ``cycleCount = 0 .. gCycleCountMax``,
typically 1–10 ms long, with ``gCycleCountMax = 63``) into four sequential
segments:

.. figure:: figures/flexray_cycle_timing.png
   :align: center
   :width: 100%

   Structure of a FlexRay communication cycle across dual Channels A and B:
   synchronized fixed-length Static TDMA slots, independently advancing Dynamic
   FTDMA minislots, Symbol Window, and Network Idle Time (NIT).

1. **Static Segment (TDMA)**: Contains ``gNumberOfStaticSlots`` slots of equal,
   fixed duration (``gdStaticSlot``) and identical payload size
   (``gPayloadLengthStatic`` 16-bit words). Every slot begins at an exact
   cluster-wide **action point** aligned across both Channel A and Channel B.
   Because no two nodes ever own the same ``(channel, slotId, cycle)`` tuple,
   **collisions are structurally impossible**. If an owner has no fresh host
   data when its static slot arrives, it can either stay silent or transmit a
   *null frame* (carrying ``null = 0`` in the wire header, while still carrying
   vital ``sync`` and ``startup`` flags if that slot is a node's key slot).
2. **Dynamic Segment (FTDMA — Flexible TDMA / Minislotting)**: Divided into
   ``gNumberOfMinislots`` very short ticks called **minislots**
   (``gdMinislot``). Dynamic slot IDs advance in priority order (lower ID =
   higher priority). If the owner of the current dynamic slot has nothing to
   send, the slot consumes **only one tiny minislot** and everyone immediately
   moves on to the next slot ID! If the owner *does* transmit, the slot expands
   to fit its variable-length frame (up to 254 bytes) plus a dynamic trailing
   idle phase. Crucially, **Channel A and Channel B track dynamic slot counters
   independently**: as shown in the figure above, when Channel A sends a long
   frame in Slot 65, Channel B's Slot 65 stays empty (1 minislot) and Channel B
   immediately serves Slot 66 much earlier than Channel A.
3. **Symbol Window (SW)**: An optional window (``gdSymbolWindow``) reserved
   for low-level physical symbols such as the Media Access Test Symbol (MTS).
4. **Network Idle Time (NIT)**: A mandatory quiet interval (``gdNIT``) at the
   end of each cycle where every controller computes its clock-synchronization
   correction and applies **offset correction** on odd-numbered cycles so that
   all ECUs enter Cycle ``N + 1`` together.

Notice also **cycle multiplexing**: an ECU that only needs to transmit every
4th cycle can be assigned ``cycleRepetition = 4, cycleOffset = 1`` (cycles 1,
5, 9, …), allowing four different ECUs to share the exact same static slot ID
across consecutive cycles (offsets ``0, 1, 2, 3``) without ever colliding!

Wire Framing Without Stuffing Jitter: 10-Bit Byte Start Sequences (BSS)
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Remember how Classical CAN and CAN FD suffered ~20% payload-dependent frame
length jitter from dynamic bit-stuffing? FlexRay avoids that completely by
framing every wire byte inside a **fixed 10-bit Byte Start Sequence (BSS)**
(``HIGH`` + ``LOW`` followed by 8 data bits), bracketed by a Transmission Start
Sequence (**TSS**), Frame Start Sequence (**FSS**), and Frame End Sequence
(**FES**). Because every byte takes *exactly* 10 bit-times (1.0 µs at 10 Mbit/s)
regardless of whether the payload is all ``0x00`` or ``0xAA``, static slot
durations are **100% independent of payload content**.

Every FlexRay frame carries a **5-byte header** (indicator bits including
``sync``, ``startup``, and **null frame**, an 11-bit Frame ID, 7-bit payload
length in 16-bit words, an **11-bit Header CRC**, and 6-bit Cycle Count),
followed by **0–254 bytes** of even-length payload and a **24-bit per-channel
Frame CRC** (Channels A and B use distinct CRC initialization vectors so a
miswired cross-channel plug is caught immediately!). Watch out for one classic
FlexRay header convention: the **null frame indicator bit is inverted** —
``0`` denotes a *null frame* (no fresh host data), while ``1`` denotes valid
application data.

Dual Channels, Passive Buses, and Active Stars
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

FlexRay supports up to two 10 Mbit/s channels (**Channel A** and
**Channel B**). Architects can use them in two complementary ways:

- **Redundancy (ASIL-D safety)**: Transmit the exact same safety-critical
  steering or brake frame simultaneously on Channel A and Channel B. If a cable
  is severed or a star branch is isolated, the surviving channel delivers the
  frame in the exact same cycle with zero extra delay.
- **Aggregate capacity**: Send independent non-redundant traffic on Channel A
  and Channel B to double effective cluster bandwidth toward 20 Mbit/s.

Physically, each channel can be wired either as a **passive bus** (nodes tap
onto a shared trunk cable via passive junctions) or as an **active star**
(dedicated point-to-point branches meeting at an active star coupler):

.. figure:: figures/flexray_topologies.png
   :align: center
   :width: 100%

   Passive bus topology (A) vs. fault-tolerant Dual-Channel Active Star
   topology (B), showing how isolating a faulty Channel A branch leaves
   safety-critical braking uninterrupted via Channel B.

Why do real safety-critical vehicles strongly prefer **active stars** over
passive buses? First, active regeneration allows longer cables at 10 Mbit/s
without signal reflections. Second, an active star enforces **fault
containment**: if one branch short-circuits or a failing ECU transmits
continuously outside its assigned slot, the star isolates that single branch
while all remaining ECUs keep communicating normally.

Distributed Clock Synchronization (Macroticks, Microticks, and FTM)
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Every ECU carries its own local quartz crystal oscillator. Even a good
automotive crystal drifts by up to **±1,500 ppm** (0.15%). Over just a 5 ms
cycle, two ECUs drifting in opposite directions diverge by
:math:`3{,}000 \times 10^{-6} \times 5\text{ ms} = 15\text{ }\mu\text{s}` —
enough to slide right out of a static slot and smash into a neighbor's frame!

FlexRay keeps every ECU's clock locked to a common global time grid using a
two-tier time hierarchy:

- **Microtick (µT)**: Derived directly from the node's own hardware oscillator
  (nominally **25 ns**, so 4 µT = 100 ns = 1 bit at 10 Mbit/s). Different ECUs
  have slightly different true microtick durations due to crystal drift.
- **Macrotick (MT)**: The cluster-wide logical tick (typically 1 µs, ~40 µT)
  on which all static slots, minislots, and cycle boundaries are scheduled.
  By slightly adding or removing microticks inside macroticks, each node
  steers its logical macrotick grid to match the rest of the cluster.

How does a cluster stay synchronized **without a single master clock**?
Designated **sync nodes** transmit frames with the ``sync`` header flag set
inside their assigned static key slots. Every node measures the arrival
deviation (actual minus expected microticks) of every received sync frame
across an even/odd **double-cycle pair**, sorts those measurements, and runs
the **Fault-Tolerant Midpoint (FTM)** algorithm:

.. figure:: figures/flexray_clock_sync_ftm.png
   :align: center
   :width: 100%

   Step-by-step Fault-Tolerant Midpoint (FTM) distributed clock
   synchronization: sorting sync deviations, discarding the :math:`k` most
   extreme outliers on each end, computing the midpoint, and applying phase
   (offset) and frequency (rate) corrections.

.. admonition:: Worked FTM Example: Resisting a Faulty Clock

   Suppose four sync nodes yield measured arrival deviations of
   :math:`[-12,\; -2,\; +4,\; +18]\text{ }\mu\text{T}` (where ECU 4 has a
   severe +18 µT timing fault). FlexRay v3.0.1 sets the discard count to
   :math:`k = 0` for 1–2 sync values, :math:`k = 1` for 3–7 values, and
   :math:`k = 2` for 8 or more values. With four nodes (:math:`k = 1`), FTM
   discards the single lowest (``−12``) and single highest (``+18``) readings.
   The midpoint of the surviving extremes is:

   .. math::

      \text{FTM} = \left\lfloor \frac{-2 + 4}{2} \right\rfloor = +1\text{ }\mu\text{T}

   Notice that ECU 4's extreme fault (+18 µT — or even +500 µT!) had **zero
   influence** on the computed correction! FlexRay applies two distinct
   corrections from these FTM values:

   - **Offset (phase) correction**: Computed from FTM over odd-cycle sync
     deviations (taking the smaller of Channel A and Channel B when both
     channels receive a sync node) and applied during the odd-cycle NIT
     starting at ``pOffsetCorrectionStart`` so all ECUs launch Cycle ``N + 1``
     together.
   - **Rate (frequency) correction**: Computed once per even/odd double-cycle
     pair from FTM over each sync node's drift
     (:math:`\text{dev}_{\text{odd}} - \text{dev}_{\text{even}}`, averaged
     across channels), damped, and distributed smoothly across all macroticks
     of the next double cycle via Bresenham accumulation so every slot stays
     crisp.

Time-Triggered Distributed (TT-D) Wakeup and Startup
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Because FlexRay has no master, bringing a sleeping cluster online requires a
coordinated two-phase handshake:

1. **Wakeup**: Sleeping PHYs and active stars monitor the wire for a valid
   wakeup pattern (``pWakeupPattern`` low pulses). When an ECU wants to wake
   the cluster, it listens for an idle channel, drives the wakeup pattern, and
   enters ``READY`` while remote peers wake up and notify their host CPUs.
2. **TT-D Coldstart & Integration**: Why does FlexRay forbid a single ECU from
   starting the cluster alone? If one coldstarter's quartz crystal were badly
   damaged, letting it start solo would force the entire vehicle onto a corrupt
   timebase. FlexRay therefore requires **at least two designated coldstart
   nodes** (holding key slots with ``sync`` + ``startup`` flags). After
   listening for an idle bus, the first coldstart leader transmits a
   **Collision Avoidance Symbol (CAS)** and launches Cycle 0. A second
   coldstart node hears the leader's startup frames, locks its macrotick grid,
   and transmits its own startup frames during Cycles 2–3 so both nodes verify
   mutual consistency. Only then do ordinary non-coldstart (**integrating**)
   ECUs observe two consecutive consistent even/odd startup pairs, lock onto
   the schedule, and enter ``NORMAL_ACTIVE``:

.. figure:: figures/flexray_ttd_startup.png
   :align: center
   :width: 100%

   Time-Triggered Distributed (TT-D) wakeup, dual-coldstart confirmation, and
   integrator entry timeline showing why at least two agreeing coldstarters are
   required before the cluster enters ``NORMAL_ACTIVE``.

.. _ug:sec:flexray:overview:

FlexRay Modeling in INET
------------------------

INET's FlexRay model implements the FlexRay Consortium v3.0.1 digital protocol
profile at 10 Mbit/s with full TT-D startup, dual-channel operation, FTM clock
synchronization, passive bus and active star topologies, and fault injection.
It is enabled by the ``FlexRay`` feature (with ``FlexRayExamples`` and
``FlexRayShowcases`` enabled by default). Key modules include:

- :ned:`FlexRayNode`: a FlexRay ECU combining an :ned:`OscillatorBasedClock`
  (25 ns nominal microtick), an optional host application implementing
  :ned:`IFlexRayHost`, and a :ned:`FlexRayInterface`.
- :ned:`FlexRayInterface`: contains one :ned:`FlexRayController` and up to two
  channel-level :ned:`FlexRayPhy` modules (:gate:`channelA` and
  :gate:`channelB`).
- :ned:`FlexRayClusterConfiguration`: parses and validates the shared XML
  cluster schedule and per-node transmit buffer assignments at initialization.
- :ned:`FlexRayWire`: 10 Mbit/s wired channel supplying propagation delay.
- :ned:`WireJunction` and :ned:`FlexRayActiveStar`: physical interconnects for
  passive bus taps and active star couplers, respectively.
- :ned:`FlexRayFaultLink`: scriptable 2-port link fault injector for omission
  and single-bit frame corruption experiments.
- :ned:`FlexRayDemoApp` and :ned:`FlexRayEventRecorder`: configurable host
  traffic generator/sink and structured TSV/JSON event recorder.

.. _ug:sec:flexray:cycle:
.. _ug:sec:flexray:topologies:

Building Passive Bus and Active Star Clusters in NED
----------------------------------------------------

A single :ned:`FlexRayController` drives both channels when :par:`hasChannelA`
and :par:`hasChannelB` are enabled. Nodes may attach to Channel A only,
Channel B only, or both channels for redundancy.

For an **active star** cluster, wire node branches directly into
:ned:`FlexRayActiveStar`. :ned:`FlexRayActiveStar` routes the first ingress
branch arriving within its :par:`setupWindow` (default ``500ns``) to all other
enabled branches after :par:`forwardingDelay` (default ``100ns``). It can start
asleep (:par:`initiallyAsleep = true`), waking up after
:par:`wakeupReactionTime` upon receiving a valid wakeup pattern, and supports
runtime branch enable/disable via :ned:`ScenarioManager`
``<set-branch-state>`` commands:

.. code-block:: ned

   network SimpleFlexRayCluster
   {
       submodules:
           clusterConfig: FlexRayClusterConfiguration;
           starA: FlexRayActiveStar;
           node1: FlexRayNode {
               hasChannelA = true;
               hasChannelB = false;
               @display("p=120,100;i=automotive/realistic/ecu");
           }
           node2: FlexRayNode {
               hasChannelA = true;
               hasChannelB = false;
               @display("p=340,100;i=automotive/realistic/ecu");
           }
       connections:
           node1.channelA <--> FlexRayWire { delay = 25ns; } <--> starA.branch++;
           node2.channelA <--> FlexRayWire { delay = 25ns; } <--> starA.branch++;
   }

For a **passive bus**, chain :ned:`WireJunction` taps with :ned:`FlexRayWire`
segments instead of using :ned:`FlexRayActiveStar`.

.. _ug:sec:flexray:schedule:

Cluster XML Schedule Configuration and FIBEX Import
---------------------------------------------------

All nodes in a cluster reference a shared :ned:`FlexRayClusterConfiguration`
module whose :par:`schedule` XML parameter defines:

- **Cluster globals**: ``gMacroPerCycle``, ``gNumberOfStaticSlots``,
  ``gdStaticSlot``, ``gNumberOfMinislots``, ``gdMinislot``, ``gdNIT``,
  ``gPayloadLengthStatic``, ``gCycleCountMax``, and sync/wakeup bounds.
- **Per-node parameters**: ``pKeySlotID`` (for sync/coldstart nodes),
  ``pLatestTx``, ``pMacroInitialOffset``, ``pMicroInitialOffset``,
  ``pOffsetCorrectionStart``, ``pOffsetCorrectionOut``, and
  ``pRateCorrectionOut``.
- **Transmit buffers**: ``<transmit>`` entries specifying ``slotId``,
  ``channel`` (``A``, ``B``, or ``AB``), ``cycleRepetition`` (powers of 2 or
  standard divisors up to 64), ``cycleOffset``, ``mode`` (``continuous`` or
  ``singleShot``), ``payloadWords``, and ``headerCrc``.

:ned:`FlexRayClusterConfiguration` validates the entire schedule during
initialization, immediately rejecting overlapping ``(channel, slotId, cycle)``
ownership, duplicate key-slot owners, or static frames that exceed the slot
duration.

If your cluster schedule already lives in an industry **FIBEX** XML file,
INET's Python helper ``python/inet/automotive/fibex.py`` automatically resolves
ECU output ports, frame triggerings, base cycles, repetitions, and header CRCs
into an INET cluster XML file (see :doc:`ch-automotive-platform`).

.. _ug:sec:flexray:wakeup-startup-sync:

Observing Wakeup, Startup, and Clock Synchronization
----------------------------------------------------

Each :ned:`FlexRayNode` runs on its own :ned:`OscillatorBasedClock` backed by a
:ned:`ConstantDriftOscillator` (25 ns nominal microtick). You can inject
realistic quartz drift directly in ``omnetpp.ini`` (for example,
``*.node2.clock.oscillator.driftRate = 1000ppm``) and watch FTM keep the node
locked in ``NORMAL_ACTIVE``. Excessive missing or out-of-range sync
corrections degrade the controller to ``NORMAL_PASSIVE`` (ceasing transmission
while continuing to listen) or ``HALT``.

.. figure:: figures/flexray_qtenv_startup_controller.png
   :align: center
   :width: 90%

   Qtenv capture of a passive-bus FlexRay cluster inspecting a node's live POC
   state (``NORMAL_ACTIVE``), cycle counter, and applied rate correction
   microticks after late integration.

.. _ug:sec:flexray:traffic-faults:

Host Traffic, Fault Injection, and Inspection
---------------------------------------------

:ned:`FlexRayDemoApp` supports both XML stream definitions (:par:`traffic` and
:par:`reception` with ``independent`` or ``latestValue`` dual-channel
deduplication) and concise static/dynamic slot parameters:

.. code-block:: ini

   *.clusterConfig.schedule = xmldoc("cluster.xml")
   *.node1.host.typename = "FlexRayDemoApp"
   *.node1.host.coldstarter = true
   *.node1.host.runAt = 1ms
   *.node1.host.staticSlot = 3
   *.node1.host.staticWriteInterval = 5ms

   # Inject +1000 ppm crystal oscillator drift on node2
   *.node2.clock.oscillator.driftRate = 1000ppm

To test dependability and error handling, insert :ned:`FlexRayFaultLink` on a
wire segment and schedule ``<set-link-state>`` (omission) or
``<corrupt-next-frame>`` (single-bit flip) events from :ned:`ScenarioManager`.

In Qtenv, frames traveling on :ned:`FlexRayWire` can be inspected directly to
view decoded :msg:`FlexRayHeader` fields (slot ID, cycle count, sync/startup/null
flags, payload length, header CRC) alongside controller state watches. Attach
:ned:`AutomotiveBusCanvasVisualizer` with ``busType = "FlexRay"`` to overlay
live slot/cycle activity on the canvas, or enable :ned:`FlexRayEventRecorder`
to export structured application, buffer, and wire TSV traces alongside a JSON
manifest.

.. figure:: figures/flexray_qtenv_mixed_slot87.png
   :align: center
   :width: 90%

   Qtenv capture of a mixed-channel FlexRay cluster showing a dynamic slot 87
   frame on Channel B alongside its decoded :msg:`FlexRayHeader` inspector.

.. _ug:sec:flexray:next:

Where to Go Next
----------------

.. admonition:: Chapter Check — Make Sure You Can Explain

   1. How does FlexRay's hybrid **Static TDMA + Dynamic FTDMA** cycle combine
      zero-jitter periodic control with bandwidth-efficient sporadic traffic —
      and why do Channel A and Channel B track dynamic slot IDs independently?
   2. Why does FlexRay's **10-bit Byte Start Sequence (BSS)** prevent the
      payload-dependent stuffing jitter seen in Classical CAN?
   3. Why does the **Fault-Tolerant Midpoint (FTM)** algorithm discard the
      :math:`k` smallest and :math:`k` largest sync offsets instead of taking a
      simple arithmetic average?
   4. Why does **TT-D startup** require at least *two* agreeing coldstart nodes
      before integrating ECUs join ``NORMAL_ACTIVE``?

FlexRay delivers rock-solid 10 Mbit/s determinism and fault tolerance, yet
modern zonal vehicle architectures increasingly ask a bold question: *can we
run standard Ethernet/IP all the way from the central computer down to edge
sensors and actuators — without paying for an expensive Ethernet switch port at
every sensor?* Chapter :doc:`ch-10base-t1s` shows how **IEEE 802.3cg
10BASE-T1S** answers that question with single-pair multidrop Ethernet and
Physical Layer Collision Avoidance (PLCA).
