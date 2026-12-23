.. _dg:cha:flexray:

FlexRay Architecture
====================

This chapter documents the C++ design of INET's FlexRay v3.0.1 digital model:
module decomposition, the Protocol Operation Control (POC) state machine,
clock synchronization, event priority ordering, message/tag contracts, and
extension points. For theoretical foundations (hybrid TDMA/FTDMA cycles,
active-star fault containment, and Fault-Tolerant Midpoint clock
synchronization) and user-level cluster setup, see
:doc:`/users-guide/ch-flexray`.

.. _dg:sec:flexray:design-rationale:

Design Rationale: Clock Grids, ``txUpdate``, and Scheduling Priorities
----------------------------------------------------------------------

Implementing FlexRay faithfully in a discrete-event simulator poses three
classic modeling hazards that directly shaped INET's architecture:

1. **Drifting local clocks vs. global macroticks**: Each :ned:`FlexRayNode`
   runs on its own :ned:`OscillatorBasedClock` (``25ns`` nominal microtick,
   optional ppm drift). :cpp:`FlexRayClockCorrection` cannot wait until the
   very end of a cycle to dump a large rate correction without distorting
   mid-cycle slot lengths — so it spreads the integer rate correction smoothly
   across every macrotick of the cycle using **Bresenham accumulation**
   (:fun:`elapsedMicroticks()`), while applying odd-cycle offset correction
   linearly inside the NIT.
2. **Dynamic transmission shortening (DTS) on the wire**: FlexRay dynamic
   frames end with a variable-length Dynamic Trailing Sequence, and collisions
   or active-star cutoffs can truncate an in-flight signal. :cpp:`FlexRayPhy`,
   :cpp:`FlexRayActiveStar`, and :cpp:`FlexRayFaultLink` therefore enable
   OMNeT++'s ``cDatarateChannel::MULTI`` with ``setTxUpdateSupport(true)``,
   propagating mid-frame truncation updates cleanly across multi-hop taps and
   stars.
3. **Zero-time event tie-breaking**: When a frame finishes arriving at the
   *exact same* nanosecond as a static slot boundary timer, processing the slot
   boundary first would falsely treat a valid frame as missing! Assigning
   strictly ordered OMNeT++ scheduling priorities (``-20`` for wire signals up
   to ``+10`` for MAC boundaries) guarantees physical causality at every
   simultaneous timestamp.

.. _dg:sec:flexray:overview:

Class and Module Architecture
-----------------------------

All FlexRay C++ classes live in ``namespace inet::flexray`` across
``src/inet/linklayer/flexray/``, ``src/inet/physicallayer/wired/flexray/``,
and ``src/inet/applications/flexray/``.

.. figure:: figures/dev_flexray_architecture.png
   :align: center
   :width: 100%

   C++ components, clock bindings, dual-channel PHYs, active stars, and
   strictly ordered scheduling priorities (−20 wire → +10 MAC) in INET's
   FlexRay model.

Key classes and responsibilities:

- :cpp:`FlexRayClusterConfiguration`: parses and validates the shared XML
  ``<cluster>`` schedule at ``INITSTAGE_LOCAL``, exposing immutable cluster
  globals, per-node parameters, and transmit slot descriptors.
- :cpp:`FlexRayController` (deriving from :cpp:`OperationalBase`): split
  across five implementation units covering lifecycle/static scheduling
  (``FlexRayController.cc``), dynamic minislots
  (``FlexRayControllerDynamic.cc``), wakeup (``FlexRayControllerWakeup.cc``),
  TT-D startup (``FlexRayControllerStartup.cc``), and clock sync
  (``FlexRayControllerSync.cc``). Owns per-slot transmit buffers, per-channel
  dynamic state, :cpp:`FlexRayClockCorrection`, and :cpp:`ClockEvent` timers.
- :cpp:`FlexRayClockCorrection`: maintains the even/odd double-cycle sync
  sample table, computes fault-tolerant midpoint (FTM) offset and rate
  corrections, and maps macroticks to microticks via Bresenham accumulation
  (:fun:`elapsedMicroticks()`).
- :cpp:`FlexRayPhy` (deriving from :cpp:`OperationalBase`): uses
  ``cDatarateChannel::MULTI`` with ``setTxUpdateSupport(true)`` to support
  dynamic transmission shortening (DTS). Encodes/decodes bitstreams (TSS, FSS,
  10-bit BSS-framed bytes, FES, optional DTS), performs reference-strobe
  sampling, detects CAS/collisions, and delegates wakeup qualification to
  :cpp:`FlexRayWakeupDetector`.
