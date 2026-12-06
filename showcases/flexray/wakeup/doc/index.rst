Waking a FlexRay Cluster
========================

How long does it take a wakeup pattern to reach sleeping bus drivers, and
how does the choice of channel affect who wakes? This showcase keeps all
controllers out of startup for the entire 24 ms run, so the wakeup events
can be read independently of the communication schedule.

Setup
-----

Only ECU 0 starts with its bus drivers awake. Its host selects the wakeup
channel and issues ``WAKEUP``. The controller listens and then transmits
14 symbols, each with a nominal 6 µs active phase and 18 µs idle phase.
The sleeping peers report remote wakeup after qualifying the pattern. Their
hosts enable the corresponding drivers. In the mixed cluster, ECU 0 waits
for completion on B, reconfigures its controller, then requests wakeup on A.

.. graphviz::
   :caption: The mixed cluster routes the B and A wakeup requests through different media.

   digraph wakeup {
       rankdir=LR;
       node [shape=box];
       source [label="ECU 0"];
       star [label="Sleeping star on B"];
       bus [label="Passive bus on A"];
       peers [label="ECUs 1 and 2"];
       source -> star [label="First"];
       source -> bus [label="Second"];
       star -> peers;
       bus -> peers;
   }

Results
-------

The passive bus delivers the pattern immediately subject to propagation.
A sleeping star first qualifies an incoming pattern and waits its configured
70 µs reaction time. It then forwards the remaining symbols, allowing the
downstream drivers to qualify a pattern of their own. In this setup, the
star adds about 120 µs to ECU 1's remote wakeup time. The initiating
controller finishes sending at the same time in the two single-channel runs.

.. list-table:: Wakeup events in simulation time (ms)
   :header-rows: 1

   * - Configuration and channel
     - Pattern starts
     - ECU 1 wakes
     - ECU 2 wakes
     - Sender returns to READY
   * - ``PassiveWakeup`` A
     - 10.007051
     - 10.041179
     - 10.041304
     - 10.343084
   * - ``StarWakeup`` A
     - 10.007051
     - 10.161316
     - 10.161316
     - 10.343084
   * - ``SequentialWakeup`` B
     - 10.007051
     - 10.161316
     - 10.161316
     - 10.343084
   * - ``SequentialWakeup`` A
     - 20.350135
     - 20.384263
     - 20.384388
     - 20.686169

Plot delays from each pattern start with ``python3 ../analyze.py wakeup``.
The plot uses ECU 0's transition to wakeup send from ``controllerState``, the
peers' ``remoteWakeupChannel`` events, and ECU 0's
``wakeupCompletedChannel`` events. Channel values 0 and 1 denote A and B.

Run the configurations
----------------------

Run from ``showcases/flexray/wakeup``.

.. code-block:: sh

   inet --debug -u Cmdenv -c PassiveWakeup -r 0
   inet --debug -u Cmdenv -c StarWakeup -r 0
   inet --debug -u Cmdenv -c SequentialWakeup -r 0

:download:`Simulation configuration <../omnetpp.ini>`.
