An announced JANUS repeat
=========================

Compare ``PointToPoint`` and ``SingleRepeat`` in the same 150 m vertical link.
At run 0, the regular source starts generating reports at 0 s and queues a new
one every 5 s. The repeat source queues one announcement and its follow-up at
0 s. The MAC observes the channel for 2.2 s before the announcement, then uses
Annex C index 35 to place the follow-up 10 s after the original departure.

.. figure:: figures/repeat.svg
   :width: 100%
   :alt: The second regular departure is at 7.2 seconds. The repeat follows sensing from 10 to 12.2 seconds and arrives at the buoy from 12.3 to 13.4 seconds.

   Blue spans show the first two transmissions in each run. Teal spans
   show reception of the announcement and repeat in ``SingleRepeat``.
   The thin line between them represents advance knowledge at the buoy.
   The channel is free of these two packets during the intervening gap.

A repeat has two clocks
-----------------------

A periodic application says when another report becomes available.
An announced repeat gives the listener information about a future
transmission. The two can look alike in a packet count even though
the receiver learns something different from the first packet.

Use the first departure as the reference. Adding 10 s to 2.2 s gives
12.2 s. The second observation interval has to finish by that instant,
so count 2.2 s backward to find its start at 10 s. Starting to listen
only at 12.2 s would shift the repeat by a full sensing interval.

At the buoy, compare the leading edges of both receptions. Because the
travel time is the same on both occasions, their spacing preserves the
departure spacing. If the sensor were receding, the repeat would arrive
later than that simple prediction. See :doc:`mobility` for a numerical
example.

How the receiver learns about a future packet
---------------------------------------------

In this experiment a JANUS baseline message carries both application
data and a scheduling indication. The first message announces one
later opportunity. The follow-up clears the indication. A listener
that decodes the first packet can therefore predict an interval
during which it expects a second reception.

The original-band profile uses eight-byte baseline packets. Part of
the announcement is needed to encode the schedule. The application
observation must fit in the remaining 26 bits. The index used here
selects a ten-second repeat interval. The numeric value 35 is a
lookup index, so adding 35 seconds to the departure would place the
follow-up in the wrong interval.

.. literalinclude:: ../../../examples/janus/omnetpp.ini
   :language: ini
   :lines: 48-52

The two switches serve different roles. The application prepares
the announcement and follow-up together. The MAC owns the actual
departure decision. This matters when access to the first
transmission is delayed. Measuring ten seconds from enqueue time
would make the repeat earlier than the listener expects.

Silence, occupancy and a missed repeat
--------------------------------------

Think of a listener keeping two records. One describes the energy
measured during the last 100 ms window. The other contains future
intervals inferred from packets it has decoded. While the receiver
is waiting for the announced repeat, a long stretch of silence can
separate these intervals. Treating the entire ten seconds as a busy
channel would exclude other traffic unnecessarily.

At the buoy the predicted interval begins at the expected arrival
of the leading edge and lasts one frame. A station considering its
own access can therefore have reason to defer even if the latest
power measurement alone would have indicated silence. In the MAC
recording, compare ``energyBusy`` with ``accessBusy`` to distinguish
a power decision from one that also considers scheduled occupancy.

The sender still observes the channel before the follow-up. The
announced opportunity does not guarantee success. If the opportunity
is consumed without a transmission, the listener cannot recover the
missing data from the announcement. It merely knew when to expect it.

Enable ``JanusExamples`` and work in ``showcases/janus``. Run
``PointToPoint`` as the periodic control before ``SingleRepeat``.
Check the departure times first and compare the final receipt
counts over the common 30 s interval.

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

Both frames travel for 100 ms before reception starts. The buoy learns of the
repeat when the announcement finishes at 3.4 s and treats the predicted interval
from 12.3 s up to 13.4 s as occupied. The follow-up clears its schedule flag,
so it creates no additional predicted interval. The buoy delivers two packets
in the 30 s run.

.. code-block:: sh

   inet -u Cmdenv -c SingleRepeat -r 0 --cmdenv-express-mode=false

The sender's 22 access observations for the follow-up span 10.0–12.2 s. A busy
slot or a missing follow-up consumes the single opportunity. An eligible
FIFO-head emergency can cancel it. The original-band scenario uses fixed
background sensing. The ``AdaptiveBackground`` configuration demonstrates
estimation separately.
