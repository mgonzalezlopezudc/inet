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
m, or when feedback exceeds 0.75 s in age, it returns to back-to-back exchanges. Between thresholds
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

Reproduce the comparison
------------------------

Follow the :doc:`maritime setup instructions <../../maritime/index>`.
From the INET root, run ``Adaptive`` and keep the printed results path.

.. code-block:: shell

   cd showcases/underwaterranging
   results=$(mktemp -d)
   echo "$results"
   inet --release -u Cmdenv -f adaptive-fusion.ini -c Adaptive \
       -r 0..2 --result-dir="$results"

For the full comparison, run the ``navigation`` campaign from the
repository root. See the :download:`experiment notes <../ADAPTIVE-RANGING.md>` for
model settings and checker details, and the :download:`diagnostic plots <figures/adaptive-ranging-results.svg>`
for the other measurements.

Continue with :doc:`waypoint-navigation`.
