.. _ug:cha:sumo:

Traffic Co-Simulation with Eclipse SUMO
=======================================

If you simulate a highway V2X network by moving cars along straight mathematical
lines (such as :ned:`LinearMobility`) or replaying a static prerecorded GPS
trace file, your simulation misses two defining realities of vehicular
communications:

1. **Realistic microscopic road behavior**: Real vehicles obey **microscopic
   car-following models** (such as SUMO's default **Krauss** model or the
   **Intelligent Driver Model, IDM**) and lane-changing rules — accelerating
   smoothly from red lights with bounded traction, maintaining safe headway
   gaps proportional to speed and reaction time, queuing behind slower trucks,
   yielding to pedestrians at crosswalks, and entering or leaving the road
   network dynamically. Because of physical inertia and finite braking
   deceleration, even an instant wireless brake command takes seconds and tens
   of meters to stop a highway car.
2. **Bidirectional (closed-loop) feedback**: When a car receives an ITS-G5
   emergency brake warning or a roadside green-light speed advisory, the car
   *actually slows down or changes routes*! That physical reaction alters the
   inter-vehicle spacing, changes whether a tall truck blocks the 5.9 GHz radio
   line-of-sight, and changes traffic density (and therefore Channel Busy Ratio)
   for every other car on the road.

**Eclipse SUMO** (*Simulation of Urban MObility*) is the de facto open-source
microscopic road traffic simulator. INET integrates natively with Eclipse SUMO
to drive vehicle and pedestrian mobility, dynamic host lifecycles, live
traffic-light observations, dynamic 3D vehicle radio obstructions, closed-loop
speed/route/signal control, and synchronized 2D/3D Qtenv visualizations. This
chapter explains the co-simulation theory behind coupling two fundamentally
different simulation engines, and shows how to configure and analyze SUMO
scenarios in INET. For C++ internals, session backends, and extending
observations, see :doc:`/developers-guide/ch-sumo`.

.. _ug:sec:sumo:theory:

Theoretical Foundations of Network–Traffic Co-Simulation
--------------------------------------------------------

Coupling a Discrete-Event Simulator with a Time-Stepped Simulator
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

OMNeT++/INET and Eclipse SUMO advance simulated time in two fundamentally
different ways:

- **OMNeT++/INET is discrete-event**: Events occur at arbitrary continuous
  timestamps down to picosecond precision — a 5.9 GHz radio frame might start
  at ``810.248334 ms``, trigger a CAN arbitration at ``810.484334 ms``, and
  finish a FlexRay slot at ``812.146075 ms``.
- **Eclipse SUMO is time-stepped**: All vehicles, pedestrians, and traffic
  lights advance together in fixed discrete steps :math:`\Delta t` (commonly
  ``100 ms``, configurable down to ``1 ms``).

Synchronizing these two worlds cleanly requires solving four subtle engineering
problems — all of which INET handles explicitly:

1. **Deterministic event ordering at step boundaries (Priority ``−1``)**:
   Suppose a SUMO step and a periodic application broadcast are both scheduled
   at exactly ``t = 200.0 ms``. Which one should run first? INET's
   :ned:`SumoScenarioManager` assigns its internal step timer **OMNeT++
   scheduling priority ``−1``**, strictly ahead of ordinary priority-``0``
   network events. Consequently, a packet transmitted at ``200.0 ms`` *always*
   uses the fresh ``200.0 ms`` vehicle pose, never the stale ``100.0 ms`` pose.
2. **Zero-Order Hold (ZOH) poses and discontinuous motion**: Between SUMO steps
   (for example, at ``t = 150 ms`` with a 100 ms step), vehicles hold their
   last sampled pose and then *jump* discretely to their new coordinates at
   ``200 ms``. In standard wireless simulators, a sudden position jump across a
   spatial grid boundary can fool a radio medium's spatial **neighbor cache**
   into missing a newly in-range receiver. INET's :ned:`SumoMobility` and
   :ned:`SumoPedestrianMobility` explicitly declare
   ``isPositionContinuous() == false``, instructing :ned:`RadioMedium` to
   bypass stale neighbor-cache cells automatically.
