Choosing a Path to Shore
========================

An underwater survey sensor can reach the surface over either an optical or an
acoustic link, and the surface gateway can reach shore over three distinct
backhauls: wired UDP, terrestrial VDE (VDE-TER), or satellite VDE (VDE-SAT).
When both nodes adaptively choose their best available bearer, does the first
observation sent still arrive at shore first?

.. figure:: figures/choices.svg
   :width: 100%
   :alt: Optical and acoustic links lead to one gateway. Wired UDP, terrestrial VDE and satellite VDE lead from it to a common shore sink.

   The subsea source selects an uplink interface at generation time, and the
   surface gateway later makes an independent backhaul decision for each queued
   observation using different local state and a shorter remaining deadline.

.. video:: adaptive-packets.mp4
   :width: 100%
   :align: center

   ``WeightedEnergy``, run 0. Sample 0 takes the satellite path. Samples 1–3
   reach shore first via terrestrial VDE. The animation selects transmissions
   on both routes.

Two Decisions on Different Clocks
---------------------------------

Adaptive multi-bearer forwarding decomposes into two coupled local scheduling
problems. At generation time, the underwater sensor chooses between its optical
and acoustic interfaces. Later, the surface gateway sees only the observations
that actually survived the subsea hop—and makes its backhaul choice with less
time remaining before expiration.

.. figure:: figures/qtenv-adaptive.png
   :align: center
   :width: 580px
   :alt: Qtenv view of the AdaptiveObservation network showing acousticMedium, radioMedium, opticalMedium, geographicCoordinateSystem, recorder, configurator, groundBridge, terBridge, and shore.

   The ``AdaptiveObservation`` network in Qtenv, illustrating the three
   coexisting wireless media (``acousticMedium``, ``opticalMedium``, and
   ``radioMedium``), the terrestrial and satellite shore bridges, and the wired
   link to ``shore``.

Always separate **bearer eligibility** from **bearer preference**. A closed
service window or an already-busy channel removes a bearer from contention, and
any eligible bearer must also satisfy the estimated deadline feasibility check.
Only among the remaining eligible bearers does a utility score rank the
options—a high score never preempts a busy resource.

.. literalinclude:: ../omnetpp.ini
   :language: ini
   :lines: 128-142

Each adaptive policy scores an eligible bearer :math:`b` from its configured
delivery probability :math:`p_b`, estimated delay :math:`D_b`, and attempt
energy cost :math:`E_b`:

.. math::

   U_{\text{delay}}(b) = \frac{p_b}{D_b}, \qquad
   U_{\text{energy}}(b) = \frac{p_b}{E_b}

For instance, the subsea source estimates :math:`p = 0.95` for a 4 s acoustic
attempt and :math:`p = 0.10` for a 1 s optical attempt. Under delay-weighted
utility, acoustic wins (:math:`0.95 / 4 = 0.2375\text{ s}^{-1}` vs.
:math:`0.10 / 1 = 0.10\text{ s}^{-1}`). Under energy-weighted utility, optical
wins decisively (:math:`0.475\text{ J}^{-1}` vs. :math:`2\text{ J}^{-1}`),
reversing the preferred interface whenever both links are ready and feasible.
Keep in mind that these probabilities are *configured inputs* rather than
quantities calibrated from just four observations.

At shore, track three distinct identifiers: *(source ID, sequence number)*
identifies the measurement, a *request ID* binds a specific radio submission to
its completion callback, and a *shore receipt* marks delivery to the final
application. Because an earlier observation can remain in flight over a slow
bearer while newer observations overtake it on a faster bearer, matching
completions to submissions by row order would silently scramble their histories.

To diagnose an adaptive run cleanly, inspect the single-path controls first,
tracing ingress, submission, radio completion (if any), and shore receipt in
order. Comparing the adaptive run against those controls separates root causes
immediately: a shifted ingress time points upstream, a different backhaul at
equal ingress time points to the gateway's utility choice, and a long gap after
submission reflects the chosen bearer's own schedule.

Starting with One Path Open
---------------------------

In the four single-path controls, the sensor emits a 10-byte observation at
63 s and the gateway submits it at 64 s. Terrestrial and satellite VDE also
emit local completion events. Before inspecting the table, consider which event
actually confirms delivery to the shore application.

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

Only the **shore receipt** measures end-to-end delivery. Over satellite VDE,
the shore application receives the record nearly 5 s *before* the local
completion acknowledgment returns to the gateway; over wired UDP, there is no
return acknowledgment at all. All four observations entered the gateway queue,
including the one that ultimately expired in ``ShoreClosed``.

Letting Both Nodes Choose
-------------------------

All four policies process the same four observations generated at 63, 66, 69,
and 72 s:

* ``Legacy`` follows a static priority order.
* ``Earliest`` treats every eligible bearer as certain (:math:`p_b = 1`) and
  picks the smallest estimated delay :math:`D_b`.
