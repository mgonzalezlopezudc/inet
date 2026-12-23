.. _ug:cha:can:

Controller Area Network (CAN) and ISO-TP
========================================

If LIN is the nervous system's fingertips (cheap, slow, polled), then the
**Controller Area Network (CAN)** is the workhorse backbone that transformed
automotive engineering in the late 1980s. Before CAN, adding a new feature to
a car meant stringing dedicated point-to-point copper wires between every pair
of ECUs. Robert Bosch GmbH solved that wiring explosion with a deceptively
brilliant idea: connect every ECU to a single **differential twisted pair**
where messages are addressed by **what they mean** (not who sent them), and
let the physical voltages themselves resolve simultaneous transmissions
*without destroying a single bit of the winning frame*.

Today, ISO 11898-1:2024 spans three backward-aware generations — **Classical
CAN**, **CAN FD**, and **CAN XL** — paired with **ISO-TP (ISO 15765-2)** for
multi-kilobyte diagnostics. This chapter explains the communication theory
behind CAN's physical bus, bitwise arbitration, bit-stuffing jitter, fault
confinement, and diagnostic transport, and shows how to build and analyze CAN
networks in INET. For C++ internals, state machines, and extension hooks, see
:doc:`/developers-guide/ch-can`.

.. _ug:sec:can:theory:

Theoretical Foundations of CAN
------------------------------

Content-Based Broadcast Addressing
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

In Ethernet or IP networks, every packet carries a *source address* and a
*destination address*. CAN takes the opposite approach: **message-oriented
broadcast addressing**. Every frame carries a **CAN Identifier (ID)** that
describes the *content* of the data — for instance, ``0x080`` might mean
*"wheel brake pressure"* and ``0x100`` might mean *"engine RPM"*.

When the Brake ECU transmits ``0x080``, every other ECU on the bus receives
the electrical signal simultaneously. Each receiving controller runs a fast
hardware **acceptance filter** against the ID and keeps only the messages its
application cares about. Adding a new telemetry logger or stability controller
requires **zero changes** to existing senders — the new node simply plugs into
the twisted pair and subscribes to the relevant IDs.

Wired-AND Physics and Non-Destructive CSMA/CR Arbitration
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Standard half-duplex Ethernet (CSMA/CD) suffers a painful flaw under load: if
two nodes transmit at the same instant, their voltages collide into garbage,
both frames are destroyed, and both nodes back off randomly. CAN eliminates
collision loss altogether through **Carrier Sense Multiple Access with
Collision Resolution (CSMA/CR)**.

Physically, a CAN bus is a twisted pair (``CAN_H`` and ``CAN_L``) terminated at
both ends with **120 Ω** resistors to suppress reflections. Differential
signaling cancels external electromagnetic noise because interference induces
nearly identical voltages on both wires while the receiver reads only their
difference :math:`V_{\text{diff}} = V_{\text{CAN\_H}} - V_{\text{CAN\_L}}`:

- **Recessive bit (logic ``1``)**: Transceivers release the bus; resistors hold
  ``CAN_H`` and ``CAN_L`` together (:math:`V_{\text{diff}} \approx 0\text{ V}`).
- **Dominant bit (logic ``0``)**: Any transceiver actively drives ``CAN_H``
  high (~3.5 V) and ``CAN_L`` low (~1.5 V), creating
  :math:`V_{\text{diff}} \approx 2\text{ V}`.

Because any single dominant driver overrides any number of recessive nodes, the
bus behaves electrically as a **wired-AND** gate: ``0 AND 1 = 0``.

Now watch what happens when three ECUs start transmitting simultaneously on an
idle bus (starting with a dominant Start-of-Frame bit ``SOF = 0``), sending
their 11-bit CAN IDs **most-significant bit (MSB) first** while continuously
monitoring the actual voltage on the wire:

.. figure:: figures/can_arbitration_and_generations.png
   :align: center
   :width: 100%

   Top (A): Step-by-step CSMA/CR bitwise arbitration duel among Brake
   (``0x080``), Powertrain (``0x100``), and Body (``0x200``) ECUs. Bottom (B):
   Evolution of frame structure and bitrates from Classical CAN to CAN FD and
   CAN XL.

- At bit **ID9**, the Body ECU (``0x200`` = ``010 0000 0000``) tries to send a
  recessive ``1``, while Brake and Powertrain drive a dominant ``0``. Body
  reads back ``0 ≠ 1``, realizes a higher-priority message is on the wire, and
  **immediately withdraws into receive mode**.
