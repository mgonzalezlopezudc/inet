How long should a vehicle charge?
=================================

Can a shorter charge still leave enough energy to return? Adaptive
charging saved about one second in the nominal mission. A two-second cap prevented
completion.

.. figure:: dock-scenario.svg
   :width: 100%
   :alt: The vehicle reserves a berth before heading to the survey point.

   The diagram shows the charging decision on the survey route. Schematic, not to scale.

How it works
------------

The controller compares the estimated mission requirement with available energy. It
converts the deficit into charging time and limits it by the remaining reservation,
leaving time to clear the berth. At 8 W, 4.967 s supplies about 39.74 J.

What changed
------------

.. figure:: adaptive-reliable-dock-comparison.svg
   :width: 100%
   :alt: Energy received at the berth (J), AdaptiveFixed 48.000, AdaptiveCharge 39.737, AdaptivePartial 16.000.

   One deterministic scenario per configuration. Each bar shows run 0.

The six-second AdaptiveFixed baseline finishes at 32.855 s.
AdaptiveCharge finishes at 31.822 s. AdaptivePartial accepts the limited charge but
cannot fund the mission. Less time at the dock is useful only if the return remains
feasible.

A separate lost-grant pair tests retries. ReliableGrantOff receives no energy and the
reservation expires at 20.5 s. ReliableGrantOn receives 15 J and completes at 14.355
s. The station becomes free at 14.559 s when the release arrives. Retries are bounded
and can still fail.

Reproduce the comparison
------------------------

Follow the :doc:`maritime setup instructions <../../maritime/index>`.
From the INET root, run ``AdaptiveCharge`` and keep the printed results path.

.. code-block:: shell

   cd showcases/maritimecooperation
   results=$(mktemp -d)
   echo "$results"
   inet --release -u Cmdenv -f adaptive-reliable-dock.ini -c AdaptiveCharge \
       -r 0 --result-dir="$results"

For the full comparison, run the ``cooperation`` campaign from the
repository root. See the :download:`experiment notes <../ADAPTIVE-RELIABLE-DOCK.md>` for
model settings and checker details, and the :download:`diagnostic plots <adaptive-reliable-dock.png>`
for the other measurements.

Continue with :doc:`../../maritime/energy`.
