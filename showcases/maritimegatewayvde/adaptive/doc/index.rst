Choosing a Path to Shore
=========================

An underwater sensor has a choice of two links. Its gateway has three
ways to reach shore. Will the first record sent also arrive first?

.. figure:: figures/choices.svg
   :width: 100%
   :alt: Optical and acoustic links lead to one gateway. Wired UDP, terrestrial VDE and satellite VDE lead from it to a common shore sink.

   The source chooses an interface when it sends. The gateway makes a
   second choice for the queued observation. The two decisions use
   different information and occur at different times.

The two decisions use different clocks
--------------------------------------

At generation the survey instrument can choose an optical or
an acoustic interface. At the surface the same observation can
leave over a wire, a terrestrial radio service or a satellite
service. These are two local scheduling problems. The gateway sees
only those observations that actually reached it. It makes its
choice later and with less time remaining.

Start by separating **availability** from **preference**. A closed
window excludes a service. A busy service can also be unavailable
for a new request. An eligible service must have enough time left
under the estimated delay test. Only then does a score decide
among the remaining choices. A high score cannot reserve a resource
that is currently occupied.

.. literalinclude:: ../omnetpp.ini
   :language: ini
   :lines: 128-142

For example, the source estimates a 0.95 chance of delivery for a
four-second acoustic attempt and 0.10 for a one-second optical
attempt. Dividing by delay gives 0.2375 and 0.10 per second.
Dividing by attempt energy instead gives 0.475 and 2 per joule.
If both paths are ready and there is sufficient time, the preferred
interface reverses. These probabilities are configuration inputs.
The four observations cannot establish their calibration.

At shore keep three identifiers straight. The source and sequence
identify a measurement. A request identifier associates a particular
radio submission with its completion. A shore receipt identifies
delivery to the final application. An accepted request can still be
in flight when a later measurement takes a different path. Matching
the first completion to the first submission by row number would
silently exchange the histories of those records.

For a controlled comparison, start with the single-path cases below.
Locate ingress, submission, any radio completion and the shore
receipt. Then read the adaptive run in the same order for each
identity. A different ingress time indicates an upstream change.
A different submission path at equal ingress time points to a
gateway decision. A long gap after submission directs attention to
the selected service's own schedule.

Start with one path open
------------------------

The sensor sends a 10-byte observation at 63 s. The three open-path
controls allow the gateway to submit it at 64 s. The terrestrial and
satellite services also report a local completion event. Before reading
the table, predict which event the gateway can use to measure delivery
at the shore application.

.. list-table::
   :header-rows: 1

   * - Control
     - Ingress
     - Shore receipt
     - Gateway outcome
   * - ``ShoreUdp``
     - Acoustic
     - 64.000007 s
     - No acknowledgment
   * - ``ShoreTer``
     - Optical
     - 64.053 s
     - Ack at 64.186 s
   * - ``ShoreSat``
     - Optical
     - 96.421 s
     - Ack at 101.192 s
   * - ``ShoreClosed``
     - Optical
     - No receipt
     - Expires at 113 s

Only the **shore receipt** measures end-to-end delivery. In the
satellite case the receipt precedes local completion by almost 5 s.
Wired UDP has no return acknowledgment here. All four observations
entered the queue, including the one that expired.

Now let both nodes choose
-------------------------

Each policy sees the same four offers at 63, 66, 69 and 72 s. ``Legacy``
uses a fixed preference. ``Earliest`` treats all eligible choices as
certain and compares estimated delays. ``WeightedDelay`` and
``WeightedEnergy`` also account for configured delivery probabilities,
using delay or attempt cost respectively.

**Predict the choice at 64 s.** All three backhaul paths are ready
and their estimated delays fit the deadline. Divide the configured
success probability by the attempt cost. Wired UDP scores 0.10 / 1,
terrestrial VDE scores 0.95 / 3 and satellite VDE scores 0.90 / 0.5.
The satellite wins with 1.8 per joule. Try dividing by the estimated
delays of 1, 5 and 12 s instead. Terrestrial VDE wins with 0.19 per
second. These scores rank the local choices before delivery is known.

.. figure:: figures/order.svg
   :width: 100%
   :alt: In WeightedEnergy, sequences 1, 2 and 3 arrive over terrestrial VDE before sequence 0 arrives via satellite at 96.421 s.

   In ``WeightedEnergy`` a vertical tick marks generation and a circle
   marks shore receipt. The square marks completion of the satellite
   request. At this scale the shortest terrestrial delays are barely visible.

Sequence 0 occupies the satellite service while sequences 1–3 take
terrestrial VDE. The satellite record arrives **33.421 s** after
generation. Its local delay estimate was 12 s. Shortening the evaluation
deadline from 50 s to 30 s changes the count even with exactly the same trace.

.. list-table::
   :header-rows: 1

   * - Policy
     - Gateway submissions
     - Age < 30 s
     - Age < 50 s
   * - ``Legacy``
     - 4 UDP
     - 4 of 4
     - 4 of 4
   * - ``Earliest``
     - 4 UDP
     - 4 of 4
     - 4 of 4
   * - ``WeightedDelay``
     - 4 terrestrial
     - 4 of 4
     - 4 of 4
   * - ``WeightedEnergy``
     - 3 terrestrial, 1 satellite
     - 3 of 4
     - 4 of 4

Both thresholds measure age since generation and exclude the deadline
itself. The costs used to rank links are configured inputs. These runs
do not measure battery consumption or establish a universally best policy.

When would the preferred path change?
-------------------------------------

The weighted scores use probabilities supplied to the decision maker.
A useful sensitivity check is to find the probability at which two
choices tie. Keep the energy costs above and let the satellite success
probability be p. Its score p / 0.5 equals the terrestrial score
0.95 / 3 at p ≈ 0.158. Above that value the satellite wins this
pairwise comparison whenever both paths are eligible. A change in the
estimated cost can move the boundary even when the radios are identical.

Now put yourself at the shore display. When sequence 0 finally arrives,
a more recent observation has already been seen. The late packet adds
to the archive, yet it cannot refresh a display that keeps the newest
generation timestamp. To measure freshness at time t, subtract the
latest generation time among records received so far from t. Recompute
that quantity at each arrival, including out-of-order ones.

This gives three questions with distinct answers. Which service earned
the highest local score? Which records beat their deadlines? Which
arrivals actually refreshed the display? Use the same trace for all
three to hold the workload fixed.

Reproduce the comparison
------------------------

Enable ``AdaptiveObservationShowcase`` and build INET. From
``showcases/maritimegatewayvde/adaptive`` run the 17 configurations at
seed set 0. The nine additional controls check agreement or hold one
decision fixed to isolate the other.

.. code-block:: sh

   runs=$(mktemp -d)
   for c in ShoreUdp ShoreTer ShoreSat ShoreClosed Legacy; do
       inet --release -u Cmdenv -c "$c" -r 0 --result-dir="$runs" || exit 1
   done
   for prefix in "" Agreement Source Gateway; do
       for policy in Earliest WeightedDelay WeightedEnergy; do
           inet --release -u Cmdenv -c "$prefix$policy" -r 0 --result-dir="$runs" || exit 1
       done
   done
   python3 compare-bearers.py "$runs" --mode release --seed 0 --revision "$(git rev-parse HEAD)"

Open ``WeightedEnergy.csv`` and follow source 42, sequence 0 from
``sent`` to ``receipt``. Match ``completion`` by bearer and request ID.
The terrestrial and satellite services can both issue request 1.
See the :download:`comparison notes <../comparison.md>` and the
:doc:`single terrestrial path <../../doc/index>`.