* ``WeightedDelay`` maximizes :math:`U_{\text{delay}} = p_b / D_b`.
* ``WeightedEnergy`` maximizes :math:`U_{\text{energy}} = p_b / E_b`.

**Predict the gateway's choice at 64 s.** All three backhauls are ready and
feasible. Ranking by :math:`U_{\text{energy}} = p_b / E_b` gives wired UDP
:math:`0.10 / 1 = 0.10\text{ J}^{-1}`, terrestrial VDE
:math:`0.95 / 3 \approx 0.317\text{ J}^{-1}`, and satellite VDE
:math:`0.90 / 0.5 = 1.8\text{ J}^{-1}`—so satellite wins. Ranking instead by
:math:`U_{\text{delay}} = p_b / D_b` with estimated delays of 1, 5, and 12 s
gives :math:`0.10`, :math:`0.19`, and :math:`0.075\text{ s}^{-1}`—so
terrestrial VDE wins. These utility scores rank local options strictly *before*
actual delivery is observed.

.. figure:: figures/order.svg
   :width: 100%
   :alt: In WeightedEnergy, sequences 1, 2 and 3 arrive over terrestrial VDE before sequence 0 arrives via satellite at 96.421 s.

   In ``WeightedEnergy``, vertical ticks mark generation, circles mark shore
   receipts, and the square marks completion of the satellite request. At this
   time scale, the short terrestrial delays are barely visible.

Because sequence 0 occupies the satellite bearer while it is in flight,
sequences 1–3 find satellite busy and fall back to terrestrial VDE—overtaking
sequence 0 at shore. Sequence 0 finally arrives **33.421 s** after generation
despite its 12 s local delay estimate. Tightening the evaluation deadline from
50 s to 30 s therefore changes the timely delivery count on the exact same
trace.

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

Both deadline thresholds measure age since generation and exclude the boundary
value itself. Remember that attempt costs are configured planning inputs—these
runs do not simulate physical battery drain or crown a universally optimal
policy.

When Does the Preferred Path Flip?
----------------------------------

A clean sensitivity test finds the indifference boundary where two bearers tie.
Holding energy costs fixed and letting :math:`p` denote the satellite success
probability, satellite and terrestrial VDE achieve equal energy utility when:

.. math::

   \frac{p}{0.5} = \frac{0.95}{3} \implies p \approx 0.158

Above :math:`p \approx 0.158`, satellite wins every pairwise comparison when
both bearers are eligible; below it, terrestrial VDE wins. In dynamic
deployments where link quality estimates fluctuate near such a boundary,
operators commonly add a switching **hysteresis** margin :math:`\delta > 0`—requiring
:math:`U_{\text{new}} > U_{\text{cur}} + \delta` before changing bearers—to
prevent rapid ping-ponging across links. Even with identical radios, revising
the configured cost parameters shifts this boundary immediately.

Finally, examine the shore display through the lens of Age of Information,
:math:`\Delta(t) = t - t_{\text{gen}}^{\text{latest}}(t)`. When sequence 0
arrives via satellite at 96.421 s, sequences 1–3 have already been displayed;
the late arrival enriches the historical archive but cannot reduce
:math:`\Delta(t)`. One trace thus answers three separate questions: which
bearer won the local utility score, which records met their deadlines, and
which arrivals actually refreshed the operator's display.

Inspecting Multi-Bearer Messages in Qtenv
-----------------------------------------

Run ``WeightedEnergy`` in Qtenv past ``50 s`` to watch terrestrial VDE
bulletins, satellite signaling, and shore-bound observations traverse the
multi-bearer network:

.. figure:: figures/qtenv-adaptive-packets.png
   :align: center
   :width: 92%
   :alt: Live Qtenv capture of WeightedEnergy showing VDE-TER bulletin broadcasts from baseStation to vessel and satellite in event #1092 at 50.560 s.

   Live Qtenv view of ``WeightedEnergy`` at ``50.560 s``. Event ``#1092``
   broadcasts ``VDE-TER bulletin`` (protocol ``VDES Terrestrial VHF``) from
   ``baseStation`` to ``vessel`` and ``satellite`` across the shared VHF
   medium; stepping forward through ``64–98 s`` shows the gateway's acoustic
   ingress, VDE-SAT uplink for sequence 0, and VDE-TER handoffs for sequences
   1–3 in the same packet log.

Reproducing the Comparison
--------------------------

Enable ``AdaptiveObservationShowcase`` and build INET. From
``showcases/maritimegatewayvde/adaptive``, run all 17 configurations at seed
set 0 (the nine additional controls verify agreement or hold one node's choice
fixed to isolate the other):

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

Open ``WeightedEnergy.csv`` and trace source 42, sequence 0 from ``sent`` to
``receipt``, matching ``completion`` by both bearer and request ID (since
terrestrial and satellite services can both issue request 1 independently).
See the :download:`comparison notes <../comparison.md>` and the
:doc:`single terrestrial path <../../doc/index>`.
