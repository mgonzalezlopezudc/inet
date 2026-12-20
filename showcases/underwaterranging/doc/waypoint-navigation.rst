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

Reproduce the comparison
------------------------

Follow the :doc:`maritime setup instructions <../../maritime/index>`.
From the INET root, run ``Guarded`` and keep the printed results path.

.. code-block:: shell

   cd showcases/underwaterranging
   results=$(mktemp -d)
   echo "$results"
   inet --release -u Cmdenv -f waypoint-navigation.ini -c Guarded \
       -r 0..2 --result-dir="$results"

For the full comparison, run the ``navigation`` campaign from the
repository root. See the :download:`experiment notes <../WAYPOINT-NAVIGATION.md>` for
model settings and checker details, and the :download:`diagnostic plots <figures/waypoint-navigation-results.svg>`
for the other measurements.

Continue with :doc:`anchor-selection`.