- At bit **ID8**, the Powertrain ECU (``0x100`` = ``001 0000 0000``) sends
  ``1`` while Brake sends ``0``. Powertrain reads back ``0 ≠ 1`` and withdraws.
- The Brake ECU (``0x080`` = ``000 1000 0000``) never even notices the
  contention! Its bits were never corrupted, zero airtime was wasted, and the
  losing nodes automatically re-arbitrate once the current frame finishes.

**Two crucial consequences follow immediately:**

1. **Numerically smaller CAN ID = higher priority** (because leading ``0``
   bits are dominant). Safety-critical messages are always assigned the lowest
   IDs.
2. **Arbitration requires propagation round-trip within one bit time**: Every
   node must see every other node's bit before the **Sample Point** of that
   same bit. Internally, every CAN controller divides one bit time into
   integer **Time Quanta (TQ)** partitioned into four segments —
   **Sync_Seg** (1 TQ for edge synchronization), **Prop_Seg** (compensating for
   two-way wire propagation delay :math:`2\tau_{\text{prop}}` plus transceiver
   delays), **Phase_Seg1**, and **Phase_Seg2** (which can stretch or shrink by
   the Synchronization Jump Width ``SJW`` to track clock drift, placing the
   Sample Point around 75–87.5% of the bit). Because copper propagates signals
   at roughly **5 ns/m**, at **1 Mbit/s** (1 µs bit time) the maximum bus
   length is capped at **~40 meters** (~100 m at 500 kbit/s) — you simply
   cannot beat the speed of light on copper!

Bit-Stuffing, Clock Recovery, and Payload-Dependent Jitter
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

CAN has no separate clock wire; receivers synchronize their internal bit-timing
state machines to the signal edges on the bus. What if a payload contains
64 consecutive zeros? Without edges, receivers' clocks would drift apart and
miscount the bits.

Classical CAN and CAN FD solve this using **dynamic bit-stuffing**: whenever a
transmitter emits **5 identical consecutive bits** (``00000`` or ``11111``) in
the arbitration, control, or data fields, it automatically inserts one
complementary **stuff bit** (which receivers strip back out).

Notice the subtle real-time side effect: **the exact wire duration of a frame
now depends on its payload bytes!** At 500 kbit/s, an 8-byte Classical CAN
frame carrying ``0x00 0x00 ...`` can expand to **135 bits (270 µs)** due to
worst-case stuffing, whereas the *exact same* 8-byte frame carrying alternating
bits ``0xAA 0xAA ...`` takes only **111 bits (222 µs)** — a **48 µs (~22%)
swing** caused purely by the data values! That content-dependent duration
change is a classic source of **jitter** in CAN real-time response-time
analysis — and it is one of the exact reasons **CAN XL** replaced dynamic
stuffing with **fixed stuff bits** (inserted at regular 10-bit intervals
regardless of payload content), achieving **zero payload-dependent jitter**.

.. figure:: figures/can_bit_timing_and_stuffing.png
   :align: center
   :width: 100%

   Physical-layer foundations of CAN: (A) differential ``CAN_H``/``CAN_L``
   canceling common-mode EMI spikes, (B) the four bit-timing segments linking
   cable propagation delay to the 1 Mbit/s length limit, and (C) dynamic
   bit-stuffing jitter (``0x00`` vs. ``0xAA``) eliminated by CAN XL fixed
   stuffing.

.. _ug:sec:can:generations:

Evolution of CAN Generations: Classical CAN, CAN FD, and CAN XL
---------------------------------------------------------------

As vehicles grew more data-hungry, ISO 11898-1 evolved in three steps while
preserving the core wired-AND arbitration concept:

1. **Classical CAN (1986 / ISO 11898-1)**: Single nominal bitrate (typically
   125–500 kbit/s, up to 1 Mbit/s), **0–8 byte** payloads, 11-bit Base
   (``cbff``) or 29-bit Extended (``ceff``) identifiers, and Remote
   Transmission Request (**RTR**) frames for on-demand polling. Practical
   goodput tops out around ~280 kbit/s at 500 kbit/s nominal rate.
2. **CAN FD — Flexible Data-Rate (2012)**: Realizes that the speed-of-light
   propagation constraint *only applies during arbitration* (when multiple ECUs
   talk simultaneously). Once a single winner controls the bus, CAN FD sets the
   **Bit Rate Switch (BRS)** bit and shifts gears to a faster **data-phase
   bitrate** (typically **2–5 Mbit/s**, up to 8 Mbit/s) while expanding
   payloads up to **64 bytes** (via a non-linear Data Length Code: 0–8, 12, 16,
   20, 24, 32, 48, 64 B). It also adds the **Error State Indicator (ESI)** flag
   and fixed stuff bits inside its stronger 17-/21-bit CRC.
