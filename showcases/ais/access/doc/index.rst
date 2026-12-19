How Ships Reserve Radio Time
============================

Imagine two vessels that both have a message ready to transmit, while a third
vessel has already announced when it intends to speak next. Sensing an idle
channel right now tells the first two stations almost nothing about what will
happen a few hundred milliseconds from now. Rather than relying solely on
listen-before-talk, the Automatic Identification System (AIS) organizes VHF
time into a shared schedule and lets every station build a local map of future
slot reservations from the broadcasts it decodes. This showcase follows a
binary broadcast (Message 8) through three distinct AIS channel-access
mechanisms to see how stations claim radio time—and how those choices shape
transmission delay.

.. figure:: access.svg
   :width: 100%
   :alt: Three slot maps show a free candidate, a repeating shore reservation and an announced future transmission.

   Each square represents one slot on a single channel, with gaps compressing
   elapsed time. Read the three rows independently: only the bottom row
   (ITDMA) requires an earlier position report to announce the upcoming data
   transmission.

.. video:: access-packets.mp4
   :width: 100%
   :align: center

   ``BinaryBroadcastRatdma``, run 0. The ship submits its binary broadcast at
   132 s and starts transmitting 160 ms later. Compare its airtime with the
   adjacent position reports.

Read a minute as a schedule
---------------------------

AIS divides each UTC minute on a single VHF channel into :math:`2{,}250`
equal time slots, yielding a slot duration of

.. math::

   T_{\text{slot}} = \frac{60\;\text{s}}{2{,}250} \approx 26.667\;\text{ms}.

In routine operation, vessels maintain periodic position reports using
Self-Organized TDMA (SOTDMA), where each transmission reserves its own
repeating future slot. For aperiodic or shore-managed traffic, AIS adds three
complementary access schemes: Random Access TDMA (RATDMA) for unscheduled
bursts, Fixed Access TDMA (FATDMA) for repeating shore-station blocks, and
Incremental TDMA (ITDMA) for pre-announcing a one-off future slot.

Whenever a receiver decodes an announcement, it marks the corresponding future
slots busy in its local frame map. Because range limits or interference can
cause a station to miss an announcement, two ships can hold slightly different
views of the same channel—so a reservation is valuable coordination
information, never an absolute guarantee of collision-free reception.

**Random access (RATDMA).** A Class A vessel submits a binary broadcast at
132 s and searches its local slot map for a free contiguous run of slots. In
this run, the first transmission begins 160 ms later—exactly six slot
intervals after submission—so the observed latency captures the wait for an
open access opportunity rather than transmission time alone.

**Fixed access (FATDMA).** A shore base station broadcasts Message 20 to
reserve a repeating block of slots on its channel. Here, the configured block
starts at slot 12, spans five consecutive slots, and repeats every 25 slots,
setting aside :math:`5/25 = 20\%` of the advertised channel while active.
Nearby vessels learn of this reservation from Message 20 and avoid those slots
even if the base station leaves a particular occurrence silent.

.. literalinclude:: ../../../../examples/ais/omnetpp.ini
   :language: ini
   :lines: 84-86

**Incremental access (ITDMA).** A Class B self-organizing (SO) vessel embeds
a slot offset inside a regular position report (Message 18) to pre-announce a
later transmission. In the supplied run, the advertised increment is 28 slots,
predicting a separation of

.. math::

   \Delta t = 28 \times \frac{60\;\text{s}}{2{,}250} \approx 746.667\;\text{ms}.

Adding this interval to the carrier report at 4627.066667 s places the
announced binary broadcast at 4627.813333 s.

Test the prediction
-------------------

From ``examples/ais`` with INET built in release mode, run all three
configurations with seed set 1. The custom log prefix tags every line with
simulation time and the owning module path so you can trace each request
across stations.

.. code-block:: sh

   for c in BinaryBroadcastRatdma BinaryBroadcastFatdma BinaryBroadcastItdma; do
       inet --release -u Cmdenv -c "$c" -r 0 --cmdenv-express-mode=false \
           '--cmdenv-log-prefix=[%t|%m] ' --cmdenv-log-level=warn \
           '--**.app.cmdenv-log-level=info' > "$c.log"
       grep 'Message 8' "$c.log"
   done

Read the ``Submitted``, ``result 0``, and ``Received`` lines in sequence.
``result 0`` marks the local handoff from the MAC to the radio: in the FATDMA
case this occurs at 121.653333 s, and the vessel decodes the broadcast around
121.749171 s. Measuring only between handoff and reception would hide the
initial access wait starting at 121 s.

Change a single choice
----------------------

Rerun the incremental-access case with
``'--*.ship[0].mac.preferReservedBroadcastAccess=false'``, keeping the same
seed and submission time. Because the request arrives just before the original
carrier report, even a minor policy change alters the access path and lets the
station take an earlier random-access opportunity instead of waiting for the
ITDMA announcement. Looking only at the decoded Message 8 payload at the
receiver, could you tell which access mechanism carried it?

Continue with :doc:`../../multislot/doc/index` to see how multi-slot framing
turns fragmented free slots into an overestimate of usable channel capacity.
