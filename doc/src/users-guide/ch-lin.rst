.. _ug:cha:lin:

Local Interconnect Network (LIN)
================================

Imagine designing the electronics inside a car's four doors, two heated side
mirrors, rain sensor, sunroof, and interior lighting. None of these devices
need megabits per second or sub-millisecond braking determinism — a window
switch pressed by a human finger is perfectly happy with a 10–20 ms response
time and a 2-byte payload. Putting a differential CAN transceiver and an
accurate quartz crystal oscillator inside every door lock and mirror motor
would add unnecessary dollars and copper weight to every car rolled off the
assembly line.

The **Local Interconnect Network (LIN)** — standardized in the LIN 2.2A
specification and ISO 17987 — solves exactly this problem. It is a single-wire,
19.2 kbit/s, master-slave sub-bus engineered for maximum simplicity and minimum
cost in body electronics. This chapter explains the communication theory that
makes LIN so inexpensive yet predictable, and shows how to model LIN clusters
and schedules in INET. For C++ internals, see
:doc:`/developers-guide/ch-automotive-extensions`.

.. _ug:sec:lin:theory:

Theoretical Foundations of LIN
------------------------------

Single-Wire Physical Layer and Crystal-Free Slaves
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Unlike CAN or Ethernet, which use differential twisted-pair cables, LIN runs
over a **single open-drain wire** pulled up to the vehicle's 12 V battery
voltage (recessive logic ``1`` near ``Vbat``) and pulled toward ground by any
transmitting node (dominant logic ``0`` near ``0 V``). Notice two immediate
physical consequences:

- **Slew-rate limiting and 20 kbit/s cap**: Because an unshielded single wire
  acts like a loop antenna, sharp high-frequency square-wave edges would
  radiate electromagnetic noise into the car's radio receivers. LIN
  transceivers deliberately round their voltage edges (typically 1–3 V/µs) and
  cap the bitrate at **20 kbit/s** (typically **19.2 kbit/s**) to stay cleanly
  within automotive EMC limits.
- **Physical wired-AND behavior**: Just like CAN, any node pulling the line low
  overrides nodes leaving it high — which is how the Master reliably detects
  bit-level corruption when two slaves answer an event-triggered header at the
  same time!

Even more clever is how LIN eliminates the costliest timing component on a
microcontroller board: the **quartz crystal**. A cheap internal RC oscillator
drifts by up to ±14% with temperature and supply voltage — far too inaccurate
for standard UART serial communication, which fails beyond ~2% clock mismatch.
LIN overcomes this by having a single **Master** node (which already has a
precise quartz crystal because it sits on a CAN or Ethernet backbone) begin
every single frame with two synchronization fields:

1. **Sync Break** (at least 13 consecutive dominant bits followed by a 1-bit
   recessive delimiter): Because normal 8N1 UART bytes can never produce more
   than 9 consecutive ``0`` bits (1 start bit + 8 zero data bits), every slave
   unambiguously recognizes the start of a new frame even with a badly drifted
   local clock.
2. **Sync Byte** (``0x55`` = ``01010101`` in LSB-first UART framing): Produces
   five crisp falling edges separated by exactly 2 bit-times each (spanning
   **8 exact bit-times** from the first falling edge to the fifth). Each slave
   captures that interval with its internal timer, divides by 8, and
   immediately re-tunes its UART baud rate to within ±2% for the rest of the
   frame!

.. figure:: figures/lin_sync_and_voltage.png
   :align: center
   :width: 100%

   LIN 12 V single-wire physical signaling (A): EMC slew-rate-limited edges,
   Sync Break, and the five falling edges of Sync Byte ``0x55`` enabling
   crystal-free RC-oscillator slaves to match the Master's quartz bitrate (B).

Master-Slave Frame Anatomy and Timing
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

In LIN, **slaves never speak unless spoken to**. Every frame is split into two
halves across the shared wire:

- **Header** (transmitted exclusively by the Master): Sync Break (14 nominal
  bits including delimiter) + Sync Byte (10 UART bits: start + 8 data + stop)
  + **Protected Identifier (PID)** (10 UART bits) = **34 nominal bits**.
