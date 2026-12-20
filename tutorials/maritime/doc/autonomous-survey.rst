Can an autonomous vehicle finish a survey?
===========================================

A vehicle can declare every waypoint reached and still miss its sampling
sites. A fleet can have enough vehicles for every task and still leave
all tasks unassigned. In four paired experiments, use recorded positions,
decisions and battery measurements to decide what counts as success.

Run the comparisons
-------------------

Start Bash at the INET root with the OMNeT++ and INET environments loaded,
Python 3 and NumPy available, and a release build with
``SyntheticAcousticRangingExchange``, ``RuntimeRoutingShowcase`` and
``CooperativeUnderwaterNetworking`` and their dependencies enabled.

Run this setup once. Keep the same shell for all four exercises. Each
call runs two configurations in a subshell and saves their outputs in
separate directories under the printed path.

.. code-block:: bash

   results=$(mktemp -d)
   echo "$results"
   run_pair() (
       set -e
       cd "showcases/$1"
       for cfg in "$4" "$5"; do
           inet --release -u Cmdenv -f "$2" -c "$cfg" -r "$3" \
               --result-dir="$results/$cfg"
       done
   )

The first two exercises pair repetitions 0, 1 and 2 by seed. The last
two use run 0. Together they run 16 simulations. Each starts from its
own configuration. No estimate, assignment or battery carries over.

1. Can the vehicle correct accumulated drift?
---------------------------------------------

In ``AcousticFusionStudy``, a vehicle follows a 40 s trace starting at
(5, 5, −12) m. Its filter starts at (5.7, 4.3, −11) m. The recorded
motion has a synthetic velocity bias. The filter has no control over the
route in this exercise.

.. figure:: /showcases/underwaterranging/doc/survey-scenario.svg
   :width: 100%
   :alt: A moving vehicle exchanges acoustic ranging packets with four surveyed anchors at two depths.

   The route stays fixed while the observations used by the filter change.

**Predict** whether the initial offset or the accumulated motion error
will dominate if the filter ignores both pressure depth and acoustic
ranges. Compare the estimate with simulated truth at each sample. Square
the three coordinate errors, sum them, average over time samples and
take the square root to obtain the 3D root mean square error (RMSE).

.. code-block:: bash

   run_pair underwaterranging fusion.ini 0..2 DeadReckoning Fused
   PYTHONPATH=showcases/underwaterranging python3 - "$results" <<'PY'
   from pathlib import Path
   import sys
   root = Path(sys.argv[1])
   from check_fusion import read_vectors, series
   import numpy as np
   for cfg in ("DeadReckoning", "Fused"):
       for path in sorted((root / cfg).glob("*.vec")):
           v = read_vectors(path)
           t, xyz = series(v, "sensor", "truthX", "truthY", "truthZ")
           u, est = series(v, "fusion", "estimateX", "estimateY", "estimateZ")
           np.testing.assert_array_equal(t, u)
           print(path.stem, np.sqrt(np.mean(np.sum((xyz - est)**2, axis=1))))
   PY

**Check** the RMSE in metres for each seed.

.. csv-table::
   :header: "Configuration", "0", "1", "2", "Mean"

   DeadReckoning, 6.269, 6.128, 5.588, 5.995
   Fused, 0.421, 0.441, 0.563, 0.475

The initial offset is about 1.41 m. Integrating biased motion alone
produces a much larger error. Depth and ranges together reduce it on all
three seeds. To isolate the contribution of depth, compare
``MotionDepth`` in the :doc:`fusion study </showcases/underwaterranging/doc/fusion>`.

2. Does earlier completion mean better sampling?
------------------------------------------------

In ``AcousticFusionStudy``, start again at (5, 5, −12) m with the same
filter offset. This time the controller moves the vehicle through four
waypoints, ending at the starting point. Both policies use fused estimates.

**Predict** which policy finishes first and which makes fewer false
arrivals. ``Naive`` accepts an estimated distance of at most 1.10 m.
``Guarded`` adds an uncertainty margin and can pause motion. Check the
true distance at each acceptance, including the last one.

.. code-block:: bash

   run_pair underwaterranging waypoint-navigation.ini 0..2 Naive Guarded
   PYTHONPATH=showcases/underwaterranging python3 - "$results" <<'PY'
   from pathlib import Path
   import sys
   root = Path(sys.argv[1])
   from check_fusion import read_vectors, series
   from check_waypoint_navigation import WAYPOINTS, TOLERANCE
   import numpy as np
   for cfg in ("Naive", "Guarded"):
       for path in sorted((root / cfg).glob("*.vec")):
           v = read_vectors(path)
           t, xyz = series(v, "sensor", "truthX", "truthY", "truthZ")
           times, ids = v["controller", "completedWaypoint"].T
           np.testing.assert_array_equal(ids, np.arange(len(WAYPOINTS)))
           rows = np.searchsorted(t, times)
           np.testing.assert_array_equal(t[rows], times)
           errors = np.linalg.norm(xyz[rows] - WAYPOINTS, axis=1)
           print(path.stem, times[-1], sum(errors > TOLERANCE + 1e-9))
   PY

