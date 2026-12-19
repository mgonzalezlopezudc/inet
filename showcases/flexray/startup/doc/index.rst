Coldstart and Late Integration
==============================

Can three woken ECUs start communicating immediately? This showcase varies
when the hosts issue ``RUN`` on the same passive bus. Two coldstart-capable
ECUs have distinct startup frame IDs. The ordinary ECU listens for a
consistent schedule before it can receive application data.

Setup
-----

In ``ClusterStartup``, ECU 0 issues ``RUN`` at 12 ms and initiates coldstart.
ECU 1 starts listening at 13 ms and follows the leader. ECU 2 starts
listening at 13.5 ms. The two coldstarters exchange key-slot frames. ECU 2
uses the startup frames to align its local schedule, then checks two
successive double cycles with qualifying startup frames from distinct IDs.

``LateIntegration`` moves only ECU 2's ``RUN`` command to 100 ms. Its bus
driver is already awake, so the existing cluster can keep running while
the controller waits for the host to start it. ``SingleColdstarter`` moves
ECU 1's ``RUN`` beyond the 140 ms observation window. ECU 2 can hear ECU 0's
startup frames in this case, and ECU 0 retries after failing the consistency
check.

.. figure:: ../../wakeup/doc/figures/passive-bus.png
   :align: center
   :alt: Qtenv canvas showing ECU nodes 0, 1, and 2 on one passive bus.

   The three configurations use this Qtenv topology. ECU 0 leads coldstart,
   ECU 1 can follow, and ECU 2 integrates from the startup frames on A.

Results
-------

With both coldstarters available, ECU 0 and ECU 1 enter normal active at the
same times in the first two runs. When ECU 2 starts late, it enters normal
active about 32.052 ms after its own ``RUN`` and receives slot 3 in that
cycle. With one coldstarter, no controller becomes normal active and ECU 2
receives no slot 3 payload during the run.

.. figure:: media/startup.png
   :align: center
   :alt: Three timelines show host RUN, entry to normal active, and first delivery. Four attempts appear in the single-coldstarter run.

   ECU 2's later ``RUN`` shifts its first delivery to about 132 ms. The two
   coldstarters enter normal active at the same times in both successful runs.

.. list-table:: First normal-active transitions and first application delivery (ms)
   :header-rows: 1

   * - Configuration
     - ECU 0 active
     - ECU 1 active
     - ECU 2 active
     - Slot 3 delivered to ECU 2
   * - ``ClusterStartup``
     - 52.045030
     - 57.045370
     - 62.045875
     - 62.150900
   * - ``LateIntegration``
     - 52.045030
     - 57.045370
     - 132.052150
     - 132.157175
   * - ``SingleColdstarter``
     - —
     - —
     - —
     - —

Plot the timeline with ``python3 ../analyze.py startup``. It uses
``runIssued`` on each host, the first ``controllerState`` sample with value 1
(normal active), and the first ``receivedOnA`` sample with value 3 on ECU 2.
In the single-coldstarter run, the plot also shows each of ECU 0's four
entries to coldstart collision resolution (state 9).

Run the configurations
----------------------

Run from ``showcases/flexray/startup``.

.. code-block:: sh

   inet --debug -u Cmdenv -c ClusterStartup -r 0
   inet --debug -u Cmdenv -c LateIntegration -r 0
   inet --debug -u Cmdenv -c SingleColdstarter -r 0

:download:`Simulation configuration <../omnetpp.ini>`.