- :cpp:`FlexRayActiveStar` and :cpp:`FlexRayFaultLink`: implement
  :cpp:`IScriptable` for runtime branch control and omission/bit-flip fault
  injection while preserving ``txUpdate`` propagation.
- Protocol tooling: :cpp:`FlexRayHeaderSerializer`,
  :cpp:`FlexRayTrailerSerializer`, :cpp:`FlexRayProtocolDissector`,
  :cpp:`FlexRayProtocolPrinter`, plus 11-bit header CRC and 24-bit per-channel
  frame CRC helpers.

.. _dg:sec:flexray:poc:

Protocol Operation Control (POC) State Machine
----------------------------------------------

:cpp:`FlexRayController::State` models 17 POC states spanning configuration,
wakeup, coldstart leadership, follower integration, steady-state operation,
and fault degradation:

.. figure:: figures/dev_flexray_poc_states.png
   :align: center
   :width: 100%

   17-state Protocol Operation Control (POC) state machine in
   :cpp:`FlexRayController`, grouped into configuration, wakeup, TT-D startup,
   and steady-state / fault degradation phases.

.. admonition:: Concrete C++ Walkthrough: How a Slot 3 Write Reaches a Drifting Peer

   1. A host app (:cpp:`FlexRayDemoApp` or :cpp:`CanGateway`) sends a
      :cpp:`Packet` tagged with :msg:`FlexRayReq` (``slotId = 3``,
      ``channel = AB``) to :cpp:`FlexRayController`, which overwrites its Slot
      3 transmit buffer (latest-value state semantics).
   2. When ``boundaryTimer`` (priority ``+10``) fires at Slot 3's action point
      via :fun:`timeAtMacrotick()` (incorporating the active Bresenham rate
      correction from :cpp:`FlexRayClockCorrection`), :cpp:`FlexRayController`
      calls :fun:`assembleFrame()`, sets the 5-byte :msg:`FlexRayHeader` and
      per-channel 24-bit CRC, and hands a :cpp:`FlexRayPhyCommand` to both
      ``phyA`` and ``phyB``.
   3. Each :cpp:`FlexRayPhy` encodes the 10-bit BSS bitstream using its local
      :ned:`OscillatorBasedClock` (4 µT/bit) and transmits a
      :cpp:`FlexRayWireSignal` (priority ``−20``) over :ned:`FlexRayWire` and
      :ned:`FlexRayActiveStar` (preserving ``txUpdate``).
   4. On the receiving ECU, the wire signal (``−20``), PHY reference strobe
      (``−10``), and ``DECODED`` :cpp:`FlexRayPhyEvent` (``−5``) all finish
      *strictly before* the receiver's own Slot 3 boundary timer (``+10``) —
      guaranteeing zero race conditions even when local clocks align to the
      exact nanosecond!

.. _dg:sec:flexray:timing:

Clock Synchronization and Event Priority Ordering
-------------------------------------------------

:cpp:`FlexRayController::handleStartOperation()` requires an
:ned:`OscillatorBasedClock` with ``useFutureEventSet = true`` and a
:ned:`ConstantDriftOscillator` configured with a ``25ns`` nominal microtick.
:cpp:`FlexRayPhy` derives bit durations directly from the local oscillator
(4 microticks/bit = 100 ns nominal), while :cpp:`FlexRayController` schedules
slot boundaries through :fun:`timeAtMacrotick()`, applying the active rate
correction across the cycle and the odd-cycle offset correction linearly from
``pOffsetCorrectionStart`` to cycle end.

To guarantee that wire arrivals and PHY indications are processed before MAC
slot boundaries at identical simulation timestamps, FlexRay assigns explicit
OMNeT++ scheduling priorities:

