Following a leader and confirming a berth
=========================================

When is prediction enough, and when must a vehicle wait for confirmation? Followers
can extrapolate a moving leader’s position. A docking vehicle needs explicit
permission before drawing power.

.. figure:: triangle-scenario.svg
   :width: 100%
   :alt: Two followers occupy slots behind a moving leader.

   The diagram shows the formation experiment. Schematic, not to scale.

How it works
------------

Two followers aim for offsets of 4 m behind and 3 m to either side of the leader.
Each updates its desired position from acoustic reports. Slot error measures the
distance to the intended position relative to the actual leader.

What changed
------------

.. figure:: formation-docking-comparison.svg
   :width: 100%
   :alt: Root mean square slot error (m), FormationTriangle 1.368, FormationHoldLast 1.981, FormationBlackout 3.608, FormationStale 13.957.

   One deterministic scenario per configuration. Each bar shows run 0.

Using velocity improved on holding the last reported position. A blackout makes the
estimate less useful. Rejecting stale reports throughout gave the largest error of
these four cases.

In the separate Docking run a station grants a time-limited reservation, then
confirms arrival. Charging at 3 W for 5 s increases stored energy from 25 to 40 J.
DockingLostConfirmation ends at 25 J. A reservation alone cannot start charging. The
model abstracts mechanical capture and alignment.

Reproduce the comparison
------------------------

Follow the :doc:`maritime setup instructions <../../maritime/index>`.
From the INET root, run ``FormationTriangle`` and keep the printed results path.

.. code-block:: shell

   cd showcases/maritimecooperation
   results=$(mktemp -d)
   echo "$results"
   inet --release -u Cmdenv -f formation-docking.ini -c FormationTriangle \
       -r 0 --result-dir="$results"

For the full comparison, run the ``cooperation`` campaign from the
repository root. See the :download:`experiment notes <../FORMATION-DOCKING.md>` for
model settings and checker details, and the :download:`diagnostic plots <formation-docking.png>`
for the other measurements.

Continue with :doc:`energy-shared-dock`.
