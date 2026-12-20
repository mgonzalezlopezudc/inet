Fleet allocation and leader recovery
====================================

Can three vehicles recover after an entire bidding round fails? In the recovery run
all three wait at 3 s. By 18 s each has independently selected a different task.

.. figure:: fleet-scenario.svg
   :width: 100%
   :alt: Three vehicles exchange bids over pairwise acoustic links.

   Three vehicles exchange bids over pairwise acoustic links. Schematic, not to scale.

How it works
------------

Each vehicle broadcasts a 29-byte row of costs for three tasks. A vehicle needs a
complete set of rows for the current round. It maximizes the number of feasible
assignments and then minimizes the sum of individually rounded millimetre costs. Each vehicle
acts only on its own assignment.

What changed
------------

.. figure:: fleet-autonomy-comparison.svg
   :width: 100%
   :alt: Vehicles committed at 3 s, FleetTaskNominal 3, FleetTaskAsymmetricLoss 1, FleetTaskCollision 0, FleetTaskRecovery 0.

   One deterministic scenario per configuration. Each bar shows run 0.

Under asymmetric loss one vehicle can decide while the other two wait. In the
recovery case the second round delivers all six peer rows. No central coordinator
needs to redistribute the tasks.

Leader election is a separate experiment in fleet-formation.ini. In
FleetFormationRejoin a strict majority of the three-member roster requires two votes.
Leader 0 fails at 15 s. Rank 1 leads at 29 s. Rank 0 restarts at 35 s and leads again
at 49 s. These synchronized rounds do not establish agreement under arbitrary
partitions.

Reproduce the comparison
------------------------

Follow the :doc:`maritime setup instructions <../../maritime/index>`.
From the INET root, run ``FleetTaskRecovery`` and keep the printed results path.

.. code-block:: shell

   cd showcases/maritimecooperation
   results=$(mktemp -d)
   echo "$results"
   inet --release -u Cmdenv -f fleet-tasks.ini -c FleetTaskRecovery \
       -r 0 --result-dir="$results"

For the full comparison, run the ``cooperation`` campaign from the
repository root. See the :download:`experiment notes <../FLEET-AUTONOMY.md>` for
model settings and checker details, and the :download:`diagnostic plots <fleet-autonomy.png>`
for the other measurements.

Continue with :doc:`../../maritime/fleet`.
