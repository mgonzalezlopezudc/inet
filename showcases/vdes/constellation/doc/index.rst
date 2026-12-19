Multi-Satellite LEO Constellation and Pass Handover
===================================================

This scenario demonstrates how vessels switch between two low-Earth-orbit
(LEO) VDE-SAT satellite bulletin boards, each tagged with a unique
``satelliteId``. As one bulletin expires and the next is decoded on pair A, each vessel's
``VdeSatMac`` transitions seamlessly to the new satellite's slot map—performing
a **pass handover**. A separate observation configuration uses a BPv7 DTN
ground relay to buffer a received observation until a ground contact.

This showcase pairs two orbiting LEO satellites (``sat[0]`` and ``sat[1]``),
two vessels (``ship[0]`` and ``ship[1]``), a DTN ground relay
(``groundRelay`` → ``shore``), and an interactive 3D OpenSceneGraph view
(``VdesOsgVisualizer``) displaying sky-blue ``VDE-SAT`` pass arcs.

.. video:: constellation-packets.mp4
   :width: 100%
   :align: center

   ``ConstellationHandover``, run 0. Compare the bulletin, access control,
   vessel request and satellite response on the two passes. The second
   exchange starts 120 s after the first.

Constellation Schedule
----------------------

.. figure:: pass-handover.svg
   :width: 100%
   :align: center

   Two-satellite LEO VDE-SAT schedule showing Pass 1 (``sat[0]``) and Pass 2
   (``sat[1]``) bulletin windows, ``VdeSatMac`` handover transitions, and the
   configured ground-relay contact in the handover configuration. That
   configuration does not submit observations to the relay.

Both satellites follow prescribed 600 km ECEF trajectories
(``VdesSatelliteTrajectory``) and advertise non-overlapping
1-minute bulletin windows:

- **Pass 1 (``sat[0]``, ``satelliteId = 1``):** Bulletin configured for advertisement at
  :math:`t = 0\text{ s}`, active during :math:`[60\text{ s}, 120\text{ s})`,
  with RAC access control at :math:`t = 62\text{ s}`. ``ship[0]`` submits an
  acknowledged short data request at :math:`t = 64\text{ s}`.
- **Pass 2 (``sat[1]``, ``satelliteId = 2``):** After ``sat[0]``'s bulletin
  expires at :math:`t = 120\text{ s}`, ``sat[1]`` is configured to advertise at
  :math:`t = 125\text{ s}`, active during :math:`[180\text{ s}, 240\text{ s})`,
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

The ``ConstellationObservation`` configuration generates one observation at
64 s and submits it through the ship's allocated VDE-SAT service. The satellite
validates the record and sends it over a two-second modeled ground path. A UDP
bridge hands it to the ground relay, which submits a BPv7 bundle for delivery
during the contact from 110 to 160 s. The shore sink records a unique delivery.
The missed-contact and expired configurations are negative controls: the first
closes the contact before the record arrives, and the second gives the bundle
too little lifetime to reach the contact. Both leave the shore count at zero.
These are configured demonstration schedules, not orbital visibility predictions.

3D Multi-Satellite Visualization
--------------------------------

To inspect the constellation passes in live 3D OpenSceneGraph, launch
**Constellation3d** in Qtenv and switch to the **3D scene** tab:

.. code-block:: sh

   inet --release -u Qtenv -c Constellation3d -r 0

.. video:: constellation-3d.mp4
   :width: 100%
   :align: center

   Live Qtenv 3D ``VdesOsgVisualizer`` recording of ``Constellation3d`` showing
   luminous sky-blue LEO ``VDE-SAT`` pass arcs sweeping over the vessels and
   coastal skyline with live VDES transmission counters.

``VdesOsgVisualizer`` renders ``VDE-SAT`` transmissions and receptions in
luminous sky-blue alongside AIS, ASM, and VDE-TER, projecting the 600 km ECEF
satellite endpoints onto the local sky dome so each satellite pass sweeps
cleanly across the viewport. Running **Constellation3d** in Cmdenv produces
the same vessel ``satelliteHandovers`` scalars as **ConstellationHandover**.
The observation test also checks that the 3D configuration delivers one record;
these checks do not establish equality of every simulation result.

Generating Custom Keplerian LEO Pass Schedules
----------------------------------------------

To build custom multi-satellite constellations beyond the two-pass showcase
example, run ``generate_leo_pass.py`` from ``showcases/vdes/constellation/``:

.. code-block:: sh

   python3 generate_leo_pass.py \
     --altitude-km 600 --inclination-deg 97.8 --num-sats 4 \
     --min-elevation-deg 10 --duration-s 3600 --sample-step-s 30

The script computes sampled trajectories and visibility windows and emits
configuration snippets. Merge them into a configuration with matching ship
coordinates and traffic times; generating a schedule alone does not ensure
that a record is sent during a usable pass. See ``ORBIT-GENERATOR.md`` in the
showcase directory for model assumptions, selection policies and limitations.

Related Showcases
-----------------

- :doc:`Single-satellite discovery and occultation <../../satellite/doc/index>`
- :doc:`North Light 3D VDES visualization </showcases/maritime-osg-vdes/doc/index>`
- :doc:`Maritime Seabed-to-Shore Tutorial </tutorials/maritime/doc/index>`
