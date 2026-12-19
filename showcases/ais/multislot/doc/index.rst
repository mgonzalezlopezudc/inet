When One AIS Slot Is Too Small
==============================

Suppose one vessel needs to broadcast a short application record while another
wants to send a hundred bytes. If four isolated slots are free on the channel,
can the second ship transmit right away? The answer depends on how AIS frames
bits onto the air interface and whether free slots appear contiguously. This
showcase follows AIS binary broadcast Message 8 from application submission to
remote reception to show how payload length translates into multi-slot
airtime.

.. figure:: multislot.svg
   :width: 100%
   :alt: A 40-byte message spans two slots and a 100-byte message spans four. Four isolated slots cannot carry the longer burst.

   Colored spans indicate occupied slot intervals, although the physical radio
   burst can finish before the final slot boundary. The bottom row illustrates
   a fragmented schedule where half the channel is free yet no multi-slot burst
   can fit.

.. video:: multislot-packets.mp4
   :width: 100%
   :align: center

   ``BinaryBroadcastFatdma``, run 0. One 100-byte payload occupies four
   consecutive slots. The radio sends a single burst lasting about 96 ms.

A bit budget with overhead
--------------------------

AIS transmits over VHF using GMSK at :math:`9{,}600\;\text{bit/s}`. Across a
single :math:`26.667\;\text{ms}` slot, that rate yields exactly

.. math::

   N_{\text{slot}} = 9{,}600\;\text{bit/s} \times \frac{60\;\text{s}}{2{,}250} = 256\;\text{bit periods}.

Before adding source MMSI, application identifiers, HDLC flags, CRC, training
sequence, or guard time, a 40-byte payload already requires 320 bits and a
100-byte payload requires 800 bits. Dividing by 256 and rounding up gives a
lower bound of

.. math::

   \left\lceil \frac{320}{256} \right\rceil = 2\;\text{slots} \qquad \text{and} \qquad
   \left\lceil \frac{800}{256} \right\rceil = 4\;\text{slots},

respectively. Those lower bounds match the two bursts measured below, though
payload length alone never fixes exact airtime: HDLC bit-stuffing inserts an
extra zero after every five consecutive ones, so a different bit pattern can
push a borderline message into an additional slot.

Crucially, a multi-slot Message 8 is transmitted as one continuous radio burst
and decoded as a single unit—unlike four separate single-slot messages that
could each succeed or fail independently. In the alternating schedule at the
bottom of the figure, 50% of the slots are idle, yet the longest contiguous
run is a single slot, leaving zero capacity for either a two-slot or four-slot
broadcast.

Begin with a short message
--------------------------

Run the four broadcast configurations from ``examples/ais`` with their default
seed set and simulation time limits. Note that ``BinaryBroadcastItdma`` runs
to 4,632 simulated seconds so that the binary submission lands right next to a
scheduled Class B position report.

.. code-block:: sh

   for c in BinaryBroadcast BinaryBroadcastRatdma BinaryBroadcastFatdma BinaryBroadcastItdma; do
       inet --release -u Cmdenv -c "$c" -r 0 --cmdenv-express-mode=false \
           '--cmdenv-log-prefix=[%t|%m] ' --cmdenv-log-level=warn \
           '--**.app.cmdenv-log-level=info' > "$c.log"
       grep 'Message 8' "$c.log"
   done

In ``BinaryBroadcast.log``, locate the three submissions at 132, 137, and
146 s originating from two vessels and the shore base station. Because
multiple listening stations log the same decoded payload, group unique
broadcasts by sender and submission before comparing them against receiver
counts—and remember that request number 1 is numbered locally at each sender.

Measure a single burst
----------------------

In the three longer-payload configurations, every application byte is the
ASCII character ``A``, logged in hexadecimal as ``41``; counting hex pairs
after ``data`` confirms the payload size. Each receiving application also
reports the source MMSI, carrier frequency, designated area code (DAC), and
function identifier (FI), the last two of which identify the binary
application format.

.. list-table::
   :header-rows: 1

   * - Access
     - Bytes
     - Start (s)
     - Radio end (s)
     - Receiver
   * - RATDMA
     - 40
     - 132.160000
     - 132.205833
     - Shore
   * - FATDMA
     - 100
     - 121.653333
     - 121.749167
     - Ship 0
   * - ITDMA
     - 40
     - 4627.813333
     - 4627.859167
     - Shore

Subtracting the start time from the radio end time shows that each 40-byte
burst occupies about 45.83 ms of air time inside its 53.33 ms two-slot
allocation, while the 100-byte burst occupies about 95.83 ms inside its
106.67 ms four-slot allocation. Receive timestamps in the log add a few
microseconds of propagation delay; the same radio durations are also tabulated
in ``examples/ais/README.md``.

Return to :doc:`../../access/doc/index` and compare the RATDMA and ITDMA
40-byte cases side by side: nearly identical on-air burst durations can hide
dramatically different waiting times before the MAC gains access to the
channel.
