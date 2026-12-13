When Does a Ranging Fix Change Forwarding?
==========================================

Four observations with the same payload leave the same sensor. A relay forwards all
four with a replayed depth, two with live ranging and none with its true
depth. How can the least accurate input deliver the most packets?

.. figure:: figures/fix.svg
   :width: 100%
   :alt: The fix is valid from 2.562 to 5.743 s and again from 8.215 s. Only records 1 and 3 reach the sink.

   Follow each sequence number from left to right in ``DbrLive``.
   The same number on the next two rows identifies the forwarded copy
   and its reception. A missing number means there was no such event.

From an echo to a position
--------------------------

A relay can measure a round trip on its own clock. Subtract the time
spent handling and transmitting the reply and any other known frame
durations to isolate the two propagation legs. With equal travel times
in each direction, a remaining 120 ms means 60 ms each way, or a range
of 90 m at 1,500 m/s.

One range confines the relay to a sphere around an anchor. A second
sphere generally cuts it in a circle. A third can leave two mirror
solutions. A fourth anchor outside the plane of the first three can
distinguish them. Sequential measurement assumes the ranges describe
one common position closely enough. The nodes here are stationary.

Now slide every anchor and the candidate position upward together.
Every relative vector stays the same, so every predicted range still
agrees. Even a perfect fit cannot reveal a common error in the survey
datum. The forwarding rule below depends on an absolute depth, which
makes that otherwise invisible error observable.

The depth written into the packet
---------------------------------

Depth-based routing (DBR) compares the depth advertised by the previous
sender with the relay's local depth. A smaller depth means progress toward
the surface. Here the **source advertises 34 m**. The physical source,
relay and sink are at depths of 120, 90 and 60 m. The configured packet
depths and the physical geometry deliberately differ.

.. list-table::
   :header-rows: 1

   * - Relay input
     - Progress at the relay
     - Delivered
   * - ``DbrIdeal``
     - 34 − 90 = −56 m
     - 0 of 4
   * - ``DbrReplayBias``
     - 34 − 4 = +30 m
     - 4 of 4
   * - ``DbrLive``
     - +30 m while a fix is available
     - 2 of 4

The relay ranges against four anchors in sequence. Its survey moves every
anchor 86 m upward relative to the simulated geometry. This preserves
the measured distances but shifts the estimated relay depth from 90 m
to 4 m. A valid fix can therefore be badly biased.

How the relay acquires and loses a fix
--------------------------------------

The node has two jobs. Its observation application listens for
reports from the source. Its ranging endpoint polls the anchors and
passes measurements to a position estimator. The ranging exchange
uses its own acoustic medium. A missing data frame during the gap
therefore has a different explanation from a collision with a ranging
request.

The first acquisition starts at 100 ms. The endpoint visits anchors
a, b, c and d in order with a configured 10 ms inter-anchor interval.
A complete cycle also includes the requests, replies and propagation.
The estimator's survey gives three anchors a height of −5 m and
the fourth a height of −1 m. Their physical heights are −91 and
−87 m respectively. Subtract the coordinates of a from the other
three surveyed positions. The three differences point along
independent axes, each with length 4 m.

The estimator accepts observations up to five seconds old. Its state
depends on the timestamps of the measurements it has in hand. Stopping
an anchor prevents future replies while already accepted observations
can remain usable. Conversely, starting an anchor cannot instantly
supply the missing measurement. Watch the fix intervals in the
figure alongside the outage and the next completed exchange.

.. literalinclude:: ../omnetpp.ini
   :language: ini
   :lines: 105-118

``DbrLive`` provides a local adapter that exposes the estimator's
depth to the forwarding application in the configured coordinate
frame. The literal 4 m setting also appears in the replay case.
The way to tell these cases apart is to examine decisions during
the gap. With live input enabled the configured number cannot
substitute for a missing fix.

**Check availability separately from accuracy.** Integrate the time
with a usable estimate and divide by the ten-second run length.
Then compute a depth error only for those intervals. A missing fix
has no numerical error to average. Reporting just the error would
hide almost half the experiment. Reporting just the delivery count
would reward a common error in the anchor survey.

Follow the gap
--------------

The source sends every 2 s starting at 2.43 s. Record 0 comes too early
for the first fix. The relay forwards record 1 at 5.300 s. An anchor
stops at 3.472 s and restarts at 6.472 s. The fix disappears only at
5.743 s and returns at 8.215 s, after record 2 has passed. Record 3
reaches the sink at 9.370 s. Both delivered records take 0.94 s.

**Try a prediction.** Keep the biased depth but remove the gap. Which
records should reappear? Compare the sequence numbers in ``DbrReplayBias``
and ``DbrLive``. The comparison separates position availability from accuracy.

Run the comparison
------------------

Enable ``RuntimeRoutingShowcase`` and build INET. From
``showcases/underwaterranging`` run the three 10 s cases at seed set 0.

.. code-block:: sh

   runs=$(mktemp -d)
   for c in DbrIdeal DbrReplayBias DbrLive; do
       inet --release -u Cmdenv -c "$c" -r 0 --result-dir="$runs" || exit 1
   done
   python3 ../underwaterrouting/summarize.py --runtime-estimates "$runs"

The analyzer also reports how much of the run had a valid fix (49.67%)
and the radio airtime used to acquire it. See the :download:`capture notes <../README.md>`.
Continue with :doc:`../../scheduledobservation/doc/index` to follow the
surviving records through two scheduled links in a different geometry.
