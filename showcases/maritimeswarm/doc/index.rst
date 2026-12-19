AUV Data-Mule Swarm, Ocean Currents & Sound-Speed Profiles
==========================================================

This showcase demonstrates three physically grounded underwater modeling
capabilities working together inside a unified seabed-to-shore DTN mission:

.. figure:: swarm-mission.svg
   :width: 100%
   :align: center

   Seabed-to-shore data-mule mission combining depth-stratified ocean currents
   (``OceanCurrentMobility``), sound-speed profiles (``AcousticSspPropagation``),
   hybrid optical/acoustic offloading, and BPv7 custody transfer.

1. **Depth-Dependent Sound-Speed Profiles (``AcousticSspPropagation``):**
   Replaces constant 1500 m/s propagation with 8-point Gauss-Legendre slowness
   integration along 3D slant paths for both a downward-refracting **linear
   thermocline** (``DataMuleThermocline``) and the canonical deep-ocean **Munk
   SOFAR profile** (``DataMuleMunk``).
2. **Depth-Stratified Ocean Current Drift (``OceanCurrentMobility``):**
   Drives the cruising AUV data mule (``dataMule``) by combining commanded
   propulsion (1.6 m/s) with an exponentially decaying surface current
   (``surfaceCurrentX = 0.4 m/s``, ``surfaceCurrentY = -0.15 m/s``,
   ``currentDecayDepth = 40 m``) and deep background flow.
3. **Opportunistic Optical Offload, BPv7 DTN Custody & 3D OSG View:**
   Pairs an adaptive hybrid optical/acoustic seabed sensor (``sensor``) and the
   drifting AUV data mule with a unified ``MarineDtnMultiBearerGateway`` buoy
   and ``MaritimeOsgVisualizer`` (``DataMule3d``).

Running the Showcase
--------------------

From ``showcases/maritimeswarm/`` with your OMNeT++ and INET environments
loaded:

.. code-block:: shell

   inet --release -u Cmdenv -c DataMuleThermocline -r 0
   inet --release -u Cmdenv -c DataMuleMunk -r 0
   inet --release -u Cmdenv -c DataMule3d -r 0

To follow the current-drifting AUV in live 3D OpenSceneGraph (with expanding
acoustic wavefronts, blue-green optical cones, amber DTN custody arcs, and the
lower-left color legend):

.. code-block:: shell

   inet --release -u Qtenv -c DataMule3d -r 0

.. video:: swarm-3d.mp4
   :width: 100%
   :align: center

   Live Qtenv 3D OpenSceneGraph recording of ``DataMule3d`` showing the
   current-drifting AUV data mule, blue-green optical offload cone, expanding
   turquoise acoustic SSP wavefront, amber BPv7 DTN custody ring, and live HUD
   event ticker.

Verified Results
----------------

All three configurations admit and deliver **6 / 6** observations (3 from
``sensor``, 3 from ``dataMule``) to ``shore.app[1]`` across the scheduled
:math:`[16\text{ s}, 26\text{ s})` BPv7 contact window:

- ``DataMuleThermocline`` & ``DataMule3d`` (strictly scalar-invariant):
  ``sensor`` uses **3.46 J** (``996.54 J`` remaining), ``dataMule`` uses
  **6.40 J** (``993.60 J`` remaining), and ``buoy`` uses **1.21 J**
  (``998.79 J`` remaining).
- ``DataMuleMunk``: delivers **6 / 6** with slightly faster upper-ocean
  propagation under the canonical Munk profile compared with the linear
  thermocline.

Related Guides
--------------

- :doc:`Maritime End-to-End Capstone Showcase </showcases/maritimecapstone/doc/index>`
- :doc:`Maritime Seabed-to-Shore Tutorial </tutorials/maritime/doc/index>`
- :doc:`Interactive Maritime Physics Explorer </tutorials/maritime/doc/explorer>`
