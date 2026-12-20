When should a crossing vehicle yield?
=====================================

Can two vehicles avoid a close pass using only periodic acoustic reports? Yielding
increased their sampled minimum separation from 0.283 to 4.201 m at the cost of six
seconds of travel time.

.. figure:: cross-scenario.svg
   :width: 100%
   :alt: An eastbound vehicle crosses the path of a northbound peer.

   An eastbound vehicle crosses the path of a northbound peer. Schematic, not to scale.

How it works
------------

At the same depth, one vehicle heads east and the other north at 1 m/s. Each sends a
56-byte position and velocity report once a second. The yielding vehicle projects
closest approach over 8 s. If separation would fall below 2 m and stopping is safe,
it holds for at least 6 s.

What changed
------------

.. figure:: avoidance-comparison.svg
   :width: 100%
   :alt: Minimum sampled separation (m), AvoidanceDisabled 0.283, AvoidanceYield 4.201, AvoidanceStale 0.283, AvoidanceResumeAfterLoss 4.201.

   One deterministic scenario per configuration. Each bar shows run 0.

Rejecting reports older than 100 ms leaves the vehicle unable to act in time. With
fresh reports the last arrival shifts from 10.9 to 16.9 s. Losing the report needed
to resume delays arrival further to 19.9 s.

The probe samples every 50 ms. A sampled minimum can miss a closer pass between
observations. The model also permits immediate stopping.

Run one configuration
---------------------

Follow the :ref:`maritime setup instructions <maritime-study-setup>`.
From the INET root, run ``AvoidanceYield`` once (run 0).
The subshell prints the results directory and leaves you at the root.

.. code-block:: bash

   (
       cd showcases/maritimecooperation || exit 1
       results=$(mktemp -d) || exit 1
       echo "$results"
       inet --release -u Cmdenv -f omnetpp.ini -c AvoidanceYield \
           -r 0 --result-dir="$results"
   )

Reproduce the comparison
------------------------

Compare ``AvoidanceDisabled`` with ``AvoidanceYield``. The reported
minimum uses true vehicle separation sampled every 50 ms. Check the last
``waypointReached`` time separately to see the cost of waiting. The same
checker also runs the task allocation controls.

Run the :ref:`complete cooperation suite <maritime-study-results>`
once. To repeat just this analysis on its 15 saved runs, use the same
shell at the INET root.

.. code-block:: bash

   python3 showcases/maritimecooperation/check_cooperation.py \
       "$campaign/results/cooperation/omnetpp"

The measurements are also in ``$campaign/results/cooperation/checker.log``.
Inspect the :download:`omnetpp.ini <../omnetpp.ini>` configuration and
:download:`check_cooperation.py <../check_cooperation.py>` in
``showcases/maritimecooperation``. The
:download:`experiment notes <../NAVIGATION.md>` give the full set of cases.
See the :download:`diagnostic plots <avoidance.png>` for additional measurements.

Continue with :doc:`observations`.