- **Response** (transmitted by whichever Slave — or Master — owns that ID):
  ``n`` data bytes (``1 ≤ n ≤ 8``, 10 UART bits each) + 1 Checksum byte
  (10 UART bits) = **10 × (n + 1) nominal bits**.

.. figure:: figures/lin_topology_and_frame.png
   :align: center
   :width: 100%

   LIN 2.2A single-wire body cluster topology (A), wire-level header/response
   frame format (B), and cyclic schedule execution with automatic collision
   resolution for event-triggered frames (C).

Why is the identifier called a *Protected* ID (PID)? A LIN frame ID is 6 bits
wide (``0..63``, where ``0..59`` carry ordinary signals, ``60`` is the master
diagnostic/go-to-sleep request, and ``61`` is the slave diagnostic response).
The remaining two upper bits of the PID byte carry **two parity bits** (``P0``
and ``P1``) computed as XOR combinations of the 6 ID bits:

.. math::

   P_0 = \text{ID}_0 \oplus \text{ID}_1 \oplus \text{ID}_2 \oplus \text{ID}_4, \qquad
   P_1 = \neg(\text{ID}_1 \oplus \text{ID}_3 \oplus \text{ID}_4 \oplus \text{ID}_5)

If noise flips a bit in the ID, slaves reject the corrupted header instead of
responding in the wrong slot and colliding on the wire.

Similarly, the trailing 8-bit **Checksum** is the bitwise-inverted carry-added
sum (modulo 255 — whenever an addition overflows 8 bits, the carry is folded
back into bit 0) over the data bytes alone (**classic checksum**, mandatory for
diagnostic IDs 60–61 and LIN 1.x compatibility) or over **both the PID and the
data bytes** (**enhanced checksum**, default in LIN 2.x). Including the PID in
the enhanced checksum catches any single-bit corruption in the header that
might somehow slip past parity.

.. admonition:: Worked Wire Example: Computing PID Parity, Enhanced Checksum, and Slot Time

   Suppose a door module publishes 2 bytes ``[0x11, 0x22]`` on frame ID
   ``0x12`` (binary ``010010``, so ``ID0=0, ID1=1, ID2=0, ID3=0, ID4=1, ID5=0``)
   at ``19,200 bit/s``:

   1. **Protected ID (PID)**:

      .. math::

         P_0 = 0 \oplus 1 \oplus 0 \oplus 1 = 0, \qquad
         P_1 = \neg(1 \oplus 0 \oplus 1 \oplus 0) = 1

      Placing ``P0`` in bit 6 and ``P1`` in bit 7 gives
      ``PID = 0b1001_0010 = 0x92``.
   2. **Enhanced Checksum**:
      Add ``0x92 + 0x11 = 0xA3`` (no carry), then ``0xA3 + 0x22 = 0xC5``
      (no carry). Bitwise inverting ``0xC5`` yields ``0x3A`` on the wire.
      (If an intermediate sum ever reaches ``≥ 0x100``, subtract ``0xFF`` —
      i.e., fold the carry back into the LSB — before adding the next byte.)
   3. **Wire Duration & 1.4× Schedule Margin**:

      .. math::

         T_{\text{nominal}} = \frac{34 + 10 \times (2 + 1)}{19{,}200\text{ bit/s}}
                            = \frac{64\text{ bits}}{19{,}200\text{ bit/s}}
                            \approx 3.333\text{ ms}

      The header alone finishes after :math:`34 / 19{,}200 \approx 1.771\text{ ms}`.
      To absorb slave response-space delays, inter-byte gaps, and residual ±2%
      clock jitter, LIN 2.2A requires every scheduled slot to be at least
      :math:`1.4 \times T_{\text{nominal}} \approx 4.67\text{ ms}`, so a 5 ms or
      10 ms schedule slot accommodates the frame with deterministic margin.

Schedule Tables and the Four Frame Types
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Because the Master controls every header, LIN's medium access is completely
**time-triggered and collision-free** in normal operation. The Master loops
through a **schedule table** specifying which header to send in each time slot.
To balance determinism with bandwidth efficiency, LIN defines four slot/frame
behaviors:

1. **Unconditional frames**: The workhorse of LIN. In its assigned slot, the
   Master sends the header and exactly one designated publisher always supplies
   the response. Every other node listening for that ID receives it.