3. **CAN XL — Extended Data-Field Length (ISO 11898-1:2024)**: Bridges the gap
   toward Automotive Ethernet with **1–2048 byte** payloads (big enough to
   tunnel an entire 1500-byte Ethernet/IP packet!) at **10–20 Mbit/s** in the
   data phase. Crucially, CAN XL cleanly **separates priority from
   addressing**: the 11-bit ID controls *priority only*, while an 8-bit Service
   Data Unit Type (**SDT**), an 8-bit Virtual CAN Network ID (**VCID** for up
   to 256 logical virtual buses on one wire), and a 32-bit Acceptance Field
   (**AF**) handle addressing and higher-layer multiplexing. Protected by a
   13-bit Preamble CRC and 32-bit Frame CRC with **fixed stuff bits only**.

.. list-table:: Comparison of supported CAN frame formats in INET
   :header-rows: 1
   :widths: 18 14 14 22 32

   * - Format
     - :par:`frameFormat`
     - Payload
     - Bitrate
     - Key capabilities
   * - Classical CAN
     - ``"cbff"``, ``"ceff"``
     - 0–8 B
     - Single (:par:`nominalBitrate`)
     - 11-bit or 29-bit ID, Remote Frames (``RTR``), dynamic 5-bit stuffing
   * - CAN FD
     - ``"fbff"``, ``"feff"``
     - 0–64 B
     - Dual with :par:`brs` (:par:`fdDataBitrate`)
     - Non-linear DLC, Error State Indicator (``ESI``), dynamic data + fixed CRC stuffing
   * - CAN XL
     - ``"xl"``
     - 1–2048 B
     - Dual (:par:`xlDataBitrate`)
     - 11-bit Priority ID, 8-bit ``VCID``, ``SDT``, 32-bit ``AF``, fixed stuffing only (zero payload jitter)

.. figure:: figures/can_frame_and_j1939.png
   :align: center
   :width: 100%

   Top (A): Wire-level CAN FD dual-bitrate frame anatomy (showing where ``BRS``
   shifts up to the fast data phase and how a 6-dominant-bit Active Error Flag
   aborts a corrupted frame mid-flight). Bottom (B): How heavy vehicles pack
   Priority, 18-bit PGN, and Source Address into a 29-bit SAE J1939 Extended
   CAN ID.

.. _ug:sec:can:overview:

INET's CAN and ISO-TP Architecture
----------------------------------

INET's CAN model implements ISO 11898-1:2024 link-layer and physical-layer
semantics at **event-driven frame granularity** — avoiding the huge CPU cost of
simulating individual bit transitions while still computing exact MSB-first
CSMA/CR arbitration priority, exact bitstream stuffing and CRC durations,
dual-bitrate timing, and full ISO 11898-1 error confinement. The companion
ISO-TP module implements ISO 15765-2:2024 segmentation, reassembly, and flow
control over Classical CAN, CAN FD, and CAN XL.

Both the ``Can`` and ``IsoTp`` project features are enabled by default. Key
modules include:

- :ned:`CanNode`: an ECU compound node combining applications (:ned:`CanApp`,
  :ned:`CanSignalApp`, :ned:`CanDataApp`, :ned:`J1939App`,
  :ned:`UdsReadDataApp`), an optional :ned:`IsoTp` transport layer, one or more
  :ned:`CanInterface` modules, and optional SocketCAN :ned:`PcapRecorder`.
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

.. figure:: figures/can_architecture.png
   :align: center
   :width: 100%

   Structure of an INET :ned:`CanNode` connected alongside peer ECUs, a
   diagnostic tester, and a bus sniffer on a shared wired-AND :ned:`CanBus`.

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
           brakeEcu: CanNode {
               @display("p=120,80;i=automotive/realistic/ecu");
           }
           powertrainEcu: CanNode {
               @display("p=320,80;i=automotive/realistic/ecu");
           }
       connections:
           brakeEcu.cang[0] <--> bus.port++;
           powertrainEcu.cang[0] <--> bus.port++;
   }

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

Priority Arbitration, Non-Preemptive Blocking, and Bit-Stuffing
---------------------------------------------------------------

