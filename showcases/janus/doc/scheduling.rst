An announced JANUS repeat
=========================

Standard NATO JANUS (ANEP-87) supports lightweight schedule announcements that
let a transmitter notify listeners of a single upcoming follow-up packet without
locking down the entire intervening channel. This showcase compares
``PointToPoint`` (periodic unannounced reports) against ``SingleRepeat`` over
the same 150 m vertical link. At run 0, the regular source queues a new report
every 5 s starting at 0 s, whereas the repeat source queues one announcement
and its paired follow-up together at 0 s. After the standard 2.2 s channel
observation, the MAC transmits the 1.1 s announcement and uses ANEP-87 Annex C
index 35 to schedule the follow-up exactly 10 s after that initial departure.

.. figure:: figures/repeat.svg
   :width: 100%
   :alt: The second regular departure is at 7.2 seconds. The repeat follows sensing from 10 to 12.2 seconds and arrives at the buoy from 12.3 to 13.4 seconds.

   Comparison of ``PointToPoint`` and ``SingleRepeat``. Blue spans show the
   first two transmissions in each run, while teal spans show reception of the
   announcement and repeat in ``SingleRepeat``. The thin line connecting them
   represents the buoy's advance knowledge of the scheduled slot; the channel
   remains free of these two packets during the intervening gap.

.. video:: scheduling-packets.mp4
   :width: 100%
   :align: center

   ``SingleRepeat``, run 0. The announcement leaves at 2.2 s and the follow-up
   at 12.2 s. The interval runs from one departure to the next.

A repeat has two clocks
-----------------------

While a periodic application simply dictates when the next payload enters the
queue, an announced JANUS repeat communicates a future transmission window
directly to the receiver. Two runs can show similar packet counts yet convey
very different scheduling information inside the first frame.

In JANUS, the repeat offset :math:`T_{\text{repeat}} = 10\text{ s}` is measured
strictly from the **actual departure** of the first frame
(:math:`t_{\text{dep},1} = 2.2\text{ s}`), placing the follow-up departure at

.. math::

   t_{\text{dep},2} = t_{\text{dep},1} + T_{\text{repeat}} = 2.2\text{ s} + 10.0\text{ s} = 12.2\text{ s}.

Because the sender must complete a fresh 2.2 s channel observation (22 windows
of 100 ms) *before* transmitting the follow-up, it must begin listening
:math:`T_{\text{listen}} = 2.2\text{ s}` ahead of target departure—at
:math:`12.2 - 2.2 = 10.0\text{ s}`. Waiting until 12.2 s to start listening
would push the repeat late by an entire 2.2 s observation interval.

At the buoy, comparing the leading edges of both receptions confirms that the
10 s departure spacing is preserved across the stationary link because both
frames share the same 100 ms propagation delay. If the sensor were receding,
the repeat would arrive later than this simple constant-delay prediction; see
:doc:`mobility` for a numerical example.

How the receiver learns about a future packet
---------------------------------------------

In ``SingleRepeat``, the first eight-byte JANUS baseline packet carries both
application data and a scheduling indication announcing one later transmission
opportunity, while the follow-up packet clears that flag. Any listener that
successfully decodes the announcement can therefore compute the exact future
interval during which the follow-up is expected to arrive.

Because the original-band baseline packet is fixed at eight bytes, encoding the
schedule consumes header bits and leaves 26 bits for the application
observation. Note that the configured value 35 is an ANEP-87 Annex C lookup
table index—not a literal duration in seconds—that maps to a 10 s repeat
interval; adding 35 s to the departure time would place the expected reception
in the wrong window entirely.

.. literalinclude:: ../../../examples/janus/omnetpp.ini
   :language: ini
   :lines: 48-52

Notice how the two configuration switches separate responsibilities: the
application prepares the announcement and follow-up pair together, whereas the
MAC owns the exact departure timing. That separation is essential whenever
channel contention delays the first transmission, because measuring 10 s from
the application's enqueue time would cause the follow-up to depart earlier than
the listener's predicted window.

Silence, occupancy and a missed repeat
--------------------------------------

