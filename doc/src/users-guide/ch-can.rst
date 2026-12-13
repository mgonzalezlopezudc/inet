.. _ug:cha:can:

Controller Area Network (CAN) and ISO-TP
========================================

This chapter provides an overview of INET's Controller Area Network (CAN) and
ISO-TP (ISO 15765-2) models, covering Classical CAN, CAN FD, and CAN XL over a
shared wired-AND bus, as well as segmented diagnostic transport. For C++
internals, state machines, and extension hooks, see
:doc:`/developers-guide/ch-can`.

.. _ug:sec:can:overview:

Overview
--------

The CAN model implements ISO 11898-1:2024 link-layer and physical-layer
semantics at event-driven frame granularity, avoiding per-bit simulation
overhead while preserving exact CSMA/CR arbitration priority, bit-stuffing
durations, and error confinement behavior. The companion ISO-TP module
implements ISO 15765-2:2024 segmentation, reassembly, and flow control over
Classical CAN, CAN FD, and CAN XL.

The model is enabled by the ``Can`` and ``IsoTp`` project features (both
enabled by default). Key modules include:

- :ned:`CanNode`: an ECU compound node combining :ned:`CanApp` applications, an
  optional :ned:`IsoTp` transport layer, one or more :ned:`CanInterface`
  modules, and optional SocketCAN :ned:`PcapRecorder` support.
- :ned:`CanInterface`: a CAN network interface containing a priority-ordered TX
  queue (:ned:`PacketQueue` with ``CanIdPacketComparator``, or
  :ned:`CanLatestValueQueue`), :ned:`CanMac`, and :ned:`CanPhy`.
- :ned:`CanMac`: implements CSMA/CR bidding and retransmission, hardware
  acceptance filtering, one-shot mode, and ISO 11898-1 error confinement.
- :ned:`CanPhy`: computes exact or analytical frame durations (including
  bit-stuffing), models dual-bitrate data phases, optional bit-timing checks,
  and configurable fault/overload injection.
- :ned:`CanBus`: models the shared wired-AND medium, resolving arbitration
  contention, collisions, error/overload frames, and interframe space (IFS).
- :ned:`IsoTp`: segments and reassembles payloads up to 65,535 bytes using
  Single, First, Consecutive, and Flow Control frames.
- :ned:`CanApp`: generates periodic or sporadic CAN and ISO-TP traffic, with
  optional RTR polling/auto-reply and deadline monitoring.

.. graphviz:: figures/can_architecture.dot
   :align: center
   :caption: Structure of a :ned:`CanNode` connected to a shared :ned:`CanBus`.

.. _ug:sec:can:generations:

CAN Generations and Frame Formats
---------------------------------

:ned:`CanApp`, :ned:`CanMac`, and :ned:`CanPhy` support all three ISO 11898-1
generations on the same bus (subject to each controller's
:par:`controllerCapability` setting):

.. list-table:: Comparison of supported CAN frame formats
   :header-rows: 1
   :widths: 20 15 18 22 25

   * - Format
     - :par:`frameFormat`
     - Payload
     - Bitrate
     - Key capabilities
   * - Classical CAN
     - ``"cbff"``, ``"ceff"``
     - 0--8 B
     - Single (:par:`nominalBitrate`)
     - 11-bit or 29-bit ID, Remote Frames (``RTR``), dynamic 5-bit stuffing
   * - CAN FD
     - ``"fbff"``, ``"feff"``
     - 0--64 B
     - Dual with :par:`brs` (:par:`fdDataBitrate`)
     - Non-linear DLC, Error State Indicator (``ESI``), dynamic + fixed stuffing
   * - CAN XL
     - ``"xl"``
     - 1--2048 B
     - Dual (:par:`xlDataBitrate`)
     - 11-bit Priority ID, 8-bit ``VCID``, ``SDT``, 32-bit ``AF``, fixed stuffing only (zero payload-dependent jitter)

.. _ug:sec:can:topology:

Building a CAN Bus Network
--------------------------

Connect any number of :ned:`CanNode` instances to a single :ned:`CanBus` module
through their :gate:`cang` and :gate:`port` gates:

.. code-block:: ned

   network SimpleCanBus
   {
       submodules:
           bus: CanBus;
           ecu1: CanNode;
           ecu2: CanNode;
       connections:
           ecu1.cang[0] <--> bus.port++;
           ecu2.cang[0] <--> bus.port++;
   }

.. figure:: figures/can_qtenv_arbitration_topology.png
   :align: center
   :width: 80%

   Qtenv view of a multi-ECU shared CAN bus network.

Configure bus and transceiver bitrates, frame format, and application traffic
in ``omnetpp.ini``:

.. code-block:: ini

   *.bus.nominalBitrate = 500kbps
   *.ecu*.can[0].bitrate = 500kbps
   *.ecu*.can[0].phy.fdDataBitrate = 2Mbps

   *.ecu1.numApps = 1
   *.ecu1.app[0].frameFormat = "fbff"
   *.ecu1.app[0].canId = 0x110
   *.ecu1.app[0].brs = true
   *.ecu1.app[0].payloadLength = 64B
   *.ecu1.app[0].sendInterval = 10ms

.. _ug:sec:can:arbitration:

Priority Arbitration, Queues, and Bit-Stuffing
----------------------------------------------

Both the transmit queue (:ned:`PacketQueue` using ``CanIdPacketComparator``)
and :ned:`CanBus` compare exact MSB-first on-wire arbitration bit sequences,
where dominant ``0`` beats recessive ``1``. For the same base identifier,
priority orders as Classical Data > CAN FD > CAN XL > Classical Remote
(``RTR``) > Extended ID (``IDE = 1``). Transmission is non-preemptive: a
lower-priority frame already in its data phase completes before a higher-priority
contender can arbitrate.

