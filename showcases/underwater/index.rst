Underwater Physical Layers
==========================

How far can a seabed sensor actually transmit a measurement before seawater
swallows the signal? Answering that question requires building the underwater
link budget from the ground up: first tracing the 3D path sound takes through
the water column, then computing geometric spreading, frequency-dependent Thorp
absorption, and Wenz ambient noise, and finally comparing acoustic propagation
against a short-range blue-green optical beam on the very same survey route.

.. figure:: figures/coastal-observatory.svg
   :align: center
   :width: 100%
   :alt: A survey vehicle, underwater sensors, a buoy and a coastal station.

   Overview of the coastal observatory domain explored across the underwater
   showcases. Follow an autonomous survey vehicle in 3D, compare physical
   acoustic and optical link budgets, or trace observations upward through a
   surface buoy to shore.

Motion and physical links
-------------------------

Work through the physical-layer showcases in order, progressing from 3D vehicle
motion and analytical propagation to imported ray-tracing channels and
underwater optical links:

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

Once a single link is well understood, add multiple contending transmitters and
multi-hop relays in :doc:`networking`.

Reproducing the Plots
---------------------

From the INET root, run ``python3 showcases/underwater/plot_results.py OUTPUT``
(Python 3.10 or newer) to regenerate the depth, mean SNIR, CSMA, and Slotted
FAMA figures under ``OUTPUT/showcases`` from the prepared tracks and published
results. The channel-snapshot and charted-gateway pages provide their own
commands for plotting fresh simulation outputs.

To regenerate the cross-showcase lesson figures, point the environment
variables below at the result directories produced by the corresponding pages
(each input argument is optional; use run 0 after verifying captures with each
showcase's analyzer). The four timing schematics and the harbor track map rely
only on published timings and the bundled vessel track, requiring no extra
result files:

.. code-block:: sh

   python3 showcases/underwater/plot_lessons.py OUTPUT \
       --ranging "$ranging/DbrLive-#0.csv" \
       --delivery "$scheduled/DbrLive-#0.csv" \
       --bearers "$adaptive/WeightedEnergy.csv" \
       --channels "$replay/plots/comparison.csv" \
       --tracking "$ais/TrackingOutage-0.csv"

The script writes its figures beneath ``OUTPUT/<showcase>/doc/figures``. Each
plot illustrates a single simulation run; packets and tracker samples drawn
from one run are correlated and do not represent independent seed repetitions.
