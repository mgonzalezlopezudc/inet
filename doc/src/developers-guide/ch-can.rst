.. _dg:cha:can:

CAN and ISO-TP Architecture
===========================

This chapter explains the C++ architecture of INET's Controller Area Network
(Classical CAN, CAN FD, CAN XL) and ISO-TP (ISO 15765-2) models, their packet
and signal pipelines, state machines, and extension points. For theoretical
foundations (wired-AND arbitration, bit-stuffing jitter, fault confinement, and
ISO-TP flow control) as well as user-facing configuration, see
:doc:`/users-guide/ch-can`.

.. _dg:sec:can:design-rationale:

Design Rationale: Why Frame-Granularity Discrete Events?
--------------------------------------------------------

A naive bit-level CAN simulator schedules one OMNeT++ event per bit transition
— 500,000 events per simulated second on a single 500 kbit/s bus, and 10+
million events per second on CAN XL! Yet notice that in CAN, bits only interact
between nodes during **arbitration**, **ACK**, and **error/overload flags**;
everything else is deterministic wire timing determined solely by the winning
frame's bitstream and CRC.

INET therefore models CAN at **frame-phase granularity** (``IDLE`` →
``ARBITRATION`` → ``DATA`` → ``ERROR_OVERLOAD`` → ``IFS``):

- :cpp:`CanPhy` invokes :cpp:`CanBitTiming::buildFrameBitstream()` once per
  frame to compute the exact stuffed bit length, CRC, and dual-bitrate duration
  (``nominalBitrate`` vs ``fdDataBitrate`` / ``xlDataBitrate``), preserving
  exact payload-dependent jitter at a tiny fraction of bit-level CPU cost.
- :cpp:`CanBus` resolves exact MSB-first wired-AND priority across all
  simultaneous ``CAN_SIG_ARB_BID`` signals arriving within the arbitration
  window, immediately notifying losers with ``ARB_LOST`` and advancing the
  winner into the ``DATA`` phase.

.. _dg:sec:can:overview:

Architecture and Ownership Boundaries
-------------------------------------

The CAN and ISO-TP stack is organized under ``src/inet/linklayer/can/``,
``src/inet/physicallayer/wired/can/``, ``src/inet/node/can/``,
``src/inet/applications/canapp/``, and ``src/inet/transportlayer/isotp/``. It
integrates into INET with **zero edits to core framework files** by registering
all artifacts through INET's standard registries:

- Protocols: :cpp:`can::protocol` (``Protocol::LinkLayer``) and
  :cpp:`isotp::protocol` (``Protocol::TransportLayer``) self-register.
- Queue comparator: :cpp:`CanIdPacketComparator` via
  ``Register_Packet_Comparator_Function``.
- Serializers, dissectors, and printers: :cpp:`CanFrameHeaderSerializer`,
  :cpp:`IsoTpHeaderSerializer`, :cpp:`CanProtocolDissector`,
  :cpp:`IsoTpProtocolDissector`, :cpp:`CanProtocolPrinter`, and
  :cpp:`IsoTpProtocolPrinter`.
- PCAP export: :cpp:`CanSocketCanPcapRecorderHelper` implementing
  :cpp:`PcapRecorder::IHelper`.

No shared mutable MIB is passed across layers. State is strictly partitioned
into immutable catalog helpers (:cpp:`CanBitTiming`), init-time configuration,
per-layer control (:cpp:`CanMac` bidding/retry, :cpp:`CanPhy` fault/overload
injection), and runtime status (:cpp:`MacTxState`, ``TEC``/``REC``,
:cpp:`BusPhase`, :cpp:`IsoTp` TX/RX state).

.. _dg:sec:can:pipeline:

Packet and Signal Transformation Pipeline
-----------------------------------------

.. figure:: figures/dev_can_pipeline.png
   :align: center
   :width: 100%

   End-to-end C++ packet, tag, and :msg:`CanSignal` transformation pipeline
   across CAN and ISO-TP layers.

