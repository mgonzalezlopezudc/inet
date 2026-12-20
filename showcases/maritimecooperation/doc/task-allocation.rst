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

Reproduce the comparison
------------------------

Follow the :doc:`maritime setup instructions <../../maritime/index>`.
From the INET root, run ``TaskMatched`` and keep the printed results path.

.. code-block:: shell

   cd showcases/maritimecooperation
   results=$(mktemp -d)
   echo "$results"
   inet --release -u Cmdenv -f omnetpp.ini -c TaskMatched \
       -r 0 --result-dir="$results"

For the full comparison, run the ``cooperation`` campaign from the
repository root. See the :download:`experiment notes <../TASKS.md>` for
model settings and checker details, and the :download:`diagnostic plots <task-allocation.png>`
for the other measurements.

Continue with :doc:`avoidance`.
