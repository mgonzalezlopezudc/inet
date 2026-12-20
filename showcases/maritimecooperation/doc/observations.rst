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

Reproduce the comparison
------------------------

Follow the :doc:`maritime setup instructions <../../maritime/index>`.
From the INET root, run ``Tracking`` and keep the printed results path.

.. code-block:: shell

   cd showcases/maritimecooperation
   results=$(mktemp -d)
   echo "$results"
   inet --release -u Cmdenv -f observations.ini -c Tracking \
       -r 0 --result-dir="$results"

For the full comparison, run the ``cooperation`` campaign from the
repository root. See the :download:`experiment notes <../OBSERVATIONS.md>` for
model settings and checker details, and the :download:`diagnostic plots <observations.png>`
for the other measurements.

Continue with :doc:`formation-docking`.