1. **Application**: :cpp:`CanApp` (deriving from
   ``ClockUserModuleMixin<ApplicationBase>``) builds a :cpp:`Packet` with a
   :cpp:`BytesChunk` payload and attaches :msg:`CanReq`,
   :msg:`DispatchProtocolReq` (``&can::protocol``), and :msg:`InterfaceReq` —
   or :msg:`IsoTpReq` and ``&isotp::protocol`` when :par:`useIsoTp` is enabled.
2. **ISO-TP (optional)**: :cpp:`IsoTp` (deriving from
   :cpp:`LayeredProtocolBase`) segments SDUs into Single, First, and
   Consecutive frames, prepends :msg:`IsoTpHeader`, applies padding, and sends
   each segment downward with :msg:`CanReq`. Non-ISO-TP frames pass through
   unchanged.
3. **Queue**: :ned:`PacketQueue` orders pending frames via
   :cpp:`compareCanPackets` (inspecting :msg:`CanReq` or :msg:`CanFrameHeader`),
   while :ned:`CanLatestValueQueue` overwrites any queued packet with the same
   ``(frameFormat, canId, rtr)`` arbitration key.
4. **MAC TX**: :cpp:`CanMac` (implementing :cpp:`IActivePacketSink`) pulls or
   peeks the highest-priority packet, strips :msg:`CanReq`, prepends
   :msg:`CanFrameHeader`, sets :msg:`PacketProtocolTag` (``&can::protocol``),
   and wraps it in a :msg:`CanSignal` of type ``CAN_SIG_ARB_BID``.
5. **PHY & Bus**: :cpp:`CanPhy` computes frame timing via
   :cpp:`CanBitTiming::buildFrameBitstream()` (including dynamic/fixed
   stuffing and CRCs) and stamps fault metadata. :cpp:`CanBus` resolves
   MSB-first arbitration, handles collisions and error/overload phases, and
   delivers ``DATA_FRAME`` signals to all active ports.
6. **MAC RX**: Receiving :cpp:`CanMac` emits ``packetReceivedFromLower``
   *before* running :cpp:`CanAcceptanceFilter`, then pops
   :msg:`CanFrameHeader`, attaches :msg:`CanInd` (including ``acked`` and
   ``rxBitrate``) and :msg:`InterfaceInd`, and calls :fun:`sendUp()`.

.. _dg:sec:can:state-machines:

MAC, Bus, and ISO-TP State Machines
-----------------------------------

:cpp:`CanMac::MacTxState` and :cpp:`CanBus::BusPhase` coordinate through
typed :msg:`CanSignal` exchanges across :cpp:`CanPhy`:

.. figure:: figures/dev_can_state_machines.png
   :align: center
   :width: 100%

   Coupled :cpp:`CanMac::MacTxState` (top) and :cpp:`CanBus::BusPhase`
   (bottom) state machines coordinating CSMA/CR arbitration, error recovery,
   and Bus-Off isolation.

.. admonition:: Concrete C++ Walkthrough: Tracing One CAN FD Frame Across the Stack

   Suppose ``brakeEcu`` sends an 8-byte CAN FD frame (``canId = 0x080``,
   ``brs = true``) at ``t = 10.000 ms`` while ``powertrainEcu`` simultaneously
   submits ``canId = 0x100``:

   1. Both :cpp:`CanApp` instances create a :cpp:`Packet` carrying a
      :cpp:`BytesChunk`, attach :msg:`CanReq` + :msg:`DispatchProtocolReq`, and
      push into their interface's :ned:`PacketQueue` (ordered by
      :cpp:`compareCanPackets`).
   2. Each :cpp:`CanMac` transitions ``IDLE → ARBITRATING``, pops :msg:`CanReq`,
      prepends :msg:`CanFrameHeader`, and sends a ``CAN_SIG_ARB_BID``
      :msg:`CanSignal` through :cpp:`CanPhy` to :cpp:`CanBus`.
   3. :cpp:`CanPhy` calls :cpp:`CanBitTiming::buildFrameBitstream()` once,
      recording the exact nominal arbitration bits, stuffed fast-rate data
      bits, CRC-17, and total wire duration onto the signal.
   4. :cpp:`CanBus` enters ``ARBITRATION``, compares the exact MSB-first
      arbitration vectors of both bids, awards ``ARB_WON`` to ``0x080``
      (``brakeEcu``), sends ``ARB_LOST`` to ``0x100`` (``powertrainEcu``
      returns to ``IDLE`` and keeps its frame queued for the next round), and
      broadcasts ``DATA_FRAME`` at the end of the winning frame's duration.
   5. Every receiving :cpp:`CanMac` emits ``packetReceivedFromLower`` *before*
      running :cpp:`CanAcceptanceFilter` (so SocketCAN :ned:`PcapRecorder`
      captures promiscuous bus traffic cleanly), pops :msg:`CanFrameHeader`,
      attaches :msg:`CanInd`, and calls :fun:`sendUp()`.

