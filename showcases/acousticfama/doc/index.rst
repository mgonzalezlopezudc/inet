Acoustic ALOHA and Slotted FAMA
===============================

When underwater nodes are too far apart for simple carrier sensing to prevent
hidden-terminal collisions, reserving the channel with a short control handshake
can protect long data frames from being corrupted mid-flight. This showcase
compares uncoordinated ALOHA against Slotted Floor Acquisition Multiple Access
(Slotted FAMA) in a three-node topology where two stationary sensors report UDP
observations to a central sink. The experiment sweeps two offer intervals and
two link ranges across three paired relative source phases, and concludes with a
short-range comparison that adds synchronized binary tone access.

.. video:: acousticfama-packets.mp4
   :width: 100%
   :align: center

   ``Fama``, run 0. Follow the request, clearance, data and acknowledgment for
   each sensor. The animation selects two completed exchanges and skips
   intervening attempts.

How a reservation buys a quiet interval
---------------------------------------

Consider two sensors that can both reach a common sink, each relying solely on
its own local view of the acoustic medium. Even if one sensor senses silence, a
competing signal from the other may already be traveling toward the sink. When a
collision strikes late in a long data frame, almost the entire transmission time
is wasted.

Slotted FAMA shifts contention out of the long data phase and into a brief
request-to-send / clear-to-send (RTS/CTS) handshake. A sender first transmits an
RTS to request the channel floor; the sink replies with a CTS that grants the
floor to the winner and warns neighboring listeners to defer. Aligning
transmissions to discrete slot boundaries lets nodes agree on when a control
reply can arrive without colliding with a newly initiated request. To guarantee
that every RTS propagates across the network before the next slot begins, the
slot duration must satisfy

.. math::

   T_{\text{slot}} \ge T_{\text{RTS}} + \tau_{\max},

where :math:`\tau_{\max} = d_{\max} / c` is the maximum one-way propagation
delay. Even before a single data bit is sent, the handshake incurs a baseline
round-trip propagation overhead of :math:`2\tau`: at 150 m and 1,500 m/s, the
RTS and CTS spend 200 ms simply in flight, on top of both control-frame
durations and any wait for the next slot boundary.

**What happens to the next observation?** With two sensors each generating a
packet every 2 s, the aggregate offered rate is :math:`\lambda = 1\text{ packet/s}`.
Whenever the mean time :math:`T_{\text{service}}` required to complete a
reservation-plus-data exchange exceeds :math:`1/\lambda = 1\text{ s}`, the
channel operates above its sustainable service rate and queues steadily grow.
The sink can still receive a high fraction of packets—especially if the
simulation includes a post-generation drain period—but only at the cost of
substantial queueing delay.

Consequently, always read delivery and delay panels together. A packet saved
from collision by reservation may sit in a queue for tens of seconds, whereas a
packet lost under ALOHA contributes nothing to a mean delay computed strictly
over delivered records.

Setting up a fair comparison
----------------------------

The sink sits midway between the two sensors in a symmetric line topology. At
the shorter range setting, each sensor is 150 m from the sink and 300 m from its
peer; doubling the range doubles both propagation delays (300 m to the sink and
600 m between sensors). This layout highlights why receiver-side coordination
matters: even when direct peer sensing is slow, a sensor can still learn of a
competitor indirectly through the sink's CTS reply.

.. figure:: media/qtenv-acousticfama.png
   :align: center
   :width: 90%
   :alt: Qtenv view of the AcousticAccessComparison network showing sensorA on the left, sink in the center, and sensorB on the right, with configurator and radioMedium below.

   Qtenv view of the ``AcousticAccessComparison`` network. Placing ``sink``
   between ``sensorA`` and ``sensorB`` makes both sensor-to-sink paths equal
   while doubling the inter-sensor distance that separates the two contenders.

Each sensor's UDP application targets a distinct port on the sink so that
per-source delivery can be inspected separately, ensuring a high aggregate
delivery ratio does not mask starvation of one sensor. Every observation carries
192 application bytes; adding UDP and IPv4 headers yields 220 bytes, matching
the configured MAC payload limit exactly so that fragmentation never alters the
number of contention attempts per observation.

.. literalinclude:: ../omnetpp.ini
   :language: ini
   :lines: 57-71

The first sensor starts at 1 s, while the second starts at 1.35, 2, or 2.5 s.
Each starting phase is paired with a fixed seed and evaluated identically under
both access methods. Combining the three relative phases with two ranges and two
offer intervals produces twelve runs per protocol—three paired observations per
plotted condition. Interpret these results as a controlled comparison across
selected starting phases rather than a random sample of all possible arrival
processes.

