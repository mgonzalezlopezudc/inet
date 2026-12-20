Can the vehicle afford to return?
=================================

A vehicle starts with 30 J. Should it begin the survey immediately? Ignoring the
return budget drains the battery. Reserving a berth and charging first lets it return
at 32.855 s.

.. figure:: dock-scenario.svg
   :width: 100%
   :alt: The vehicle reserves a berth before heading to the survey point.

   The diagram shows the single-vehicle mission. Schematic, not to scale.

How it works
------------

The controller estimates the energy needed for travel, waiting and radio traffic. It
checks that it can reach the berth before requesting a reservation. Once the dock
confirms arrival, the vehicle draws 8 W for 6 s, then departs and releases the berth.

What changed
------------

.. figure:: energy-shared-dock-comparison.svg
   :width: 100%
   :alt: Battery energy at simulation end (J), EnergyMissionUnaware 0.000, EnergyMission 16.624, EnergyMissionSufficient 20.000.

   One deterministic scenario per configuration. Each bar shows run 0.

Over the run the battery receives 48 J and supplies 61.376 J. The residual at
simulation end is lower than the 18.410 J at return. Starting with 70 J instead
removes the charging stop and shortens the mission to 20.5 s.

With three clients and one berth, first-come service gives order 0, 1, 2.
Prioritizing vehicle 2 cuts its wait from 23.741 to 10.870 s but raises vehicle 1’s
wait from 11.871 to 28.030 s. These queue-only experiments measure service, not
survey completion.

Reproduce the comparison
------------------------

Follow the :doc:`maritime setup instructions <../../maritime/index>`.
From the INET root, run ``EnergyMission`` and keep the printed results path.

.. code-block:: shell

   cd showcases/maritimecooperation
   results=$(mktemp -d)
   echo "$results"
   inet --release -u Cmdenv -f energy-shared-dock.ini -c EnergyMission \
       -r 0 --result-dir="$results"

For the full comparison, run the ``cooperation`` campaign from the
repository root. See the :download:`experiment notes <../ENERGY-SHARED-DOCK.md>` for
model settings and checker details, and the :download:`diagnostic plots <energy-shared-dock.png>`
for the other measurements.

Continue with :doc:`../../maritime/energy`.
