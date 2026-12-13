Underwater Physical Layers
==========================

How far can a sensor send a measurement? Begin with the path that
sound takes through the water. Work out how much power reaches the
receiver, then ask what the receiver can decode. Compare that path
with a beam of light on the same survey.

.. figure:: media/coastal-observatory.svg
   :align: center
   :width: 100%
   :alt: A survey vehicle, underwater sensors, a buoy and a coastal station.

   The studies explore different parts of this path. Follow a vehicle
   underwater, compare links between nodes, or trace an observation
   through a gateway to shore.

Motion and physical links
-------------------------

.. toctree::
   :maxdepth: 1

   ../underwatermobility/doc/index
   ../acoustic/doc/index
   reception/doc/index
   ../acousticmodems/doc/index
   ../acousticenergy/doc/index
   ../acousticchannels/doc/index
   bellhop/doc/index
   ../acousticmobilereplay/doc/index
   ../underwateroptical/doc/index

To put several transmitters on one channel, continue with :doc:`networking`.

Reproducing the Plots
---------------------

From the INET root, run ``python3 showcases/underwater/plot_results.py OUTPUT``
with Python 3.10 or later. This redraws the depth, mean SNIR, CSMA and
Slotted FAMA plots under ``OUTPUT/showcases`` using the prepared tracks
and published results. The channel snapshot and charted gateway pages
include commands to plot fresh simulation results.

To redraw the additional plots, set the shell variables below to the
result directories from the corresponding pages. Each input is optional.
Use run 0 after checking the captures with each showcase's analyzer.
The timing schematics use published AIS, JANUS and bundle contact
timings. The harbor map reads the supplied vessel track. These four
figures need no additional files.

.. code-block:: sh

   python3 showcases/underwater/plot_lessons.py OUTPUT \
       --ranging "$ranging/DbrLive-#0.csv" \
       --delivery "$scheduled/DbrLive-#0.csv" \
       --bearers "$adaptive/WeightedEnergy.csv" \
       --channels "$replay/plots/comparison.csv" \
       --tracking "$ais/TrackingOutage-0.csv"

The script writes files below ``OUTPUT/<showcase>/doc/figures``.
The plots show single runs. Packets and tracker samples within a run
do not provide independent repetitions.
