FlexRay
========

These showcases use three electronic control units (ECUs) to demonstrate
FlexRay's distributed time-triggered operation. They follow the cluster from
wakeup through normal communication and compare the timing effects of
topology, oscillator drift, and bus traffic.

.. toctree::
   :maxdepth: 1

   wakeup/doc/index
   startup/doc/index
   synchronization/doc/index
   scheduling/doc/index
   dependability/doc/index
   workloads/doc/index

Running the showcases
---------------------

Use an INET build with ``FlexRayShowcases`` enabled. It depends on
``FlexRayExamples``, which supplies the three-ECU cluster, host application,
and XML schedules. The showcases configure the shared cluster through
:download:`cluster.inc <cluster.inc>` and their own INI files.

Run the commands on each page from the indicated showcase directory after
setting up the OMNeT++ and INET environments. To inspect the controllers in
Qtenv, replace ``-u Cmdenv`` with ``-u Qtenv``. Every reported result is from
run 0, seed 0, with 1 fs simulation time resolution. The debug and release
libraries produced identical selected vector timestamps and values.

Reproducing the figures
-----------------------

The topology figures show the Qtenv network canvas at time zero with
OMNeT++ 6.4.0aipre2. Open ``ClusterStartup`` for the passive bus, ``StarWakeup``
for the A star, and ``SequentialWakeup`` for the mixed topology. Export the
module rectangle of ``FlexRayShowcase`` from the canvas before advancing
the simulation. The blue paths are channel A and the green paths are B.

To regenerate the four performance plots after running the named configurations,
run the following from the INET root. The script reads the vector files with
OMNeT++'s Python result-analysis API and uses Matplotlib to render the figures.

.. code-block:: sh

   python3 showcases/flexray/analyze.py all

The figures are written to ``showcases/flexray/results/``. Replace ``all``
with ``wakeup``, ``startup``, ``synchronization``, or ``scheduling`` to plot
one study. :download:`Analysis script <analyze.py>`.
