From acoustic observations to target tracking
=============================================

How much does a target move while its report travels? Projecting the reported
position forward using velocity estimated from successive reports reduced the mean tracking separation from 2.076 to
1.159 m.

.. figure:: track-scenario.svg
   :width: 100%
   :alt: A tracker projects the target beyond its reported position.

   The diagram shows the moving-target experiment. Schematic, not to scale.

How it works
------------

First, a stationary receiver uses synchronized clocks and four beacon positions. It
subtracts the 176 ms transmission duration of a 32-byte report before multiplying
propagation time by 1500 m/s. Localization produced 14 fixes, the first at 1.894 s.
Coplanar anchors produced none.

What changed
------------

.. figure:: observations-comparison.svg
   :width: 100%
   :alt: Mean tracker–target separation (m), TrackingHoldLast 2.076, Tracking 1.159, TrackingLoss 3.235, TrackingStale 13.917.

   One deterministic scenario per configuration. Each bar shows run 0.

In a separate moving-target experiment, both tracking policies accepted ten reports.
Velocity prediction reduced root mean square position error at reception from 0.178 to 0.057 m. With loss
only seven reports arrived in time. The stale control accepted none.

Prediction assumes constant velocity between updates. The beacon study requires clock
synchronization and calibrated packet duration. It does not supply the tracker’s
local position.

Run one configuration
---------------------

Follow the :ref:`maritime setup instructions <maritime-study-setup>`.
From the INET root, run ``Tracking`` once (run 0).
The subshell prints the results directory and leaves you at the root.

.. code-block:: bash

   (
       cd showcases/maritimecooperation || exit 1
       results=$(mktemp -d) || exit 1
       echo "$results"
       inet --release -u Cmdenv -f observations.ini -c Tracking \
           -r 0 --result-dir="$results"
   )

Reproduce the comparison
------------------------

Compare ``TrackingHoldLast`` with ``Tracking``. The bars average true
separation at 50 ms intervals over 20 s. Report RMSE instead measures
target position error at accepted receptions. With no accepted reports
that metric is undefined. For beacon geometry compare ``Localization``
with ``LocalizationCoplanar``.

Run the :ref:`complete cooperation suite <maritime-study-results>`
once. To repeat just this analysis on its 9 saved runs, use the same
shell at the INET root.

.. code-block:: bash

   python3 showcases/maritimecooperation/check_observations.py \
       "$campaign/results/observations/observations"

The measurements are also in ``$campaign/results/observations/checker.log``.
Inspect the :download:`observations.ini <../observations.ini>` configuration and
:download:`check_observations.py <../check_observations.py>` in
``showcases/maritimecooperation``. The
:download:`experiment notes <../OBSERVATIONS.md>` give the full set of cases.
See the :download:`diagnostic plots <observations.png>` for additional measurements.

Continue with :doc:`formation-docking`.