2. **Event-triggered frames**: Polling four doors unconditionally every cycle
   wastes slots when nobody is touching a button. An event-triggered slot lets
   the Master send one shared event header; *only* slaves whose data actually
   changed since their last transmission respond (placing their own
   unconditional PID in data byte 0 so receivers know who answered). If zero
   slaves changed, the slot stays validly silent. If **two or more slaves
   respond simultaneously**, their responses collide — the Master detects the
   collision and automatically switches to a **collision-resolution schedule**
   that polls each member individually before returning to the main table (see
   Panel C of the figure above).
3. **Sporadic frames**: Owned exclusively by the Master (typically for rare
   master-to-slave commands). The Master checks a prioritized list of candidate
   IDs and transmits the first one that has a pending update; if none changed,
   the Master stays silent for the entire slot.
4. **Go-to-sleep and Wakeup**: To avoid draining the parked car's 12 V battery,
   the Master can transmit a **go-to-sleep** command (ID ``60``, classic
   checksum) — or the cluster automatically enters sleep after **4 to 10
   seconds** of bus inactivity. Any node can later wake the sleeping cluster by
   pulling the wire dominant for **250 µs to 5 ms**, after which the Master
   resumes its schedule once slaves become ready.

.. _ug:sec:lin:inet-model:

LIN Modeling in INET
--------------------

INET's LIN implementation is enabled by the ``Lin`` build feature and lives
under ``inet.linklayer.lin``. It models LIN 2.2A parity, classic/enhanced
checksums, exact bit-count wire durations, multi-table XML schedules, event
collision recovery, sporadic priority groups, sleep/inactivity timeouts, and
wakeup pulses:

- :ned:`LinBus`: Combines the single-wire shared bus and the LIN Master
  scheduler. It owns all wire timing, broadcasts each header to every
  connected node, detects missing responses, invalid checksums, or event
  collisions, and broadcasts completed valid frames via its ``linFrame`` signal
  and to all connected :ned:`LinNode` modules.
- :ned:`LinNode`: Models a LIN slave (publisher, event responder, or passive
  monitor when :par:`frameId` is ``-1``). Connects directly to a port of
  :ned:`LinBus` via its :gate:`bus` gate and optionally accepts live fixed-size
  payload replacements via its loose :gate:`dataIn` gate.

Building a LIN Body Cluster
~~~~~~~~~~~~~~~~~~~~~~~~~~~

Connect any number of :ned:`LinNode` instances directly to the vector gate
:gate:`port` of a :ned:`LinBus` module:

.. code-block:: ned

   network BodyLinCluster
   {
       submodules:
           master: LinBus {
               @display("p=120,120;i=automotive/realistic/controller");
           }
           door: LinNode {
               @display("p=280,80;i=automotive/realistic/door");
           }
           mirror: LinNode {
               @display("p=280,160;i=automotive/realistic/mirror");
           }
           monitor: LinNode {
               @display("p=420,120;i=automotive/realistic/monitor");
           }
       connections:
           door.bus <--> master.port++;
           mirror.bus <--> master.port++;
           monitor.bus <--> master.port++;
   }

For a simple uniform schedule, configure :par:`frameIds`, :par:`dataLengths`,
and :par:`slotDuration` directly in ``omnetpp.ini``:

.. code-block:: ini

   *.master.bitrate = 19200bps
   *.master.slotDuration = 10ms
   *.master.frameIds = [0x12, 0x23]
   *.master.dataLengths = [2, 4]

   *.door.frameId = 0x12
   *.door.data = [0x11, 0x22]
   *.mirror.frameId = 0x23
   *.mirror.data = [0xA1, 0xB2, 0xC3, 0xD4]
   *.monitor.frameId = -1

XML Schedule Tables, Event Collisions, and Sleep/Wake
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

For realistic body clusters with variable slot durations, event-triggered
polling, sporadic master updates, and sleep transitions, pass an XML document
to :par:`schedule` on :ned:`LinBus`:

