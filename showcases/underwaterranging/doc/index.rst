When Does a Ranging Fix Change Forwarding?
==========================================

Consider a puzzle: a sensor transmits four identical observations toward a
surface sink via a single underwater relay running Depth-Based Routing (DBR).
With a replayed (biased) depth, the relay forwards all four observations; with
live acoustic ranging, it forwards two; and with its exact true depth, it
forwards none. How can the least accurate depth input deliver the most packets?
This showcase unpacks the interplay between 3D acoustic multilateration, anchor
survey bias, fix availability, and DBR forwarding decisions.

.. figure:: figures/fix.svg
   :width: 100%
   :alt: The fix is valid from 2.562 to 5.743 s and again from 8.215 s. Only records 1 and 3 reach the sink.

   Event timeline for ``DbrLive``. Follow each sequence number from left to
   right across the rows to match source emission, relay forwarding, and sink
   reception; a missing sequence number indicates that the corresponding event
   never occurred.

.. video:: underwaterranging-packets.mp4
   :width: 100%
   :align: center

``DbrLive``, run 0. Watch the first two anchor exchanges, then compare
samples 0 and 1. Only the second of these reaches the sink through the
relay.

Navigation studies
------------------

Explore how a moving vehicle uses individual ranges, schedules the next
exchange and decides when it has reached a waypoint.

.. toctree::
   :maxdepth: 1

   fusion
   adaptive-ranging
   waypoint-navigation
   anchor-selection

From an echo to a position
--------------------------

A relay can measure its distance to a known anchor using two-way acoustic
time-of-flight on its own local clock—no clock synchronization with the anchor
is required. Subtracting the anchor's reply turnaround time and known frame
durations from the measured round-trip time :math:`t_{\text{RTT},i}` isolates
the two acoustic propagation legs. Assuming symmetric travel times at sound
speed :math:`c = 1{,}500\text{ m/s}`, the estimated range to anchor :math:`i` is

.. math::

   r_i = \frac{c}{2}\bigl(t_{\text{RTT},i} - t_{\text{turnaround}}\bigr).

For instance, a remaining round-trip flight time of 120 ms corresponds to 60 ms
each way, or a range of 90 m.

Geometrically, each range :math:`r_i` constrains the unknown 3D relay position
:math:`\mathbf{p} = (x, y, z)` to a sphere centered on anchor
:math:`\mathbf{a}_i`:

.. math::

   \|\mathbf{p} - \mathbf{a}_i\| = r_i, \qquad i \in \{1, 2, 3, 4\}.

A second sphere intersects the first in a circle, and a third generally reduces
that circle to two mirror-image candidate points. Adding a fourth anchor outside
the plane of the first three resolves the mirror ambiguity and yields a unique
3D fix. Because the relay polls the anchors sequentially, multilateration
assumes all four ranges describe a single common position—an assumption satisfied
here because every node is stationary.

Now imagine shifting every surveyed anchor coordinate upward by the same
constant offset :math:`\boldsymbol{\delta}`:
:math:`\mathbf{a}_i' = \mathbf{a}_i + \boldsymbol{\delta}`. Every relative
vector :math:`\mathbf{p}' - \mathbf{a}_i' = (\mathbf{p} + \boldsymbol{\delta}) - (\mathbf{a}_i + \boldsymbol{\delta}) = \mathbf{p} - \mathbf{a}_i`
remains unchanged, so the shifted solution :math:`\mathbf{p}' = \mathbf{p} + \boldsymbol{\delta}`
fits every measured range with zero residual. No internal consistency check can
detect a common datum shift in the anchor survey—yet because DBR relies on
absolute depth, that otherwise invisible survey error directly alters routing.

The depth written into the packet
---------------------------------

DBR compares the depth advertised by the previous sender against the relay's
local depth estimate, forwarding only when the relay appears shallower
(:math:`\Delta d = d_{\text{prev}} - d_{\text{self}} > 0`). In this experiment,
the **source advertises 34 m**, whereas the physical source, relay, and sink
actually sit at depths of 120, 90, and 60 m. Decoupling the configured packet
depth from the physical geometry creates a sharp diagnostic test:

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

In ``DbrLive``, the relay ranges sequentially against four anchors whose
surveyed positions are shifted 86 m upward relative to the simulated physical
geometry. Because all inter-node distances are preserved, multilateration
converges cleanly—but shifts the estimated relay depth from its true 90 m to
4 m. The relay therefore believes it offers +30 m of upward progress whenever it
holds a valid fix, demonstrating that a mathematically valid fix can still carry
a severe absolute bias.