What happens after a failed request?
------------------------------------

Under Slotted FAMA, a sender whose RTS goes unanswered backs off and retries.
Every failed reservation still consumes channel airtime without delivering
application bytes. Here, a retry limit of three and a queue capacity of eight
packets bound the backlog a sensor can accumulate while new observations arrive
during an ongoing negotiation.

Traffic generation stops at 21 s, yet the simulation runs until 240 s. That long
drain horizon explains how mean end-to-end delay can exceed the entire 21 s
generation window: a late packet waits behind earlier queued frames, completes
its reservation handshake, and only then crosses the acoustic link—where the
final one-way flight itself accounts for just 0.1 s (at 150 m) or 0.2 s (at
300 m).

For time-critical telemetry, supplement raw delivery ratio with a timeliness
metric such as the fraction of distinct observations delivered within one offer
interval of creation. Delays that look benign in an aggregate delivery total can
dominate a freshness-constrained metric. When comparing electrical energy, keep
the full 240 s observation horizon consistent across profiles because idle
listening after traffic ceases still draws power.

Inspecting Slotted FAMA Control Messages in Qtenv
-------------------------------------------------

Launch ``Fama`` in Qtenv and run to ``16 s`` to watch repeated slotted
RTS/CTS reservation handshakes across both sensors in the packet log:

.. figure:: media/qtenv-fama-messages.png
   :align: center
   :width: 92%
   :alt: Live Qtenv capture of Fama at 16 s showing repeated FAMA control RTS and CTS messages across sensorA, sensorB, and sink in events #154 through #213.

   Live Qtenv view of ``Fama`` at ``16 s``. The packet log captures alternating
   ``FAMA control`` handshakes (protocol ``Acoustic Slotted FAMA``) across
   events ``#154`` to ``#213``—including ``sensorB`` and ``sensorA`` requests
   (RTS) and ``sink`` grants (CTS) overheard by the competing peer to reserve
   subsequent data slots.

Notice how Qtenv's bottom packet log labels both control frames as
``FAMA control`` (protocol ``Acoustic Slotted FAMA``) and shows every
overhearing radio as a separate hop row—making it easy to verify whether a
hidden or distant peer actually heard the CTS that suppresses its next slot
attempt.

Running the Showcase
--------------------

Enable ``AcousticReservationMacShowcases`` and run from
``showcases/acousticfama``.

.. code-block:: sh

   result_dir=$(mktemp -d)
   for config in Aloha Fama; do
       inet --debug -u Cmdenv -c "$config" -r 0..11 --result-dir="$result_dir" || exit 1
   done
   python3 summarize.py "$result_dir"

Results
-------

.. figure:: media/fama-delay.svg
   :align: center
   :width: 100%
   :alt: Slotted FAMA increases delivery and delay for each range and interval.

   Paired results across the three relative source phases for each range and
   offer interval. Delivery averages all runs, whereas mean delay excludes the
   ALOHA run with zero deliveries in each pair.

At 150 m with a 2 s offer interval, delivery averages 37% for ALOHA versus 85%
for Slotted FAMA, while mean delay across runs with deliveries rises from
0.893 s to 72.054 s. In this synthetic workload, Slotted FAMA trades reservation
overhead and substantial queue-draining latency for markedly higher packet
delivery over the full 240 s horizon.

Short-Range Tone Access
-----------------------

A complementary short-range experiment compares ALOHA, Slotted FAMA, and
synchronized binary tone access at 38 m and 75 m sensor-to-sink ranges. Enable
``AcousticToneMac`` to run the third profile. All three protocols share the
25 kHz data band, while the tone MAC offloads contention onto a separate
11.52 kHz tone band (with the tone radios included in its total electrical
energy accounting).

.. code-block:: sh

   result_dir=$(mktemp -d)
   for config in AlohaShortRange FamaShortRange ToneShortRange; do
       inet -u Cmdenv -f tonecomparison.ini -c "$config" -r 0..11 --result-dir="$result_dir" || exit 1
   done
   python3 summarize.py --short-range "$result_dir"

At 75 m with a 2 s offer interval, the three paired runs average 97% delivery
for binary tone access compared with 85% for Slotted FAMA. At an 8 s interval,
both protocols deliver 100% of offered packets, with the tone profile consuming
91.64 J compared with 83.48 J for Slotted FAMA. These figures reflect the
configured electrical power profiles and an ideal synchronized clock.

All paired measurements are tabulated in the :download:`README <../README.md>`.