.. code-block:: xml

   <lin>
     <frame id="18" length="2"/>
     <frame id="19" length="2"/>
     <frame id="21" length="3"/>
     <frame id="32" length="2"/>
     <frame id="8"  length="2"/>

     <schedule name="normal">
       <event id="32" duration="6ms" resolve="doorResolve"/>
       <sporadic duration="6ms" frames="8"/>
       <slot id="21" duration="8ms"/>
     </schedule>

     <schedule name="doorResolve">
       <slot id="18" duration="5ms"/>
       <slot id="19" duration="7ms"/>
     </schedule>

     <schedule name="park">
       <sleep duration="10ms"/>
     </schedule>
   </lin>

Key schedule behaviors to keep in mind:

- **Validation**: :ned:`LinBus` enforces that every XML slot exceeds both the
  modeled frame duration (including :par:`responseDelay`) and the LIN 2.2A
  :math:`1.4 \times T_{\text{nominal}}` bound, and verifies that every event
  member appears in its ``resolve`` table.
- **Event publishers**: Configure :par:`eventId` (and optionally
  :par:`initiallyUpdated = true`) on each participating :ned:`LinNode`. The
  node automatically populates byte 0 with its own unconditional PID.
- **Timestamped signal updates**: Use :par:`dataUpdates` on :ned:`LinNode` (or
  :par:`masterUpdates` on :ned:`LinBus` for sporadic frames) to inject
  time-varying payloads, e.g. ``[{time: 5ms, data: [1, 2]}]``.
- **Runtime schedule switching**: :par:`activeSchedule` is mutable and can be
  changed via :ned:`ScenarioManager` at runtime; switches take effect cleanly
  at the next slot boundary.
- **Sleep and wakeup**: Either schedule a ``<sleep/>`` slot or allow
  :par:`inactivityTimeout` (4–10 s) to elapse without bus activity. Any node
  can wake the cluster at :par:`wakeTime` with a dominant pulse of
  :par:`wakeDuration` (250 µs – 5 ms), followed by :par:`wakeDelay` readiness
  time before the Master restarts its schedule.

.. _ug:sec:lin:faults-and-ldf:

Fault Injection, Signal Packing (LDF), and Diagnostics
------------------------------------------------------

To test receiver resilience and master fault counters, :ned:`LinNode` provides
two built-in fault controls:

- :par:`suppressResponse = true`: Simulates an unplugged or powered-off slave.
  :ned:`LinBus` records ``linMissingResponse`` at the end of the unanswered
  slot while all other slots remain undisturbed.
- :par:`corruptChecksum = true`: Flips the least-significant bit of every
  transmitted checksum. :ned:`LinBus` rejects the frame and emits
  ``linInvalidResponse`` without delivering corrupt bytes to subscribers.

For physical signal encoding from industry **LIN Description Files (LDF)**,
INET ships ``python/inet/automotive/ldf.py``, which translates physical units
into LIN byte layouts (filling unused bits with ``1`` per LIN 2.2A convention).
See :doc:`ch-automotive-platform` for signal database workflows and how LIN
body clusters also generate background CPU load on automotive gateways.

Key statistics on :ned:`LinBus` include ``linHeader``, ``linFrame``,
``linMissingResponse``, ``linInvalidResponse``, ``linCollision``, and
``linSleeping``; each :ned:`LinNode` records ``linFrameReceived``. In Qtenv,
enabling :ned:`AutomotiveBusCanvasVisualizer` with ``busType = "LIN"`` displays
live header/response status and highlights the active header source.

.. _ug:sec:lin:next:

Where to Go Next
----------------

.. admonition:: Chapter Check — Make Sure You Can Explain

   1. How do the **Sync Break** (≥ 13 dominant bits) and **Sync Byte
      (``0x55``)** let a slave ECU operate reliably with a ±14% drifting RC
      oscillator and zero quartz crystal?
   2. Why does LIN cap its bitrate at 20 kbit/s and require every schedule slot
      to be at least :math:`1.4 \times T_{\text{nominal}}`?
   3. What happens on the wire when two door ECUs reply to the same
      **event-triggered** header simultaneously, and how does the Master
      recover without dropping either button press?

LIN achieves extraordinary simplicity and low cost by giving one Master total
control over a 19.2 kbit/s wire. However, when a brake-pedal sensor or engine
knock detector needs to announce an urgent event *immediately* — without
waiting for a slow polling table — and at bitrates 25× to 1,000× faster than
LIN, vehicles turn to **Controller Area Network (CAN)**. Continue to
:doc:`ch-can`.