**Check** the fourth acceptance time in seconds and the number of
acceptances outside the 1.10 m radius.

.. csv-table::
   :header: "Policy", "Times for seeds 0, 1, 2", "Misses for seeds 0, 1, 2"

   Naive, "16.50, 16.00, 17.75", "3, 2, 2"
   Guarded, "27.00, 27.00, 27.25", "0, 0, 0"

Guarding added 10.33 s on average and avoided all seven misses across
12 arrivals. That result depends on the route and sensor errors. Try
the :doc:`anchor outage </showcases/underwaterranging/doc/waypoint-navigation>`
to see how uncertainty affects motion when ranges disappear.

3. Can the fleet recover from missing bids?
-------------------------------------------

In ``CooperativeFleetTasks``, three vehicles start at x = 0 m, with
y = 0, 2 and 4 m at 10 m depth. Each knows its own simulated position
and broadcasts costs for three tasks. Each needs all cost rows to commit.

.. figure:: /showcases/maritimecooperation/doc/fleet-scenario.svg
   :width: 100%
   :alt: One vehicle broadcasts its bid over the acoustic channel to two peers.

   Each vehicle builds its own view of the bids it received.

**Predict** whether the first decision can succeed when noise disrupts
the exchange from 1 to 3.1 s. Will the fleet need to restart? Read
``taskSelected`` at both decisions. A value of −1 means no commitment.
Zero is a valid task ID.

.. code-block:: bash

   run_pair maritimecooperation fleet-tasks.ini 0 FleetTaskNominal FleetTaskRecovery
   PYTHONPATH=showcases/maritimecooperation python3 - "$results" <<'PY'
   from pathlib import Path
   import sys
   root = Path(sys.argv[1])
   from check_cooperation import read, NANO
   for cfg in ("FleetTaskNominal", "FleetTaskRecovery"):
       data = read(root / cfg)
       for second in (3, 18):
           tasks = [task for i in range(3)
                    for t, task in data[f"vehicle[{i}].app[0]", "taskSelected:vector"]
                    if t == second * NANO]
           assert len(tasks) == 3
           print(cfg, second, tasks, sum(task >= 0 for task in tasks))
   PY

**Check** the counts at 3 and 18 s. The nominal fleet commits three
vehicles in each round. Under interference all three initially hold.
At 18 s the next exchange succeeds and the vehicles select tasks 0, 1
and 2. A commitment records a decision. It does not show that the
vehicle reached its site. Explore partial reception in the
:doc:`fleet study </showcases/maritimecooperation/doc/fleet-autonomy>`.

In ``FleetTaskRecovery``, Cmdenv may warn that the fixed
``backgroundNoise.power`` setting had no effect. This configuration
uses ``AcousticBackgroundNoise`` with a time-dependent noise scale.

4. Is there enough energy to return?
-------------------------------------

In ``CooperativeVehicles``, the vehicle starts at (0, 4, −10) m with
30 J in a 100 J battery. It must visit (20, 4, −10) m and return.
A station at (10, 0, −10) m can supply 8 W for 6 s.

**Predict** whether skipping the dock saves enough time to finish.
At 2 m/s, the direct 40 m round trip needs 20 s of motion. Propulsion
alone draws 2 W. Check for mission completion (vehicle state 12)
separately from the last battery sample. The single-run energy check
integrates power through the 40 s simulation horizon.

.. code-block:: bash

   run_pair maritimecooperation energy-shared-dock.ini 0 EnergyMissionUnaware EnergyMission
   PYTHONPATH=showcases/maritimecooperation python3 - "$results" <<'PY'
   from pathlib import Path
   import sys
   root = Path(sys.argv[1])
   from check_cooperation import read, NANO
   from check_energy_shared_dock import energy_case
   for cfg in ("EnergyMissionUnaware", "EnergyMission"):
       data = read(root / cfg)
       states = data["second.app[0]", "dockState:vector"]
       t, joules = data["second.energyStorage", "residualEnergyCapacity:vector"][-1]
       print(cfg, "return (s)", [s/NANO for s, state in states if state == 12])
       print("last sample (s, J)", t/NANO, joules)
       energy_case(cfg, data)
   PY

**Check** that ``EnergyMissionUnaware`` reaches the survey site but
exhausts its battery at 13.778 s on the return leg. Its return list is
empty. ``EnergyMission`` charges first, returns at 32.855 s and finishes
the simulation with 30 + 48 − 61.376 = 16.624 J.

Why does the last sample show 17 J? Storage records changes in 0.5 J
steps. The last sample occurs at 38.496 s. The vehicle still draws
0.25 W while idle, consuming another 0.376 J before 40 s. Use the
integrated balance when comparing energy at a common end time.

For a second vehicle competing for the berth, try the
:doc:`shared dock study </showcases/maritimecooperation/doc/energy-shared-dock>`.
Check access to the charger before attributing a failed return to battery size.