Both the transmit queue (:ned:`PacketQueue` using ``CanIdPacketComparator``)
and :ned:`CanBus` compare exact MSB-first on-wire arbitration bit sequences,
where dominant ``0`` beats recessive ``1``. For the exact same 11-bit base
identifier, wire-level control bits produce the deterministic precedence order:
**Classical Data > CAN FD > CAN XL > Classical Remote (``RTR``) > Extended ID
(``IDE = 1``)**.

**Non-preemptive blocking and real-time Response-Time Analysis (RTA)**: Once
any ECU wins arbitration and enters its data phase, transmission is
**non-preemptive** — even if an urgent Brake frame arrives 1 µs later, it must
wait for the currently transmitting lower-priority frame (plus the 3-bit
intermission) to finish before contending in the next arbitration round. In
classic CAN schedulability theory (Tindell / Davis), the worst-case response
time :math:`R_i` of message :math:`i` is the sum of three intuitive terms:

.. math::

   R_i = B_i + \sum_{j \in \text{hp}(i)} \left\lceil \frac{w_i + \tau_{\text{bit}}}{T_j} \right\rceil C_j + C_i

where :math:`B_i = \max_{k \in \text{lp}(i)} C_k` is the **blocking time** of
the single longest lower-priority frame on the bus, the sum captures
**interference** from all higher-priority periodic frames :math:`\text{hp}(i)`,
and :math:`C_i` is the frame's own worst-case wire duration.

.. admonition:: Worked Blocking Insight: Mixing Classical CAN and 2048-Byte CAN XL

   On a 500 kbit/s Classical CAN bus, the longest 8-byte lower-priority frame
   adds at most :math:`B_i \approx 270\text{ }\mu\text{s}` of blocking to the
   highest-priority Brake frame. Now place a single **2,048-byte CAN XL** frame
   onto that same shared wire: even at a 10 Mbit/s data bitrate, its ~18,000
   stuffed data bits still hold the wire for **~1.8 ms**! That is why CAN XL
   data bitrates of 10–20 Mbit/s (or dedicated backbone buses) are essential
   whenever large payloads coexist with tight 1–5 ms control loops.

**Latest-value mailboxes vs. FIFO/priority queues**: Real automotive ECUs
often use fixed hardware transmit mailboxes where a newer sensor reading simply
*overwrites* an older unsent reading of the same CAN ID instead of piling up
stale backlog. Replace the interface queue with :ned:`CanLatestValueQueue` to
model mailbox semantics:

.. code-block:: ini

   *.ecu*.can[0].queue.typename = "CanLatestValueQueue"

**Controlling bit-stuffing and timing checks**: :ned:`CanPhy`'s
:par:`stuffingMode` lets you switch cleanly between:

- ``"exact"``: builds the true bitstream, computes the exact CRC, and counts
  every dynamic and fixed stuff bit (captures real payload-dependent jitter).
- ``"average"`` or ``"worst-case"``: fast analytical estimates useful for
  bounding studies.
- ``"none"``: omits dynamic stuff bits while retaining mandatory fixed stuff
  bits.

Optional analytical timing validation (time quanta, sample point, oscillator
tolerance, and propagation delay) can be enabled via
:par:`enableBitTimingCheck` on :ned:`CanPhy` and
:par:`enablePropagationDelay` on :ned:`CanBus`.

.. _ug:sec:can:filtering:

Hardware Acceptance Filtering, RTR, and One-Shot Mode
-----------------------------------------------------

Each :ned:`CanMac` implements hardware acceptance filtering via
:par:`acceptanceFilter` (comma- or semicolon-separated rules; empty means
promiscuous):

- Classical and CAN FD rules use ``id/mask`` (omitting ``/mask`` implies an
  exact match; ``1`` bits in the mask must match).
- CAN XL rules extend this with Virtual Channel ID and Acceptance Field masks:
  ``id/mask@vcid/vcidMask:af/afMask``.

.. code-block:: ini

   *.ecu2.can[0].mac.acceptanceFilter = "0x110/0x7FF, 0x200/0x7F0"
   *.ecu3.can[0].mac.acceptanceFilter = "0x100/0x7FF@0x02/0xFF:0x00001000/0xFFFFFFFF"

For Classical CAN on-demand polling, set :par:`rtr` to ``true`` on the
requesting :ned:`CanApp` and :par:`autoReplyRtr` to ``true`` on the responding
:ned:`CanApp`. Normally, a CAN controller retries indefinitely after
transmission or ACK errors; in time-sensitive or diagnostic scenarios where
stale retries are unwanted, set :par:`oneShotMode` to ``true`` on :ned:`CanMac`
(note: one-shot suppresses error retries while still re-arbitrating after a
normal arbitration loss).

