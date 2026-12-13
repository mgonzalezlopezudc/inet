Underwater and Maritime Observation Networks
============================================

These showcases use synthetic scenarios to study underwater mobility,
acoustic and optical links, and the delivery of observations to shore.

.. figure:: media/coastal-observatory.svg
   :align: center
   :width: 100%
   :alt: A survey vehicle, underwater sensors, a buoy and a coastal station.

   The studies explore different parts of this path. Follow a vehicle
   underwater, compare links between nodes, or trace an observation
   through a gateway to shore.

.. toctree::
   :maxdepth: 1

   ../underwatermobility/doc/index
   ../acoustic/doc/index
   ../acousticmodems/doc/index
   ../acousticchannels/doc/index
   ../acousticmobilereplay/doc/index
   ../underwateroptical/doc/index
   ../acousticnetwork/doc/index
   ../acousticfama/doc/index
   ../underwaterrouting/doc/index
   ../dtncollection/doc/index
   ../maritimegateway/doc/index
   ../maritimegatewayimport/doc/index
   ../maritimegatewayjanus/doc/index
   ../maritimegatewayvde/doc/index

Reproducing the Plots
---------------------

From the INET root, run ``python3 showcases/underwater/plot_results.py OUTPUT``
with Python 3.10 or later. This redraws the depth, mean SNIR, CSMA and
Slotted FAMA plots under ``OUTPUT/showcases`` using the prepared tracks
and published results. The channel snapshot and charted gateway pages
include commands to plot fresh simulation results.