- **Error confinement**: :cpp:`CanMac` tracks ``TEC``, ``REC``, and
  :cpp:`CanErrorState` (``CAN_ERROR_ACTIVE``, ``CAN_ERROR_PASSIVE``,
  ``CAN_BUS_OFF``). On entering Bus-Off, it withdraws from the bus via
  ``CAN_SIG_WITHDRAW`` and waits for 128 × 11 recessive bits signaled via
  ``CAN_SIG_RECESSIVE_SEQ`` before rejoining with ``CAN_SIG_REJOIN``.
- **ISO-TP**: :cpp:`IsoTp` runs independent TX (``IDLE`` ↔ ``WAIT_FC`` ↔
  ``SEND_CF``) and RX (``IDLE`` ↔ ``WAIT_CF``) state machines driven by
  ``N_Bs`` / ``N_Cr`` timers and Flow Control frames (``CTS``, ``WAIT``,
  ``OVFLW``).

.. _dg:sec:can:extending:

Writing Custom Applications and Extending Layers
------------------------------------------------

To write a custom CAN or ISO-TP application, subclass :cpp:`ApplicationBase`
(or ``ClockUserModuleMixin<ApplicationBase>``), resolve the CAN interface ID
from :cpp:`IInterfaceTable` at ``INITSTAGE_APPLICATION_LAYER``, and register
the protocol on your gates:

.. code-block:: c++

   void MyCanApp::initialize(int stage)
   {
       ApplicationBase::initialize(stage);
       if (stage == INITSTAGE_APPLICATION_LAYER) {
           auto *ift = getModuleFromPar<IInterfaceTable>(par("interfaceTableModule"), this);
           interfaceId = ift->findInterfaceByName(par("interfaceName"))->getInterfaceId();
           registerProtocol(can::protocol, gate("socketOut"), gate("socketIn"));
       }
   }

   void MyCanApp::sendCanFrame(uint32_t id, const std::vector<uint8_t>& bytes)
   {
       auto *packet = new Packet("MyCanFrame", makeShared<BytesChunk>(bytes));
       auto req = packet->addTag<can::CanReq>();
       req->setFrameFormat(can::CAN_FBFF);
       req->setCanId(id);
       req->setBrs(true);
       packet->addTag<DispatchProtocolReq>()->setProtocol(&can::protocol);
       packet->addTag<InterfaceReq>()->setInterfaceId(interfaceId);
       send(packet, "socketOut");
   }

On receive, inspect :msg:`CanInd` (or :msg:`IsoTpInd` when registering
:cpp:`isotp::protocol`) on incoming :cpp:`Packet` objects.

To replace or extend lower layers, implement the NED/C++ contracts
:ned:`IPacketQueue` (``CanInterface.queue.typename``), :ned:`ICanMac`
(``CanInterface.mac.typename``), :ned:`ICanPhy` (``CanInterface.phy.typename``),
or :ned:`ICanBus`, preserving the :cpp:`IActivePacketSink` /
:cpp:`IPassivePacketSource` contract at ``queue ↔ mac`` and the
:msg:`CanSignal` protocol (including ``CAN_SIG_WITHDRAW`` / ``CAN_SIG_REJOIN``
for ``ILifecycle``) across ``mac ↔ phy ↔ bus``.