3. **Closed-loop command causality**: When an application reacts to a received
   packet at ``t = 135 ms`` by requesting a slower speed from SUMO, that
   command is queued and submitted to SUMO at the end of the ``200 ms`` step
   (strictly requiring ``requestedAt < snapshot.time``), so SUMO's physics
   engine integrates the deceleration during ``[200 ms, 300 ms]`` and the
   slower speed first appears in the **``300 ms``** snapshot. (If an
   application instead submits a request *inside* a ``stepCompleted`` listener
   at ``200 ms``, ``200 < 200`` is false, so it waits cleanly for the ``300 ms``
   step — preventing zero-time feedback loops.)
4. **Step-boundary quantization**: Because discrete traffic steps act like a
   periodic sampler, a tiny 2 ms communication delay can have **zero effect**
   at one incident time — yet shift observed vehicle braking by a full
   **100 ms** if that 2 ms pushes actuation across a SUMO step boundary!

.. figure:: figures/sumo_step_quantization.png
   :align: center
   :width: 100%

   How discrete 100 ms SUMO steps quantize continuous INET communication
   latencies: an incident at 810 ms produces identical 1.000 s braking across
   Distributed, Domain, and Zonal layouts, whereas an incident at 898 ms
   exposes the Domain/FlexRay extra delay as a full 100 ms reaction penalty!

Coordinate Mapping and Dynamic 3D Vehicle Obstructions
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

SUMO and INET also use slightly different geometric conventions:

- **Position**: SUMO's Cartesian ``(x, y)`` coordinate marks the **center of
  the vehicle's front bumper** on the ground plane (``z = 0``), already
  including any network offset stored in ``.net.xml``.
- **Orientation**: SUMO measures compass heading **clockwise from north**
  (``0° = North, 90° = East``), whereas INET uses standard mathematical yaw
  **counter-clockwise from east**. INET converts automatically via:

  .. math::

     \text{yaw}_{\text{INET}} = 90^\circ - \text{heading}_{\text{SUMO}}

Furthermore, vehicles are not just radio antennas — their steel bodies and
cabins physically **shadow and attenuate** 5.9 GHz radio waves! A tall freight
truck sitting between two passenger cars can easily add 10–20 dB of obstruction
loss (or completely block line-of-sight). INET's :ned:`SumoPhysicalEnvironment`
automatically updates dynamic 3D vehicle body and cabin cuboids at every SUMO
step so INET's wireless obstacle-loss models account for moving traffic
shadowing alongside static buildings.

.. figure:: figures/sumo_coords_and_carfollowing.png
   :align: center
   :width: 100%

   SUMO-to-INET front-bumper origin and compass-to-yaw transform (A), dynamic
   3D metallic truck shadowing vs. elevated RSU line-of-sight (B), and the
   exact causal timeline showing why a radio warning accepted at ``135 ms``
   first slows the vehicle at ``300 ms`` under a 100 ms traffic step (C).

.. _ug:sec:sumo:architecture:

INET's SUMO Co-Simulation Architecture
--------------------------------------

.. figure:: figures/sumo_architecture.png
   :align: center
   :width: 100%

   Dataflow and control loop between Eclipse SUMO, :ned:`SumoScenarioManager`,
   predefined and dynamic road-user hosts, discontinuous :ned:`RadioMedium`,
   3D :ned:`SumoPhysicalEnvironment`, and 2D/3D Qtenv visualizers.

Operating Modes and Build Prerequisites
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

INET supports three operating modes depending on whether you need live traffic
or just static road maps:

1. **Static road viewer (no SUMO installation required)**:
   :ned:`SumoRoadNetworkCanvasVisualizer` (2D) and
   :ned:`SumoRoadNetworkOsgVisualizer` (3D) render a SUMO ``.net.xml`` road
   network directly in Qtenv without live SUMO or external libraries.
2. **Live TraCI backend (``backend = "traci"``, feature ``SumoTraCI``)**:
   :ned:`SumoScenarioManager` launches one headless ``sumo`` child process per
   OMNeT++ process and communicates over IPv4 loopback. On Linux, this requires
   the ``sumo`` executable, matching C++ headers, ``libtracicpp``, and kernel
   support for ``pidfd_open`` / ``pidfd_getfd`` to verify the child's TraCI
   listener securely before connecting.