Conceptually, a JANUS listener maintains two complementary channel-state
records: a physical energy record for the latest 100 ms observation window, and
a schedule table of future intervals inferred from decoded announcements. Over
the 10 s gap between the announcement and its follow-up, the medium is largely
silent; marking the entire 10 s span as busy would wastefully block other
nodes from using the channel.

Instead, once the buoy decodes the announcement at 3.4 s, it marks only the
predicted 1.1 s reception window

.. math::

   \bigl[t_{\text{arr},1} + T_{\text{repeat}},\; t_{\text{arr},1} + T_{\text{repeat}} + T_{\text{tx}}\bigr]
   = [12.3\text{ s},\; 13.4\text{ s}]

as scheduled-occupied. Another station evaluating its own transmission can thus
defer during that reserved interval even when the most recent power measurement
reads silent. In the recorded MAC vectors, compare ``energyBusy`` (pure power
sensing) against ``accessBusy`` (energy sensing combined with scheduled
occupancy) to see how the two layers interact.

Even with an announced schedule, the sender still performs listen-before-talk
ahead of the follow-up, so the reservation does not guarantee delivery. If the
channel is busy or the follow-up is absent, that single opportunity is consumed
without a transmission—the announcement only tells the listener *when* to
expect a frame, never *what* data it would have carried.

Enable ``JanusExamples`` and work from ``showcases/janus``. Run
``PointToPoint`` first as the periodic control before running ``SingleRepeat``,
comparing both the departure timestamps and the final delivery counts over the
shared 30 s horizon.

Check the announcement
----------------------

.. list-table::
   :header-rows: 1

   * - Configuration
     - First two departures
     - First two deliveries at the buoy
   * - PointToPoint
     - 2.2 s and 7.2 s
     - 3.4 s and 8.4 s
   * - SingleRepeat
     - 2.2 s and 12.2 s
     - 3.4 s and 13.4 s

Both frames spend 100 ms in acoustic flight before reception begins. The buoy
decodes the announcement at 3.4 s and marks the predicted interval from 12.3 s
to 13.4 s as occupied; because the follow-up clears its schedule flag, no
further reservation is created, and the buoy delivers two packets over the
30 s run.

.. code-block:: sh

   inet -u Cmdenv -c SingleRepeat -r 0 --cmdenv-express-mode=false

Inspecting the JANUS Packet and Schedule Fields in Qtenv
--------------------------------------------------------

Launch ``SingleRepeat`` in Qtenv and run until ``13.5 s`` to observe both the
initial announcement (``2.200 s``) and its scheduled 10 s repeat (``12.200 s``)
cross the water column in the canvas and bottom packet log:

.. figure:: figures/qtenv-scheduling-packet.png
   :align: center
   :width: 92%
   :alt: Live Qtenv capture of SingleRepeat at 13.5 s showing JANUS baseline packets traveling from node[0] to node[1] in the canvas and bottom packet log.

   Live Qtenv view of ``SingleRepeat`` at ``13.5 s``. The bottom packet log
   records both the initial ``JANUS baseline`` announcement and its scheduled
   10 s follow-up traveling from ``node[0]`` to ``node[1]`` over
   ``AcousticRadioMedium``.

Double-clicking the ``JANUS baseline`` entry in Qtenv's packet log (or
inspecting the message in the event log) reveals how the 64-bit (8-byte)
ANEP-87 baseline frame is structured inside INET:

* **Physical signal wrapper (``WirelessSignal``):** Carries the 1.100 s
  duration (0.200 s preamble + 0.900 s encoded data), carrier band
  (9.44–13.6 kHz), and transmit power over ``AcousticRadioMedium``.
* **Baseline packet header & schedule bits:** Carries the version, mobility,
  forwarding, class user ID, application type, and the **schedule flag**. In
  event ``#24``, the schedule flag is set and carries ANEP-87 Annex C repeat
  index ``35`` (10 s), leaving 26 bits for application payload plus the 8-bit
  CRC. In the follow-up packet at ``12.200 s``, the schedule flag is cleared
  so no further reservation is installed.

For the follow-up, the sender's 22 access observations span 10.0–12.2 s. Either
a busy slot or a missing follow-up consumes the single reserved opportunity,
and an eligible FIFO-head emergency packet can cancel it. While this
original-band scenario uses fixed background sensing, the ``AdaptiveBackground``
configuration demonstrates dynamic background estimation separately.
