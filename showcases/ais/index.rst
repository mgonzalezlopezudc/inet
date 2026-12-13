Vessel Tracking and AIS
=======================

An Automatic Identification System (AIS) report is a snapshot of a
vessel. The shore station has to build a moving picture from a sequence
of those snapshots. Start with a single ship and work outward to the
entire harbor.

.. figure:: vesselmobility/doc/figures/harbor.svg
   :width: 100%
   :alt: A vessel follows a waypoint route through the harbor.

   Compare the shape of the track with the positions a receiver can
   reconstruct from individual reports. A turn between reports is
   especially revealing.

.. toctree::
   :maxdepth: 1

   chart/doc/index
   vesselmobility/doc/index
   ../wireless/maritimepropagation/doc/index
   phy/doc/index
   access/doc/index
   multislot/doc/index
   control/doc/index
   trafficdensity/doc/index
   vesseltracking/doc/index
   nmea/doc/index
   cosimulation/doc/index

Where does a missing position go?
---------------------------------

A vessel can be moving perfectly normally while its symbol on a
shore display stands still. Work backward from the tracker. If a
recent report exists, check whether it contains a usable position.
If there is no such report, inspect the bursts arriving at the
receiver. If there is no burst, check the transmitting station's
schedule and the propagation geometry. Each of the studies above
isolates one of these steps.

For application traffic sharing a vessel's radios, continue with
:doc:`../vdes/asmoffloading/doc/index`.