.. list-table:: Scheduling priorities in the FlexRay model
   :header-rows: 1
   :widths: 35 15 50

   * - Message / Timer
     - Priority
     - Purpose
   * - :cpp:`FlexRayWireSignal`
     - ``-20``
     - Wire signal arrival and ``txUpdate`` shortening
   * - :cpp:`FlexRayPhy` wire/TX timers
     - ``-10``
     - Bit-level encoding/decoding milestones
   * - :cpp:`FlexRayPhy` idle/pattern timers
     - ``-9``
     - Idle detection, collision, and wakeup qualification
   * - :cpp:`FlexRayPhyEvent`
     - ``-5``
     - PHY-to-controller indications (``REFERENCE``, ``DECODED``, ``FRAME_SENT``)
   * - ``dynamicTimers[2]``
     - ``9``
     - Per-channel dynamic minislot boundaries
   * - ``boundaryTimer`` / ``wakeupTimer`` / ``startupTimer``
     - ``10``
     - Static slot, cycle, NIT, wakeup, and startup boundaries

.. _dg:sec:flexray:messages:

Headers, Tags, and Internal Signals
-----------------------------------

- **Wire and framing chunks**: :msg:`FlexRayHeader` (5 B: flags, ``frameId``,
  ``payloadWords``, ``headerCrc``, ``cycleCount`), :msg:`FlexRayTrailer` (3 B:
  ``frameCrc``), and :cpp:`FlexRayWireSignal` (carrying the encoded bit vector,
  timing offsets, and optional encapsulated :cpp:`Packet`).
- **Host ↔ Controller tags**: :msg:`FlexRayReq` (``slotId``, ``channel``,
  ``cycleRepetition``, ``cycleOffset``, ``invalidate``), :msg:`FlexRayInd`
  (``slotId``, ``channel``, ``cycleCount``), :msg:`FlexRayCommandReq`
  (``FLEXRAY_CONFIG_COMPLETE``, ``FLEXRAY_ENABLE_DRIVER``,
  ``FLEXRAY_SELECT_WAKEUP_CHANNEL``, ``FLEXRAY_WAKEUP``,
  ``FLEXRAY_ALLOW_COLDSTART``, ``FLEXRAY_RUN``, ``FLEXRAY_HALT``), and
  :msg:`FlexRayStatusInd`.
- **Controller ↔ PHY**: :cpp:`FlexRayPhyCommand` and :cpp:`FlexRayPhyEvent`.

.. _dg:sec:flexray:extending:

Writing Custom Host Applications and Extending the Controller
-------------------------------------------------------------

A custom host application implements :ned:`IFlexRayHost` (gates
:gate:`flexrayIn` and :gate:`flexrayOut`), subclasses :cpp:`ApplicationBase`,
and registers ``flexrayProtocol`` for indications:

.. code-block:: c++

   void MyFlexRayHost::initialize(int stage)
   {
       ApplicationBase::initialize(stage);
       if (stage == INITSTAGE_APPLICATION_LAYER)
           registerProtocol(flexrayProtocol, gate("flexrayIn"), SP_INDICATION);
   }

   void MyFlexRayHost::sendCommand(FlexRayHostCommand cmd, FlexRayChannel ch)
   {
       auto *msg = new Message("FlexRayCmd");
       auto req = msg->addTag<FlexRayCommandReq>();
       req->setCommand(cmd);
       req->setChannel(ch);
       msg->addTag<DispatchProtocolReq>()->setProtocol(&flexrayProtocol);
       msg->addTag<DispatchProtocolReq>()->setServicePrimitive(SP_REQUEST);
       send(msg, "flexrayOut");
   }

   void MyFlexRayHost::writeSlot(int slotId, FlexRayChannel ch, const std::vector<uint8_t>& evenBytes)
   {
       auto *pkt = new Packet("FlexRayData", makeShared<BytesChunk>(evenBytes));
       auto req = pkt->addTag<FlexRayReq>();
       req->setSlotId(slotId);
       req->setChannel(ch);
       pkt->addTag<DispatchProtocolReq>()->setProtocol(&flexrayProtocol);
       pkt->addTag<DispatchProtocolReq>()->setServicePrimitive(SP_REQUEST);
       send(pkt, "flexrayOut");
   }

Payloads must have an even byte length (and exact ``2 * payloadWords`` bytes
for dynamic slots); send an empty packet with ``invalidate = true`` to mark a
buffer invalid. Incoming frames arrive as :cpp:`Packet` instances tagged with
:msg:`FlexRayInd`, while controller state changes arrive as :cpp:`Message`
instances tagged with :msg:`FlexRayStatusInd`.

To customize controller behavior, subclass :cpp:`FlexRayController` and
override protected hooks such as :fun:`handleHostCommand()`,
:fun:`assembleFrame()`, :fun:`receiveFrame()`, :fun:`deliverFrame()`, or
:fun:`calculateClockCorrection()`.
