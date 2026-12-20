Deciding when a waypoint is reached
===================================

Can an AUV declare success while still outside the survey radius? The naive
controller did so at seven of twelve arrivals. Allowing for position uncertainty
eliminated those errors in the nominal runs but delayed completion.

.. figure:: route-scenario.svg
   :width: 100%
   :alt: The vehicle compares its estimated distance with a 1.1 m acceptance radius.

   The vehicle compares its estimated distance with a 1.1 m acceptance radius. Schematic, not to scale.

How it works
------------

Every 0.25 s the controller can command a step of up to 1 m. It pauses at high
uncertainty and resumes as the estimate improves. To accept a waypoint, estimated 3D
distance plus 1.5 times position uncertainty must fit within 1.1 m. At 0.4 m
uncertainty that leaves just 0.5 m for estimated distance.

What changed
------------

.. figure:: waypoint-navigation-comparison.svg
   :width: 100%
   :alt: Mean time to complete four waypoints (s), Naive 16.75, Guarded 27.08, GuardedAdaptive 29.83, GuardedOutage 35.00.

   Three runs per configuration, using seeds 0, 1 and 2. Values are means of the per-run results.

The checker uses true position at acceptance. The guarded outage runs also had zero
misses. Combining the guard with adaptive ranging left one miss in twelve. With no
ranges the guarded vehicle accepted no waypoint within 60 s, so it has no completion
time to plot.

The guard is a decision rule with a tunable margin. It gives no guaranteed
probability of arrival, and commanded steps omit vehicle dynamics.

Run one configuration
---------------------

Follow the :ref:`maritime setup instructions <maritime-study-setup>`.
From the INET root, run ``Guarded`` for seeds 0, 1 and 2.
The subshell prints the results directory and leaves you at the root.

.. code-block:: bash

   (
       cd showcases/underwaterranging || exit 1
       results=$(mktemp -d) || exit 1
       echo "$results"
       inet --release -u Cmdenv -f waypoint-navigation.ini -c Guarded \
           -r 0..2 --result-dir="$results"
   )

Reproduce the comparison
------------------------

Compare ``Naive`` with ``Guarded``. ``missionTime`` is the simulation
time of the fourth acceptance. Count ``outsideTolerance`` whenever the
true distance at acceptance exceeds 1.1 m. Sum the three runs to count
misses across twelve arrivals. Compare ``NaiveOutage`` with
``GuardedOutage`` for the interrupted route.

Run the :ref:`complete navigation suite <maritime-study-results>`
once. To repeat just this analysis on its 36 saved runs, use the same
shell at the INET root.

.. code-block:: bash

   python3 showcases/underwaterranging/check_waypoint_navigation.py \
       "$campaign/results/waypoint-navigation/waypoint-navigation"

The measurements are also in ``$campaign/results/waypoint-navigation/checker.log``.
Inspect the :download:`waypoint-navigation.ini <../waypoint-navigation.ini>` configuration and
:download:`check_waypoint_navigation.py <../check_waypoint_navigation.py>` in
``showcases/underwaterranging``. The
:download:`experiment notes <../WAYPOINT-NAVIGATION.md>` give the full set of cases.
See the :download:`diagnostic plots <figures/waypoint-navigation-results.svg>` for additional measurements.

Continue with :doc:`anchor-selection`.