3. **Embedded libsumo backend (``backend = "embedded"``, optional feature
   ``SumoEmbedded``)**: Links ``libsumocpp`` directly into INET to run SUMO
   in-process with zero child process or socket IPC overhead — producing
   identical traffic steps, poses, and packet deliveries much faster for large
   parameter sweeps!

Only **one active SUMO session** is permitted per OMNeT++ process across both
live backends. Enable the desired features from the INET root and rebuild:

.. code-block:: sh

   opp_featuretool enable SumoShowcases
   # Optional in-process libsumo backend:
   opp_featuretool enable -r SumoEmbedded
   make makefiles
   make -j"$(nproc)"

.. _ug:sec:sumo:hosts:

Predefined vs. Dynamic Road-User Hosts
--------------------------------------

You can bind SUMO vehicles and pedestrians to INET network hosts in two
complementary ways:

- **Predefined hosts**: Declare fixed hosts in your NED network equipped with
  :ned:`SumoMobility` (setting :par:`vehicleId`, :par:`sumoManagerModule`, and
  :par:`maxSpeed`) or :ned:`SumoPedestrianMobility` (setting :par:`personId`,
  :par:`sumoManagerModule`, and :par:`maxSpeed`). Each host stays at its
  configured initial pose until the first live sample and holds its last pose
  with zero velocity after arrival or during pedestrian gaps.
- **Dynamic hosts (mixed market penetration)**: Add :ned:`SumoNodeManager` with
  :par:`hostType` (e.g. ``"ItsStation"`` or ``"AdhocHost"``) and/or
  :par:`pedestrianHostType`. Whenever a selected road user enters the SUMO
  network, :ned:`SumoNodeManager` dynamically instantiates a host inside the
  parent network's ``vehicle[]`` or ``pedestrian[]`` vector, initializes its
  radio at the exact entry pose, and deletes it cleanly on arrival.

To study partial V2X market penetration (e.g., 30% of cars equipped with
ITS-G5), filter eligibility by :par:`vehicleIds` or :par:`vehicleTypeIds`, or
set :par:`equipmentRate` in ``[0, 1]`` with a fixed :par:`equipmentSeed`.
Selection is deterministic per vehicle ID and independent of entry order!
Unequipped vehicles and pedestrians remain active in SUMO traffic (affecting
congestion and shadowing) and can be rendered as background markers in Qtenv.

.. code-block:: ini

   *.sumoManager.configFile = "crossing.sumocfg"
   *.sumoManager.backend = "embedded"
   *.sumoManager.observePedestrians = true
   *.sumoManager.observeVehicleLanes = true
   *.sumoManager.trafficLightIds = "J0"
   *.sumoManager.observeTrafficLightTiming = true

   *.nodeManager.hostType = "inet.node.its.ItsStation"
   *.nodeManager.equipmentRate = 0.5
   *.nodeManager.equipmentSeed = 42

.. _ug:sec:sumo:observations-control:

Observations, Closed-Loop Control, and Speed Arbitration
--------------------------------------------------------

Optional observation switches on :ned:`SumoScenarioManager` expose rich traffic
context to INET applications and visualizers:

- :par:`observePedestrians`: Samples walking and waiting pedestrians along with
  departure and arrival lifecycle events.
- :par:`observeVehicleLanes`: Samples each vehicle's current road edge, lane,
  longitudinal lane position, and nearest upcoming traffic signal.
- :par:`trafficLightIds` and :par:`observeTrafficLightTiming`: Samples live
  red/yellow/green signal strings, active program IDs, phase indices, and
  predicted next-switch timestamps.
- :par:`laneAreaDetectorIds`: Samples last-step vehicle and halting counts for
  E2 induction/camera detectors defined in a SUMO additional file.

