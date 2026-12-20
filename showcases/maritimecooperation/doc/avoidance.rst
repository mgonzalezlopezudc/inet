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

Reproduce the comparison
------------------------

Follow the :doc:`maritime setup instructions <../../maritime/index>`.
From the INET root, run ``AvoidanceYield`` and keep the printed results path.

.. code-block:: shell

   cd showcases/maritimecooperation
   results=$(mktemp -d)
   echo "$results"
   inet --release -u Cmdenv -f omnetpp.ini -c AvoidanceYield \
       -r 0 --result-dir="$results"

For the full comparison, run the ``cooperation`` campaign from the
repository root. See the :download:`experiment notes <../NAVIGATION.md>` for
model settings and checker details, and the :download:`diagnostic plots <avoidance.png>`
for the other measurements.

Continue with :doc:`observations`.
