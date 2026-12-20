An energy-aware survey mission
==============================

A vehicle has 30 J and needs a charging stop to finish its survey. Which message
actually starts charging?

.. video:: ../maritimecooperation/doc/energy-mission.mp4
   :width: 100%
   :align: center

``EnergyMission``, run 0. Follow request, grant, arrival, confirmation and release. The replay gives each
step equal screen time and labels application send and receive
times.

What to watch
-------------

The grant reaches the vehicle at 0.919 s. Charging waits for confirmation at 6.855 s.
Six seconds at 8 W add 48 J. The vehicle then clears the berth and the dock receives
its release at 16.561 s. The clip ends there. Survey return occurs later at 32.855 s.

Try the comparison
------------------

With the release build and the OMNeT++ and INET environments loaded,
start from the repository root.

.. code-block:: shell

   cd showcases/maritimecooperation
   results=$(mktemp -d)
   echo "$results"
   inet --release -u Cmdenv -f energy-shared-dock.ini -c EnergyMission \
       -r 0 --result-dir="$results"

Compare EnergyMissionUnaware. Check mission completion alongside final battery
energy. A vehicle that declines to travel may preserve energy without completing its
survey.

To inspect the events behind the replay, append ``--record-eventlog=true``
and ``--eventlog-options=message,module`` to the simulation command.
In the results directory, compare ``dockMessageSent`` and
``dockMessageReceived`` in the vector file with the ``chargingPower`` transitions.

Explore :doc:`../maritimecooperation/doc/energy-shared-dock` or :doc:`choose another demonstration <index>`.
