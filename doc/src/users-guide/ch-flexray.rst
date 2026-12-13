.. _ug:cha:flexray:

FlexRay
=======

This chapter introduces INET's FlexRay model, which implements the FlexRay
Consortium v3.0.1 digital protocol profile at 10 Mbit/s with time-triggered
distributed (TT-D) startup, dual-channel operation, clock synchronization, and
passive bus or active star topologies. For C++ internals, POC state machine
details, and host/controller extension APIs, see
:doc:`/developers-guide/ch-flexray`.

.. _ug:sec:flexray:overview:

Overview
--------

FlexRay is a deterministic, fault-tolerant automotive bus supporting both
time-triggered (static) and event-triggered (dynamic) communication across up
to two redundant channels (Channel A and Channel B).

The model is enabled by the ``FlexRay`` feature (with ``FlexRayExamples`` and
``FlexRayShowcases`` for sample networks; all enabled by default). Key modules
include:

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

Communication Cycle and Dual Channels
-------------------------------------

Each FlexRay communication cycle (``cycleCount`` from ``0`` to
``gCycleCountMax``) is divided into four sequential segments:

.. graphviz:: figures/flexray_cycle.dot
   :align: center
   :caption: Structure of a FlexRay communication cycle.

1. **Static segment**: ``gNumberOfStaticSlots`` fixed-length TDMA slots with
   identical local boundaries on channels A and B and a fixed payload length
   (``gPayloadLengthStatic`` 16-bit words). Configured static buffers without
   fresh data transmit *null frames* (which still carry ``sync`` and
   ``startup`` flags when assigned to a node's key slot).
2. **Dynamic segment**: ``gNumberOfMinislots`` minislots tracked
   **independently on Channel A and Channel B**. An empty dynamic slot advances
   the slot counter by one minislot, whereas an occupied slot consumes its
   frame duration plus idle phase, shifting subsequent dynamic slot IDs on that
   channel only.
3. **Symbol window**: reserved for protocol symbols (``gdSymbolWindow``).
4. **Network Idle Time (NIT)**: computes fault-tolerant midpoint clock
   correction and applies odd-cycle offset correction starting at
   ``pOffsetCorrectionStart``.

A single :ned:`FlexRayController` drives both channels when :par:`hasChannelA`
and :par:`hasChannelB` are enabled. Nodes may attach to Channel A only,
Channel B only, or both channels for redundancy.

.. _ug:sec:flexray:topologies:

Passive Bus and Active Star Topologies
--------------------------------------

FlexRay clusters can be wired as a **passive bus** (chaining
:ned:`WireJunction` taps with :ned:`FlexRayWire` segments) or as an **active
star** (connecting node branches to :ned:`FlexRayActiveStar`).

.. graphviz:: figures/flexray_topologies.dot
   :align: center
   :caption: Passive bus (top) and dual-channel active star (bottom) FlexRay topologies.

:ned:`FlexRayActiveStar` routes the first ingress branch arriving within its
:par:`setupWindow` (default ``500ns``) to all other enabled branches after
:par:`forwardingDelay` (default ``100ns``). It can start asleep
(:par:`initiallyAsleep = true`), waking up after :par:`wakeupReactionTime` upon
receiving a valid wakeup pattern, and supports runtime branch enable/disable
via :ned:`ScenarioManager` ``<set-branch-state>`` commands.

.. code-block:: ned

   network SimpleFlexRayCluster
   {
       submodules:
           clusterConfig: FlexRayClusterConfiguration;
           starA: FlexRayActiveStar;
           node1: FlexRayNode { hasChannelA = true; hasChannelB = false; }
           node2: FlexRayNode { hasChannelA = true; hasChannelB = false; }
       connections:
           node1.channelA <--> FlexRayWire { delay = 25ns; } <--> starA.branch++;
           node2.channelA <--> FlexRayWire { delay = 25ns; } <--> starA.branch++;
   }

.. _ug:sec:flexray:schedule:

Cluster XML Schedule Configuration
----------------------------------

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

:ned:`FlexRayClusterConfiguration` validates the schedule during
initialization, rejecting overlapping ``(channel, slotId, cycle)`` ownership,
duplicate key-slot owners, or static frames that exceed the slot duration.

.. _ug:sec:flexray:wakeup-startup-sync:

Wakeup, Startup, and Clock Synchronization
------------------------------------------

- **Wakeup**: Sleeping PHYs and active stars detect wakeup patterns using
  timing qualification. When a host issues wakeup commands on a wakeup channel
  (:par:`wakeupChannels` on :ned:`FlexRayDemoApp`), the controller listens for
  an idle channel, transmits ``pWakeupPattern`` low pulses, and returns to
  ``READY``. Sleeping peers notify their hosts on remote wakeup detection.
- **TT-D Startup**: Coldstart nodes (``pKeySlotID != 0`` and
  :par:`coldstarter = true`) listen for traffic, transmit a Collision Avoidance
  Symbol (CAS), and launch cycle 0 to establish the cluster schedule. Non-coldstart
  (integrating) nodes listen for a consistent even/odd startup frame pair, lock
  their local macrotick grid, and transition to ``NORMAL_ACTIVE``.
- **Clock Synchronization**: Each :ned:`FlexRayNode` runs on its own
  :ned:`OscillatorBasedClock` with a :ned:`ConstantDriftOscillator` (25 ns
  nominal microtick). Sync frames are measured against expected action points
  and combined with the fault-tolerant midpoint algorithm to compute per-cycle
  offset and double-cycle rate corrections. Excessive missing or out-of-range
  corrections transition the controller to ``NORMAL_PASSIVE`` or ``HALT``.

.. figure:: figures/flexray_qtenv_startup_controller.png
   :align: center
   :width: 90%

   Qtenv capture of a passive-bus FlexRay cluster showing a node's controller
   state and synchronization variables after late integration.

.. _ug:sec:flexray:traffic-faults:

Host Traffic, Fault Injection, and Inspection
---------------------------------------------

:ned:`FlexRayDemoApp` supports both XML stream definitions (:par:`traffic` and
:par:`reception` with ``independent`` or ``latestValue`` dual-channel
deduplication) and simple static/dynamic slot parameters:

.. code-block:: ini

   *.clusterConfig.schedule = xmldoc("cluster.xml")
   *.node1.host.typename = "FlexRayDemoApp"
   *.node1.host.coldstarter = true
   *.node1.host.runAt = 1ms
   *.node1.host.staticSlot = 3
   *.node1.host.staticWriteInterval = 5ms

   # Optional oscillator drift (e.g., +1000 ppm)
   *.node2.clock.oscillator.driftRate = 1000ppm

To test dependability and error handling, insert :ned:`FlexRayFaultLink` on a
wire segment and schedule ``<set-link-state>`` (omission) or
``<corrupt-next-frame>`` (single-bit flip) events from :ned:`ScenarioManager`.

In Qtenv, frames on :ned:`FlexRayWire` can be inspected directly to view
decoded :msg:`FlexRayHeader` fields (slot ID, cycle count, sync/startup/null
flags, payload length, header CRC) and controller state watches. For automated
analysis, enable :ned:`FlexRayEventRecorder` to export application, buffer, and
wire TSV traces alongside a JSON manifest.

.. figure:: figures/flexray_qtenv_mixed_slot87.png
   :align: center
   :width: 90%

   Qtenv capture of a mixed-channel FlexRay cluster with a dynamic slot 87
   frame and its decoded header inspector open.
