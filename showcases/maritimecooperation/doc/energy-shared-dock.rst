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

.. figure:: survey-energy.svg
   :width: 100%
   :alt: The direct mission drains the battery before 14 s. Charging first lets the vehicle return with 18.41 J.

   Run 0 of ``EnergyMission`` and ``EnergyMissionUnaware``. Lines join
   battery samples and the integrated balance at 40 s. The dot marks
   the return at 32.855 s.

The last recorded sample in ``EnergyMission`` is 17 J at 38.496 s.
The 0.25 W idle load then consumes another 0.376 J before 40 s.
Use the checker's final balance when comparing the bars.

Run one configuration
---------------------

Follow the :ref:`maritime setup instructions <maritime-study-setup>`.
From the INET root, run ``EnergyMission`` once (run 0).
The subshell prints the results directory and leaves you at the root.

.. code-block:: bash

   (
       cd showcases/maritimecooperation || exit 1
       results=$(mktemp -d) || exit 1
       echo "$results"
       inet --release -u Cmdenv -f energy-shared-dock.ini -c EnergyMission \
           -r 0 --result-dir="$results"
   )

Reproduce the comparison
------------------------

Compare ``EnergyMissionUnaware`` with ``EnergyMission`` at 30 J before
changing the initial energy in ``EnergyMissionSufficient``. The bars
use the energy balance at 40 s. For the queue comparison, read waits in
service order for ``SharedDockFifo`` and ``SharedDockPriority``.

Run the :ref:`complete cooperation suite <maritime-study-results>`
once. To repeat just this analysis on its 14 saved runs, use the same
shell at the INET root.

.. code-block:: bash

   python3 showcases/maritimecooperation/check_energy_shared_dock.py \
       "$campaign/results/energy-shared-dock/energy-shared-dock"

The measurements are also in ``$campaign/results/energy-shared-dock/checker.log``.
Inspect the :download:`energy-shared-dock.ini <../energy-shared-dock.ini>` configuration and
:download:`check_energy_shared_dock.py <../check_energy_shared_dock.py>` in
``showcases/maritimecooperation``. The
:download:`experiment notes <../ENERGY-SHARED-DOCK.md>` give the full set of cases.
See the :download:`diagnostic plots <energy-shared-dock.png>` for additional measurements.

Redraw the time series
~~~~~~~~~~~~~~~~~~~~~~

With Matplotlib installed, run this from the same shell. The SVG goes
into ``$campaign/results``.

.. code-block:: bash

   PYTHONPATH=showcases/maritimecooperation python3 - "$campaign/results" <<'PY'
   from pathlib import Path
   import sys
   import matplotlib.pyplot as plt
   from check_energy_shared_dock import check

   root = Path(sys.argv[1])
   data, results = check(root / "energy-shared-dock/energy-shared-dock")
   plt.style.use("showcases/maritime/figures.mplstyle")
   plt.rcParams["svg.hashsalt"] = "maritime"
   fig, ax = plt.subplots(figsize=(8, 3.6), layout="constrained")
   for cfg, label in [("EnergyMission", "Charge first"),
                      ("EnergyMissionUnaware", "Skip dock")]:
       samples = data[cfg]["second.energyStorage", "residualEnergyCapacity:vector"]
       t, energy = zip(*samples, (40e9, results[cfg][4]))
       ax.plot([x/1e9 for x in t], energy, lw=2.5, label=label)
   returned_ns, *_, remaining = results["EnergyMission"]
   returned = returned_ns / 1e9
   ax.plot(returned, remaining, "o", color="#ad501d")
   ax.text(returned, remaining + 4, "Return", ha="center", color="#ad501d")
   ax.set(xlabel="Time (s)", ylabel="Stored energy (J)", xlim=(0, 40), ylim=(0, 70))
   ax.legend(frameon=False)
   ax.grid(axis="y", alpha=0.5)
   fig.savefig(root / "survey-energy.svg", metadata={"Date": None})
   PY
   sed -i 's/[[:blank:]]*$//' "$campaign/results/survey-energy.svg"

Continue with :doc:`../../maritime/energy`.