Applications close the loop with SUMO by issuing **speed**, **route**, or
**traffic-light phase** requests — for example, :ned:`SumoHazardWarningApp`,
:ned:`SumoSignalAdvisorySender` / :ned:`SumoSignalAdvisoryReceiver`, or the
ITS-G5 cooperative apps described in :doc:`ch-its-g5`.

When multiple safety apps or overlapping DENM warnings request competing speed
caps on the same car simultaneously, :ned:`SumoMobility`'s built-in **speed
arbiter** cleanly selects the lowest active target and restores lower-priority
targets (or releases control back to SUMO's car-following model) as individual
warnings expire or cancel. Before applying a route change or signal phase
request, :ned:`SumoScenarioManager` validates that the car is still on the
route's starting edge or that the traffic controller still matches the expected
program and phase — preventing stale packets from corrupting traffic state.

.. _ug:sec:sumo:visualization:

Synchronized 2D and 3D Qtenv Visualization
------------------------------------------

INET provides matching 2D canvas and 3D OpenSceneGraph (OSG) visualizers driven
by the exact same live SUMO snapshot:

- **2D Canvas**: :ned:`SumoRoadNetworkCanvasVisualizer` (centerlines or
  width-aware asphalt lanes, sidewalks, and zebra crosswalks via
  :par:`displayRoadSurfaces`), :ned:`SumoTrafficCanvasVisualizer` (rotating
  icons for unequipped cars and pedestrians), and
  :ned:`SumoTrafficLightCanvasVisualizer` (movement arrows or compact 3-lamp /
  ``WALK``–``WAIT`` signal heads via :par:`displaySignalHeads`).
- **3D OSG** (requires ``VisualizationOsg`` and ``SumoOsgVisualization``):
  :ned:`SumoRoadNetworkOsgVisualizer`, :ned:`SumoTrafficOsgVisualizer`, and
  :ned:`SumoTrafficLightOsgVisualizer`.

.. figure:: figures/sumo_qtenv_crossing_2d.png
   :align: center
   :width: 84%

   Qtenv 2D canvas view of a signalized SUMO crossing showing width-aware
   asphalt lanes, zebra crosswalks, unequipped vehicle markers, a dynamic
   pedestrian host, a roadside unit, and ``WALK``/``WAIT`` signal heads.

.. figure:: figures/sumo_qtenv_crossing_3d.png
   :align: center
   :width: 84%

   Qtenv 3D OSG scene of the exact same signalized crossing at the exact same
   simulation timestamp, with 3D vehicle models, signal poles, and the
   pedestrian on the sidewalk.

.. _ug:sec:sumo:licensing:

Licensing Note
--------------

Eclipse SUMO is installed separately and linked dynamically. SUMO's source code
is available under EPL-2.0 or, under its secondary-license terms,
GPL-2.0-or-later. The packaged Linux TraCI client links the standard C and C++
runtimes. See the `SUMO dependency licenses
<https://eclipse.dev/sumo/docs/Libraries_Licenses.html>`__ for the executable's
additional dependencies and distribution terms.

.. _ug:sec:sumo:next:

Where to Go Next
----------------

.. admonition:: Chapter Check — Make Sure You Can Explain

   1. Why does :ned:`SumoScenarioManager` run its step timer at OMNeT++
      scheduling priority ``−1``, and why must :ned:`SumoMobility` declare
      ``isPositionContinuous() == false``?
   2. If a car receives an emergency warning at ``t = 135 ms`` with a 100 ms
      SUMO step, why does its first slower speed appear at ``300 ms`` rather
      than ``200 ms``?
   3. How can a 2 ms FlexRay slot delay shift observed vehicle braking by a
      full **100 ms** at one incident phase yet have **0 ms** effect at another?

Now that you understand both in-vehicle networks (LIN, CAN, FlexRay,
10BASE-T1S, Automotive Ethernet/TSN, SOME/IP, Gateways/ECUs) and external V2X
co-simulation (ETSI ITS-G5 + Eclipse SUMO), proceed to the capstone chapter
:doc:`ch-cooperative-driving` to see how all of these pieces combine in
Emergency Electronic Brake Lights, Smart Intersections (GLOSA and corridor
priority), Cooperative Platooning and Merging, and rigorous experimental study
design.