.. _ug:sec:can:errors:

Error Detection, Fault Confinement, and Fault Injection
-------------------------------------------------------

Because every ECU listens to the bus simultaneously, CAN achieves remarkably
strong error detection through five complementary mechanisms: **bit
monitoring** (sender checks every bit it drives), **bit-stuffing rule check**
(6 identical bits in a row is a violation), **CRC verification**, **frame form
check** (fixed delimiters must be recessive), and **ACK slot check** (at least
one healthy receiver must pull the ACK slot dominant — which is also why a lone
CAN node wired to nothing on a lab bench sees continuous ACK errors and climbs
to Error Passive, though ISO 11898-1 explicitly exempts ACK errors while Error
Passive from incrementing ``TEC`` into Bus-Off!).

When an ECU detects an error, it immediately aborts the corrupted frame by
driving an **Error Flag** onto the bus so no node accepts bad data. Yet this
creates an obvious hazard: what if a single broken transceiver constantly
misreads the wire and blasts Error Flags forever?

ISO 11898-1 solves this through **Fault Confinement** (Clause 8.1.4). Every
:ned:`CanMac` maintains a **Transmit Error Counter (``TEC``)** and **Receive
Error Counter (``REC``)** with asymmetric weights (**+8** on TX error vs **−1**
on TX success; **+1** on RX error vs **−1** on RX success). A node with a
persistent local fault rapidly climbs from **Error Active** to **Error
Passive** (where its passive recessive flags can no longer disrupt healthy
peers!) and finally to **Bus-Off** (``TEC > 255``), completely disconnecting
itself from the wire after just 32 consecutive failures:

.. figure:: figures/can_error_states.png
   :align: center
   :width: 100%

   ISO 11898-1 fault confinement state machine tracked by :ned:`CanMac`,
   showing how asymmetric error counters quarantine a faulty ECU before it can
   cripple healthy peers.

In INET, you can inject bit, stuff, CRC, form, and ACK faults directly through
:ned:`CanPhy` using :par:`frameErrorRate`, :par:`faultModel` (``"ber"`` or
Gilbert-Elliott ``"burst"``), or deterministic schedules
(:par:`errorFrameSchedule`, :par:`rxErrorFrameSchedule`,
:par:`overloadFrameSchedule`).

.. figure:: figures/can_error_confinement_chart.png
   :align: center
   :width: 88%

   Measured ``TEC`` and ``REC`` trajectories in INET through Error Passive
   (``TEC = 128``), Bus-Off isolation (``TEC > 255``), and automatic recovery
   after observing ``128 × 11`` consecutive recessive bits.

.. _ug:sec:can:isotp:

Diagnostic Transport with ISO-TP (ISO 15765-2) and Higher-Layer Profiles
------------------------------------------------------------------------

Classical CAN carries only 8 bytes per frame (and CAN FD 64 bytes), yet a
mechanic's OBD-II diagnostic tester routinely needs to read a 17-byte Vehicle
Identification Number (VIN), dump hundreds of bytes of fault codes, or flash a
multi-kilobyte ECU firmware image using **Unified Diagnostic Services (UDS,
ISO 14229)**.

**ISO-TP (ISO 15765-2)** bridges that gap by providing segmentation,
reassembly, and receiver-driven flow control for messages up to **65,535 bytes**
over Classical CAN, CAN FD, or CAN XL:

.. figure:: figures/can_isotp_sequence.png
   :align: center
   :width: 100%

   ISO-TP (ISO 15765-2) diagnostic exchange between an OBD-II tester
   (``0x7E0``) and an Engine ECU (``0x7E8``): Single Frame (A) vs. segmented
   Multi-Frame transfer with Flow Control pacing (B).

- **Single Frame (SF)**: Used when the entire message fits in one CAN frame
  (≤ 7 B in Classical CAN, ≤ 62 B in 64-byte CAN FD) — for example, reading a
  2-byte Engine RPM Data Identifier (``0x22 F4 0C`` → 5-byte response
  ``0x62 F4 0C 1A F8``, Panel A above).
