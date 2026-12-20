Which anchor should answer next?
================================

Does selecting the most informative anchor outperform a fixed rotation? At 63
requests it improved root mean square position error (RMSE), especially with uneven geometry. At 16
requests the ranking reversed.

.. figure:: survey-scenario.svg
   :width: 100%
   :alt: The vehicle ranges to three shallow anchors and a deeper fourth anchor.

   The vehicle ranges to three shallow anchors and a deeper fourth anchor. Schematic, not to scale.

How it works
------------

For each candidate the vehicle predicts how much a range would reduce the sum of
position variances, accounting for correlations with range bias. It prefers the
largest reduction but prioritizes anchors overdue for a revisit after 12 s.
Sparse runs add 2 s between acquisitions. The schematic shows the baseline.
In the uneven layout, three anchors cluster within 4 m of one another.

What changed
------------

.. figure:: anchor-selection-comparison.svg
   :width: 100%
   :alt: Mean position RMSE (m), Rotation · fast 0.475, Information · fast 0.435, Rotation · sparse 0.727, Information · sparse 0.780, Rotation · uneven 0.848, Information · uneven 0.685.

   Three runs per configuration, using seeds 0, 1 and 2. Values are means of the per-run results.

Compare RoundRobin and Information within each pair. A large predicted benefit can
keep drawing requests to an unreachable anchor. In the single-anchor outage,
deferring a failed anchor for 5 s reduced failures from 18 to 3 and RMSE from 0.521
to 0.464 m.

The score estimates the value of one successful observation. It cannot anticipate
future motion, packet loss or the best sequence over the whole mission.

Reproduce the comparison
------------------------

Follow the :doc:`maritime setup instructions <../../maritime/index>`.
From the INET root, run ``Information`` and keep the printed results path.

.. code-block:: shell

   cd showcases/underwaterranging
   results=$(mktemp -d)
   echo "$results"
   inet --release -u Cmdenv -f anchor-selection.ini -c Information \
       -r 0..2 --result-dir="$results"

For the full comparison, run the ``navigation`` campaign from the
repository root. See the :download:`experiment notes <../ANCHOR-SELECTION.md>` for
model settings and checker details, and the :download:`diagnostic plots <figures/anchor-selection-results.svg>`
for the other measurements.

Continue with :doc:`../../maritimecooperation/doc/task-allocation`.
