AUV Data-Mule Swarm, Ocean Currents & Sound-Speed Profiles
==========================================================

This showcase combines underwater propagation, current-driven mobility and
seabed-to-shore DTN forwarding. In the baseline configurations, the sensor
and the drifting AUV are independent observation sources; the AUV does not
collect the sensor's records.

.. figure:: swarm-mission.svg
   :width: 100%
   :align: center

   Seabed-to-shore scenario combining depth-stratified ocean currents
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
3. **Optical Transmission, BPv7 DTN Forwarding & 3D OSG View:**
   Pairs an adaptive hybrid optical/acoustic seabed sensor (``sensor``) and the
   drifting AUV data mule with a unified ``MarineDtnMultiBearerGateway`` buoy
   and ``MaritimeOsgVisualizer`` (``DataMule3d``).

.. video:: maritimeswarm-packets.mp4
   :width: 100%
   :align: center

   ``DataMuleThermocline``, run 0. The sensor and AUV report independently to
   the buoy. Watch the sensor switch from optical to acoustic transmission
   before the shore contact opens.

Running the Showcase
--------------------

From ``showcases/maritimeswarm/`` with your OMNeT++ and INET environments
loaded:

.. code-block:: shell

   inet --release -u Cmdenv -c DataMuleThermocline -r 0
   inet --release -u Cmdenv -c DataMuleMunk -r 0
   inet --release -u Cmdenv -c DataMule3d -r 0

Scheduled collection and offline planning
-----------------------------------------

``ScheduledMule`` is a separate, stationary contact experiment: the sensor
sends three acoustic observations to the mule, which stores them until the
configured [12 s, 15 s) offload window. The buoy forwards admitted records to
shore over its scheduled DTN contact. UDP submissions have no application
acknowledgement or retry; submission does not guarantee delivery. The window
is an assumed schedule, not a contact detected from mobility or radio range.
``ScheduledMuleMissed`` places the offload after the 28 s simulation limit.
For seed 0, the first configuration admitted and submitted three records at
the mule and delivered three unique records to shore; the missed-window run
admitted three, submitted none, and had three still queued at the end.

The paired collection experiment below uses ``mission_planner.py`` to assign
jobs before simulation. It takes JSON containing ``mules``, ``jobs``,
``power_w``, ``load_w`` and ``charge_w``. Each mule has a string ``id``, a
Cartesian ``depot`` in metres, ``speed`` in m/s, and initial ``energy`` and
``capacity`` in joules. Each job has a string ``id``, a ``position``, a
``release`` time, and an arrival ``deadline`` in seconds. Jobs are considered
in deadline and then ID order. The nearest mule able to arrive by the deadline
and complete the round trip with its available energy is selected, breaking
ties by mule ID. The planner adds a constant propulsion load, an onboard
equipment load and an optional drag term proportional to the cube of speed
through water. For a uniform ``current_mps`` vector, it uses part of that
speed to counteract cross-current drift and computes a different ground speed
on each leg. The vehicle must make positive progress in both directions.
It charges at constant power until full at its depot before its next trip.
An unassigned job has a null mule. The plan excludes radio energy, service
time and communication failures. It does not change during the simulation.

For example, at 1 m/s with a 2 W propulsion load and 1 W hotel load, a
2 m one-way job consumes 12 J on its round trip; a 3 W charger replaces
that energy in 4 s when the initial battery was full.

Two AUVs carry records home
----------------------------

Run these commands in the showcase directory. Use a fresh output directory.

.. code-block:: shell

   python3 mission_planner.py collection.json
   python3 run-collection.py --mode release /tmp/paired-collection

The runner converts the two assignments in ``collection.json`` to
``assignments.ini``, then runs four 28 s configurations. Both AUVs start
near the buoy at x = 10 m, z = −5 m. They travel at 2 m/s in still water
to x = 0 m and x = 24 m. Each sensor sends a distinct acoustic observation
0.5 s before closest approach. The assigned AUV turns at 5 or 7 s, returns
to the depot at 10 or 14 s and opens a scheduled offload window 0.1 s
later. The buoy transducer is 1 m from the depot. The runner checks actual
position vectors at the turns and returns and follows the original bytes
through each gateway to shore. Offload uses predicted arrival times, so
an unexpected delay would require replanning.

Each AUV draws 1 W for equipment, 1 W for base propulsion and
``0.125 × 2³ = 1 W`` for drag while underway. The drive consumer and radio
draw from the same 1,000 J battery. At the depot a 3 W generator runs long
enough to replace the planned travel energy. The radio remains active.
These powers and speeds are synthetic.

.. list-table:: Seed 0 results. Battery draw is net of charging, sampled in 0.01 J steps.
   :header-rows: 1

   * - Configuration
     - Records at shore
     - West AUV draw (J)
     - East AUV draw (J)
   * - ``Cooperative``
     - 2
     - 4.50
     - 4.51
   * - ``NoCharge``
     - 2
     - 34.50
     - 46.51
   * - ``RadioOnly``
     - 2
     - 4.50
     - 4.51
   * - ``MissedOffload``
     - 1
     - 4.51
     - 2.75

In the first three runs the two records arrive at roughly 16.001 s and
16.501 s. Disabling charging exposes the 30 J and 42 J travel costs.
In the final run the east AUV keeps its observation in the queue beyond
the end of the run. Saving transmit energy here costs one delivery.

View the drifting vehicle
-------------------------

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