To model bounded latest-value mailboxes instead of a FIFO/priority queue,
replace the interface queue with :ned:`CanLatestValueQueue`:

.. code-block:: ini

   *.ecu*.can[0].queue.typename = "CanLatestValueQueue"

Frame wire duration depends on the :par:`stuffingMode` parameter of
:ned:`CanPhy`: ``"exact"`` (computes the full bitstream and CRC), ``"average"``,
``"worst-case"``, or ``"none"`` (omits dynamic stuff bits while retaining
mandatory fixed stuff bits). Optional analytical timing checks (time quanta,
sample point, oscillator tolerance, and propagation delay) can be enabled via
:par:`enableBitTimingCheck` on :ned:`CanPhy` and
:par:`enablePropagationDelay` on :ned:`CanBus`.

.. _ug:sec:can:filtering:

Hardware Acceptance Filtering, RTR, and One-Shot Mode
-----------------------------------------------------

Each :ned:`CanMac` supports hardware acceptance filtering via
:par:`acceptanceFilter` (comma- or semicolon-separated rules; empty means
promiscuous):

- Classical and CAN FD rules use ``id/mask`` (omitting ``/mask`` implies an
  exact match).
- CAN XL rules extend this with Virtual Channel ID and Acceptance Field masks:
  ``id/mask@vcid/vcidMask:af/afMask``.

.. code-block:: ini

   *.ecu2.can[0].mac.acceptanceFilter = "0x110/0x7FF, 0x200/0x7F0"
   *.ecu3.can[0].mac.acceptanceFilter = "0x100/0x7FF@0x02/0xFF:0x00001000/0xFFFFFFFF"

For Classical CAN on-demand polling, set :par:`rtr` to ``true`` on the
requesting :ned:`CanApp` and :par:`autoReplyRtr` to ``true`` on the responding
:ned:`CanApp`. To suppress MAC retransmissions after transmission or ACK errors
(while still re-arbitrating after arbitration loss), set
:par:`oneShotMode` to ``true`` on :ned:`CanMac`.

.. _ug:sec:can:errors:

Error Confinement and Fault Injection
-------------------------------------

:ned:`CanMac` maintains Transmit Error Counter (``TEC``) and Receive Error
Counter (``REC``) according to ISO 11898-1 Clause 8.1.4, transitioning between
**Error Active**, **Error Passive**, and **Bus-Off**:

.. graphviz:: figures/can_error_states.dot
   :align: center
   :caption: CAN error confinement state transitions tracked by :ned:`CanMac`.

Bit, stuff, CRC, form, and ACK faults can be injected through :ned:`CanPhy`
using :par:`frameErrorRate`, :par:`faultModel` (``"ber"`` or Gilbert-Elliott
``"burst"``), or deterministic schedules (:par:`errorFrameSchedule`,
:par:`rxErrorFrameSchedule`, :par:`overloadFrameSchedule`).

.. figure:: figures/can_error_confinement_chart.png
   :align: center
   :width: 85%

   Example ``TEC`` and ``REC`` evolution through Error Passive and Bus-Off
   recovery under repeated transmission faults.

.. _ug:sec:can:isotp:

Diagnostic Transport with ISO-TP (ISO 15765-2)
----------------------------------------------

To send messages larger than a single CAN frame (such as UDS diagnostics up to
65,535 bytes), instantiate :ned:`IsoTp` inside :ned:`CanNode` and enable
:par:`useIsoTp` on :ned:`CanApp`. Non-ISO-TP CAN frames continue to pass
transparently through the node.

.. code-block:: ini

   *.tester.isotp.typename = "IsoTp"
   *.tester.isotp.frameFormat = "fbff"
   *.tester.isotp.brs = true
   *.tester.isotp.txDl = 64B
   *.tester.isotp.txCanId = 0x7E0
   *.tester.isotp.rxCanId = 0x7E8
   *.tester.app[0].useIsoTp = true
   *.tester.app[0].payloadLength = 512B

   *.ecu.isotp.typename = "IsoTp"
   *.ecu.isotp.frameFormat = "fbff"
   *.ecu.isotp.txDl = 64B
   *.ecu.isotp.txCanId = 0x7E8
   *.ecu.isotp.rxCanId = 0x7E0

:ned:`IsoTp` supports Normal and Extended addressing (:par:`extendedAddressing`,
:par:`targetAddress`), Flow Control parameters (:par:`blockSize`, :par:`stMin`,
:par:`nWftMax`), padding (:par:`paddingEnabled`, :par:`paddingByte`), and
protocol timers (:par:`nBsTimeout`, :par:`nCrTimeout`).

.. figure:: figures/can_qtenv_isotp_topology.png
   :align: center
   :width: 75%

   Qtenv view of an ISO-TP diagnostic tester and ECU connected via :ned:`CanBus`.

.. _ug:sec:can:results:

Inspection, PCAP Recording, and Statistics
------------------------------------------

In Qtenv, :ned:`CanMac` displays its live error state and counters
(``ACTIVE|PASSIVE|BUS_OFF T:<tec> R:<rec>``) and :ned:`CanBus` displays its
current bus phase (``IDLE|ARB|DATA|ERR|OVL|IFS``).

To record Wireshark-compatible SocketCAN captures, set
``*.ecu*.recordPcap = true`` on :ned:`CanNode`; this automatically configures
:ned:`PcapRecorder` with ``CanSocketCanPcapRecorderHelper``. Key statistics
include arbitration wins/losses, TX queueing delay, retransmissions, ``TEC`` /
``REC`` trajectories, dynamic/fixed stuff-bit counts, per-phase bus utilization
on :ned:`CanBus`, and ISO-TP drop/error counters.
