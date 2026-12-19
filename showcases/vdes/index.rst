VHF Data Exchange (VDES)
========================

Which event actually proves that a maritime radio message has arrived? The
VHF Data Exchange System (VDES) showcases carefully separate **channel
access**, **over-the-air delivery at the receiver**, and **completion
acknowledgment back at the sender** across Application-Specific Messages (ASM),
coastal terrestrial VDE (VDE-TER), and satellite VDE (VDE-SAT).

For an interactive 3D introduction before diving into the trace comparisons,
enable ``MaritimeOsgVdesShowcase`` and visit
:doc:`North Light <../maritime-osg-vdes/doc/index>` in Qtenv to watch AIS, ASM,
and terrestrial VDE operate concurrently across the same coastal fleet.

.. figure:: vdes-overview.svg
   :width: 100%
   :align: center

   Integrated VDES services: vessel-to-vessel AIS/ASM broadcast, coastal
   VDE-TER, multi-satellite LEO VDE-SAT pass handovers, and coastal DTN feeder
   links.

Where to start
--------------

* Open :doc:`terrestrial/doc/index` to watch a ship transition from a
  shore-controlled coastal upload to an autonomous ship-to-ship transfer once
  the shore bulletin expires.
* Open :doc:`satellite/doc/index` to move a LEO satellite out of line of sight
  while holding the application requests fixed, seeing how paging and bulletin
  acquisition dominate transfer latency.
* Open :doc:`constellation/doc/index` to follow a two-satellite LEO
  constellation across consecutive pass handovers with 3D ``VDE-SAT`` sky arcs
  and a BPv7 DTN ground relay.
* Open :doc:`sharing/doc/index` and trace the downlink receipt at
  ``127.992 s`` alongside the unused acknowledgment opportunity at
  ``136.133 s``—demonstrating that a delayed acknowledgment can coexist with a
  completely successful payload delivery.

To follow a decoded VDES observation onward through a multi-bearer coastal
gateway, continue with the
:doc:`adaptive observation gateway <../maritimegatewayvde/adaptive/doc/index>`.

Enable ``VdesShowcases`` and run all configurations below from
``showcases/vdes`` (which reuse the harbor topologies from ``examples/vdes``):

.. toctree::
   :maxdepth: 1

   asmoffloading/doc/index
   terrestrial/doc/index
   adaptation/doc/index
   satellite/doc/index
   constellation/doc/index
   sharing/doc/index
   integrated/doc/index

.. _vdes-showcase-figures:

Reproduce the figures
---------------------

From ``showcases/vdes``, record the seed-set 1 debug traces and regenerate the
comparison plots with Python and Matplotlib. The performance charts extract
application receipts and request outcomes from the logs, while the
shared-acknowledgment timeline reconstructs exact RF transmission intervals.

.. code-block:: sh

   mkdir -p traces
   for config in AsmOffloading SatelliteTransfer SharedChannels SharedChannelsWithAllocation; do
       for run in 0 1; do
           inet --debug -u Cmdenv -c "$config" -r "$run" > "traces/$config-$run.log" 2>&1
       done
   done
   inet --debug -u Cmdenv -c TerrestrialCoverage -r 0 > traces/TerrestrialCoverage-0.log 2>&1
   python plot-performance.py traces
   python plot-sharing.py traces sharing/doc/shared-acknowledgment.png

Each plotted condition represents a single run. To inspect the Qtenv scenes
captured in OMNeT++ 6.5.0, launch ``inet -u Qtenv`` with the configuration and
run number noted in each figure caption. Remember that canvas icons are
schematic—actual radio propagation always uses the configured geographic
coordinates and trajectories.
