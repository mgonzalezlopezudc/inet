Two vehicles, one preferred task
================================

What happens when both autonomous underwater vehicles (AUVs) prefer the nearer task?
Exchanging costs lets them choose distinct targets while minimizing combined travel.

.. figure:: pair-scenario.svg
   :width: 100%
   :alt: Two vehicles can take straight or swapped routes to two tasks.

   Two vehicles can take straight or swapped routes to two tasks. Schematic, not to scale.

How it works
------------

The vehicles start 2 m apart at 10 m depth. At 1 and 1.4 s they send 21-byte bids
with both costs. Only bids received before 2 s count. After receiving its peer’s bid, each compares the two assignments
independently. Equal costs favor assigning task 0 to rank 0. A missing bid makes that
vehicle wait.

What changed
------------

.. figure:: task-allocation-comparison.svg
   :width: 100%
   :alt: Vehicles assigned in the first round, TaskMatched 2, TaskLoss 1, TaskCollision 0.

   One deterministic scenario per configuration. Each bar shows run 0.

The selected routes total 22.806 m versus 24.340 m for the swapped assignment. With
one-way loss, one vehicle takes task 0 while the other waits. Both can act in the
next round. With colliding broadcasts neither can decide.

Matching minimizes the sum of straight-line distances. It does not check whether the
routes cross or whether both peers learned the same outcome.

Run one configuration
---------------------

Follow the :ref:`maritime setup instructions <maritime-study-setup>`.
From the INET root, run ``TaskMatched`` once (run 0).
The subshell prints the results directory and leaves you at the root.

.. code-block:: bash

   (
       cd showcases/maritimecooperation || exit 1
       results=$(mktemp -d) || exit 1
       echo "$results"
       inet --release -u Cmdenv -f omnetpp.ini -c TaskMatched \
           -r 0 --result-dir="$results"
   )

Reproduce the comparison
------------------------

Compare ``TaskMatched``, ``TaskLoss`` and ``TaskCollision``. Each tuple
in the log gives one vehicle's decisions over successive rounds. Count
nonnegative first entries across the two vehicles. Task 0 counts as an
assignment. The same checker also runs the crossing controls.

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
:download:`experiment notes <../TASKS.md>` give the full set of cases.
See the :download:`diagnostic plots <task-allocation.png>` for additional measurements.

Continue with :doc:`avoidance`.