- **Multi-Frame (FF → FC → CF)**: Automatically invoked for any larger payload
  — from a 17-byte VIN (20 bytes with its 3-byte UDS header, requiring FF + FC
  + 2 CFs on Classical CAN) up to a 512-byte fault-code dump or multi-kilobyte
  firmware image (Panel B above). The sender transmits a **First Frame (FF)**
  declaring the total byte length and starts its ``N_Bs`` timer. The receiver
  replies with a **Flow Control (FC)** frame specifying Flow Status
  (``CTS`` = Clear-to-Send, ``WAIT``, or ``OVFLW``), **Block Size (``BS``)**
  (how many frames may arrive before the next FC), and **Minimum Separation
  Time (``STmin``)** so a fast tester cannot overrun a small ECU's RAM buffer.
  The sender then paces **Consecutive Frames (CF)** with wrapping 4-bit
  sequence numbers ``0..15`` while the receiver guards against lost frames with
  its ``N_Cr`` timeout.

To use ISO-TP in INET, instantiate :ned:`IsoTp` inside :ned:`CanNode` and set
:par:`useIsoTp = true` on :ned:`CanApp` (ordinary non-ISO-TP CAN frames still
pass through untouched):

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

Beyond raw :ned:`CanApp` traffic, INET includes three specialized higher-layer
CAN applications:

- :ned:`UdsReadDataApp`: Implements a UDS ``ReadDataByIdentifier`` (service
  ``0x22`` / positive response ``0x62``) client or fixed-value server over
  :ned:`IsoTp`.
- :ned:`J1939App`: Encodes **SAE J1939** 29-bit extended identifiers — packing
  a 3-bit Priority, an 18-bit Parameter Group Number (``pgn``, split into
  PDU Format / PDU Specific for peer-to-peer PDU1 or broadcast PDU2 messages),
  and an 8-bit Source Address — widely used in commercial trucks, buses, and
  agricultural/off-highway machinery.
- :ned:`CanSignalApp` (and :ned:`CanDataApp`): Packs and decodes physical
  vehicle signals (e.g., speed in km/h, coolant temperature in °C) using
  ``raw * factor + offset`` bit layouts imported directly from industry
  **.dbc** databases via ``python/inet/automotive/dbc.py`` (detailed in
  :doc:`ch-automotive-platform`).

.. _ug:sec:can:results:

Inspection, PCAP Recording, and Statistics
------------------------------------------

In Qtenv, :ned:`CanMac` displays its live error state and counters
(``ACTIVE|PASSIVE|BUS_OFF T:<tec> R:<rec>``) and :ned:`CanBus` displays its
current bus phase (``IDLE|ARB|DATA|ERR|OVL|IFS``). You can also attach
:ned:`AutomotiveBusCanvasVisualizer` (``busType = "CAN"``) to overlay live
arbitration bids, wins, losses, and latest transmitted/received IDs directly on
the 2D network canvas.

To record Wireshark-compatible SocketCAN captures (``DLT 227``), set
``*.ecu*.recordPcap = true`` on :ned:`CanNode`; this automatically configures
:ned:`PcapRecorder` with ``CanSocketCanPcapRecorderHelper``. Key statistics
include arbitration wins/losses, TX queueing delay, retransmissions, ``TEC`` /
``REC`` trajectories, dynamic/fixed stuff-bit counts, per-phase bus utilization
on :ned:`CanBus`, and ISO-TP drop/error counters.

.. _ug:sec:can:next:

Where to Go Next
----------------

.. admonition:: Chapter Check — Make Sure You Can Explain

   1. Why does a numerically *smaller* CAN ID always win arbitration — and why
      does the speed of light on copper cap Classical CAN arbitration at ~40 m
      for 1 Mbit/s?
   2. Why can two 8-byte Classical CAN frames carrying different payloads
      (``0x00`` vs. ``0xAA``) differ in wire duration by ~22%, and how does
      **CAN XL** eliminate that jitter?
   3. How do CAN's asymmetric ``TEC``/``REC`` rules (+8 vs. −1) quarantine a
      "babbling idiot" ECU after 32 failures while letting transient EMI
      glitches heal gracefully?
   4. Why does a 17-byte VIN diagnostic read require ISO-TP **Multi-Frame**
      flow control (``FF → FC → CF``) on Classical CAN, whereas a 2-byte Engine
      RPM read fits in a **Single Frame**?

CAN's event-driven arbitration is remarkably elegant, yet it still has three
fundamental limits for safety-critical **x-by-wire** systems (such as
steer-by-wire or redundant brake-by-wire): non-preemptive blocking and
arbitration contention introduce jitter; a single twisted pair offers no
built-in channel redundancy; and ECUs share no global synchronized clock.
Chapter :doc:`ch-flexray` introduces **FlexRay**, which was engineered from the
ground up to overcome all three limits.
