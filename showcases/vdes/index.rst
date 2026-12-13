VHF Data Exchange (VDES)
========================

Which event tells you a message has arrived? The VHF Data Exchange
System (VDES) examples separate access to the channel, receipt of a
message and acknowledgment at the sender.

For a 3D introduction, enable ``MaritimeOsgVdesShowcase`` and visit
:doc:`North Light <../maritime-osg-vdes/doc/index>` in Qtenv. Switch
between AIS, ASM and terrestrial VDE while the same fleet sails past.

* Start with :doc:`terrestrial/doc/index` to compare an upload
  under shore control with a direct transfer between ships.
* In :doc:`satellite/doc/index`, move the satellite out of view
  while keeping the application requests unchanged.
* In :doc:`sharing/doc/index`, find the downlink receipt at
  127.992 s. Then find the unused acknowledgment opportunity at
  136.133 s. A delayed acknowledgment can coexist with a successful
  delivery.

To follow a record beyond the radio link, try the
:doc:`observation gateway <../maritimegatewayvde/adaptive/doc/index>`.

Enable ``VdesShowcases`` and run the VDES configurations
from ``showcases/vdes``. The studies reuse the harbor topologies from
``examples/vdes``.

.. toctree::
   :maxdepth: 1

   asmoffloading/doc/index
   terrestrial/doc/index
   adaptation/doc/index
   satellite/doc/index
   sharing/doc/index
   integrated/doc/index

.. _vdes-showcase-figures:

Reproduce the figures
---------------------

From ``showcases/vdes``, record the seed set 1 debug traces and regenerate
the plots with Python and Matplotlib. The plots use application receipts
and request outcomes from the traces. The shared acknowledgment timeline
uses radio transmission events.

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

Each plotted condition is one run. To open the views captured in
OMNeT++ 6.5.0, use ``-u Qtenv`` with the configuration and run number
in the caption. Icon positions are schematic. The radio paths use the
positions and trajectories configured in the simulation.