How the relay acquires and loses a fix
--------------------------------------

The relay performs two concurrent tasks on separate acoustic media: its
observation application listens for data packets from the source, while its
ranging endpoint polls the four anchors and feeds range measurements into a
position estimator. Separating the two acoustic media guarantees that a dropped
data packet during a fix outage cannot be confused with an acoustic collision
against a ranging probe.

The first ranging cycle begins at 100 ms, polling anchors a, b, c, and d in
sequence with a 10 ms inter-anchor interval (with each cycle's total duration
also including requests, replies, and acoustic flight times). The estimator's
anchor survey places three anchors at a height of −5 m and the fourth at −1 m,
compared with their physical heights of −91 m and −87 m. Subtracting anchor a's
surveyed coordinates from the other three yields three mutually orthogonal
vectors of length 4 m, forming a well-conditioned non-coplanar 3D geometry.

.. figure:: figures/ranging-architecture.svg
   :align: center
   :width: 100%
   :alt: Architecture diagram of RuntimeRouting showing four noncoplanar anchors on a dedicated rangingMedium feeding endpoint, estimator, and adapter into UnderwaterDbr on the relay, which forwards packets from source to sink over a separate acousticMedium.

   Dual-medium architecture of ``RuntimeRouting`` in
   ``showcases/underwaterranging``. Four noncoplanar anchors on the dedicated
   ``rangingMedium`` supply sequential two-way ranges to the relay's
   ``endpoint`` and ``estimator``; ``adapter`` feeds live depth into
   ``UnderwaterDbr``, gating forwarding over the separate data
   ``acousticMedium``.

The position estimator retains observations up to five seconds old, so its
validity depends on the timestamps of the measurements currently in hand.
Halting an anchor stops new replies immediately, yet previously accepted
measurements remain usable until they expire. Conversely, restarting an anchor
does not restore the fix instantaneously—the estimator must wait for the next
completed ranging exchange. Comparing the fix-validity bars in the timeline
figure against the anchor outage window shows both lag effects directly.

.. literalinclude:: ../omnetpp.ini
   :language: ini
   :lines: 105-118

In ``DbrLive``, a local adapter exposes the position estimator's depth to the
forwarding application in the configured coordinate frame. Although the literal
4 m depth value also appears in ``DbrReplayBias``, the two cases diverge during
the outage: when live input is enabled, the static fallback value cannot
substitute for an expired fix.

**Evaluate availability separately from accuracy.** Integrating the duration for
which a valid fix exists and dividing by the 10 s simulation length yields fix
availability; depth error is meaningful only over those valid intervals, since a
missing fix has no numerical error to average. Reporting only depth error would
conceal nearly half of the experiment, while reporting only delivery count
would paradoxically reward an 86 m survey bias.

Follow the gap
--------------

The source emits one observation every 2 s starting at 2.43 s. Record 0 arrives
before the first four-anchor fix completes at 2.562 s and is dropped. With the
fix active, the relay forwards record 1 at 5.300 s. Meanwhile, one anchor stops
at 3.472 s and restarts at 6.472 s; its cached range expires at 5.743 s,
invalidating the fix until the next full cycle completes at 8.215 s—too late for
record 2. Finally, record 3 arrives during the restored fix window and reaches
the sink at 9.370 s. Both delivered records experience an end-to-end delay of
0.94 s.

**Try a prediction.** Hold the biased 4 m depth constant while removing the
availability gap—which missing sequence numbers should reappear? Comparing the
delivered sequence numbers in ``DbrReplayBias`` (all four) against ``DbrLive``
(only records 1 and 3) cleanly separates position availability from position
accuracy.

Run the comparison
------------------

Enable ``RuntimeRoutingShowcase`` and build INET. From
``showcases/underwaterranging``, run the three 10 s configurations at seed set 0:

.. code-block:: sh

   runs=$(mktemp -d)
   for c in DbrIdeal DbrReplayBias DbrLive; do
       inet --release -u Cmdenv -c "$c" -r 0 --result-dir="$runs" || exit 1
   done
   python3 ../underwaterrouting/summarize.py --runtime-estimates "$runs"

The summary script also reports the fraction of the run with a valid fix
(49.67%) and the acoustic airtime consumed to acquire it; see the
:download:`capture notes <../README.md>` for full details. To trace surviving
observations across two scheduled links in a different geometry, continue with
:doc:`../../scheduledobservation/doc/index`.
