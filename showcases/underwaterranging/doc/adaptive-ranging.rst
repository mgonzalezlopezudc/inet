When should an AUV request another range?
=========================================

Can a vehicle send fewer requests without losing most of the benefit of ranging? In
40 s the adaptive controller sent 26 requests instead of 63. The root mean square
position error (RMSE)
increased from 0.475 to 0.656 m.

.. figure:: survey-scenario.svg
   :width: 100%
   :alt: The vehicle ranges to three shallow anchors and a deeper fourth anchor.

   The vehicle ranges to three shallow anchors and a deeper fourth anchor. Schematic, not to scale.

How it works
------------

The filter reports uncertainty in metres as the square root of the sum of its three
position variances. At or below 0.55 m the scheduler adds a 2 s gap. At or above 0.85
m, or when feedback reaches 0.75 s in age, it returns to back-to-back exchanges. Between thresholds
it keeps its current mode.

What changed
------------

.. figure:: adaptive-ranging-comparison.svg
   :width: 100%
   :alt: Requests per run, FixedFast 63, FixedRelaxed 16, Adaptive 26, AdaptiveOutage 36.

   Three runs per configuration, using seeds 0, 1 and 2. Values are means of the per-run results.

The relaxed schedule returned 15 valid ranges and 0.727 m RMSE. All 26 adaptive
requests succeeded in the nominal case. During the outage the vehicle tried more
often but obtained only 24 ranges and RMSE rose to 0.876 m.

Request counts measure channel use only indirectly. Estimating battery savings would
also require transmit, receive and idle power and time in each state.

Run one configuration
---------------------

Follow the :ref:`maritime setup instructions <maritime-study-setup>`.
From the INET root, run ``Adaptive`` for seeds 0, 1 and 2.
The subshell prints the results directory and leaves you at the root.

.. code-block:: bash

   (
       cd showcases/underwaterranging || exit 1
       results=$(mktemp -d) || exit 1
       echo "$results"
       inet --release -u Cmdenv -f adaptive-fusion.ini -c Adaptive \
           -r 0..2 --result-dir="$results"
   )

Reproduce the comparison
------------------------

Compare ``FixedFast`` and ``FixedRelaxed`` with ``Adaptive``. Count
requests sent in 40 s, including those without a usable reply. Compare
``valid_ranges`` separately. For the outage use ``FastOutage`` and
``RelaxedOutage`` as controls for ``AdaptiveOutage``.

Run the :ref:`complete navigation suite <maritime-study-results>`
once. To repeat just this analysis on its 36 saved runs, use the same
shell at the INET root.

.. code-block:: bash

   python3 showcases/underwaterranging/check_adaptive_fusion.py \
       "$campaign/results/adaptive-fusion/adaptive-fusion"

The measurements are also in ``$campaign/results/adaptive-fusion/checker.log``.
Inspect the :download:`adaptive-fusion.ini <../adaptive-fusion.ini>` configuration and
:download:`check_adaptive_fusion.py <../check_adaptive_fusion.py>` in
``showcases/underwaterranging``. The
:download:`experiment notes <../ADAPTIVE-RANGING.md>` give the full set of cases.
See the :download:`diagnostic plots <figures/adaptive-ranging-results.svg>` for additional measurements.

Continue with :doc:`waypoint-navigation`.
