Multi-Satellite LEO Constellation and Pass Handover
===================================================

What happens when a single low-Earth-orbit (LEO) VDE-SAT satellite sets below
the horizon while vessels still have observations to report? In a multi-satellite
constellation, each satellite advertises its own bulletin board (tagged with a
unique ``satelliteId``) during its overhead visibility window. As one bulletin
expires and the next satellite's bulletin is decoded on pair A, each vessel's
``VdeSatMac`` transitions seamlessly to the new satellite's slot map—performing
a **pass handover**—while an optional BPv7 DTN ground relay buffers traffic
across pass gaps.

This showcase pairs two orbiting LEO satellites (``sat[0]`` and ``sat[1]``),
two vessels (``ship[0]`` and ``ship[1]``), a DTN ground relay
(``groundRelay`` → ``shore``), and an interactive 3D OpenSceneGraph view
(``VdesOsgVisualizer``) displaying sky-blue ``VDE-SAT`` pass arcs.

Constellation Schedule
----------------------

Both satellites follow prescribed 600 km ECEF trajectories
(``VdesSatelliteTrajectory``) and advertise consecutive non-overlapping
1-minute bulletin windows:

- **Pass 1 (``sat[0]``, ``satelliteId = 1``):** Bulletin advertised at
  :math:`t = 60\text{ s}`, active during :math:`[60\text{ s}, 120\text{ s})`,
  with RAC access control at :math:`t = 62\text{ s}`. ``ship[0]`` submits an
  acknowledged short data request at :math:`t = 64\text{ s}`.
- **Pass 2 (``sat[1]``, ``satelliteId = 2``):** After ``sat[0]``'s bulletin
  expires at :math:`t = 120\text{ s}`, ``sat[1]`` advertises its bulletin at
  :math:`t = 180\text{ s}`, active during :math:`[180\text{ s}, 240\text{ s})`,
  with RAC access control at :math:`t = 182\text{ s}`. ``ship[1]`` submits an
  acknowledged short data request at :math:`t = 184\text{ s}`.

Each vessel's ``VdeSatMac`` emits ``satelliteHandover`` (with the newly adopted
``satelliteId``) and records ``activeSatelliteId:vector`` and
``satelliteHandovers:last`` whenever its active board changes.

Running the Showcase
--------------------

From ``showcases/vdes/constellation`` with the OMNeT++ and INET environments
active:

.. code-block:: sh

   inet --release -u Cmdenv -c ConstellationHandover -r 0
   grep -F 'satelliteHandovers' 'results/ConstellationHandover-#0.sca'

Both ``ship[0].satMac`` and ``ship[1].satMac`` record
``satelliteHandovers:last = 2`` (acquiring ``sat[0]`` at Pass 1 and handing
over to ``sat[1]`` at Pass 2).

3D Multi-Satellite Visualization
--------------------------------

To inspect the constellation passes in live 3D OpenSceneGraph, launch
**Constellation3d** in Qtenv and switch to the **3D scene** tab:

.. code-block:: sh

   inet --release -u Qtenv -c Constellation3d -r 0

``VdesOsgVisualizer`` renders ``VDE-SAT`` transmissions and receptions in
luminous sky-blue alongside AIS, ASM, and VDE-TER, projecting the 600 km ECEF
satellite endpoints onto the local sky dome so each satellite pass sweeps
cleanly across the viewport. Running **Constellation3d** in Cmdenv produces
identical ``satelliteHandovers`` scalars to **ConstellationHandover**,
confirming strict simulation invariance.

Related Showcases
-----------------

- :doc:`Single-satellite discovery and occultation <../../satellite/doc/index>`
- :doc:`North Light 3D VDES visualization </showcases/maritime-osg-vdes/doc/index>`
- :doc:`Maritime Seabed-to-Shore Tutorial </tutorials/maritime/doc/index>`
