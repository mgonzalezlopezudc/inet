.. _ug:cha:cooperative-driving:

Cooperative Driving Applications and Connected Vehicle Studies
==============================================================

Over the preceding chapters, we built an entire connected-vehicle engineering
stack from the ground up:

- **Inside the vehicle**: 1-wire body clusters (:doc:`ch-lin`), priority-driven
  CAN/FD/XL and ISO-TP diagnostics (:doc:`ch-can`), fault-tolerant dual-channel
  FlexRay (:doc:`ch-flexray`), switchless 10BASE-T1S edge Ethernet
  (:doc:`ch-10base-t1s`), gigabit deterministic TSN backbones
  (:doc:`ch-automotive-ethernet`, :doc:`ch-tsn`), dynamic SOME/IP middleware
  (:doc:`ch-someip`), and cross-bus gateways plus fixed-priority real-time ECU
  schedulers (:doc:`ch-automotive-platform`).
- **Outside the vehicle**: 5.9 GHz ETSI ITS-G5 wireless networking with
  three-layer DCC and geographic routing (:doc:`ch-its-g5`), coupled
  bidirectionally to microscopic road traffic, traffic lights, pedestrians, and
  3D metallic vehicle obstructions in Eclipse SUMO (:doc:`ch-sumo`).

This capstone chapter brings every single layer together. It explains the
**physical and control-theoretic foundations** behind the four flagship
**cooperative driving applications** modeled in INET — Emergency Electronic
Brake Lights, Smart Intersections (GLOSA and Emergency Corridor Priority),
Cooperative Platooning and Highway Merging, and Vulnerable Road User / 3D
Obstruction Awareness — and concludes with a practical **experimental
methodology guide** so your own vehicular simulation studies produce rigorous,
defensible engineering conclusions.

.. figure:: figures/cooperative_driving_scenarios.png
   :align: center
   :width: 100%

   The four flagship cooperative driving use cases modeled end-to-end in INET
   (A–C) alongside the four methodological pillars required for rigorous
   automotive and vehicular co-simulation studies (D).

.. _ug:sec:coop:eebl:

Emergency Electronic Brake Lights (EEBL) and Stopping-Margin Physics
--------------------------------------------------------------------

Why 200 Milliseconds Can Separate Safety from a Collision
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

When a lead vehicle on a highway slams on its brakes, a following driver (or
line-of-sight radar) reacts only after seeing brake lights directly ahead —
which can be blocked completely by an intervening tall freight truck or delayed
by 0.8–1.5 seconds of human perception time.

Basic kinematics immediately shows why wireless V2X latency matters in physical
meters. A vehicle cruising at initial speed :math:`v` with total perception +
communication + actuation reaction time :math:`t_{\text{react}}` and maximum
braking deceleration :math:`a_{\max}` travels a total stopping distance of:

.. math::

   d_{\text{stop}} = v \cdot t_{\text{react}} + \frac{v^2}{2 a_{\max}}

.. admonition:: Worked Stopping-Margin Calculation

   At a typical European motorway speed of **108 km/h**
   (:math:`v = 30\text{ m/s}`), every **100 ms** saved in end-to-end reaction
   time saves:

   .. math::

      \Delta d = 30\text{ m/s} \times 0.1\text{ s} = 3.0\text{ meters}

   Cutting reaction delay by **200 ms** (for example, receiving a 5.9 GHz DENM
   around an occluding truck instead of waiting for line-of-sight brake lights,
   or preventing a missed 100 ms control boundary under ECU contention) saves
   **6.0 meters** — more than an entire car length of rear-end clearance!

From Radio Warning to Multi-Event Braking in INET
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

INET models full closed-loop EEBL across ``inet.applications.its.sumo`` and
``inet.applications.automotive.vehicle``:

1. **Sender (:ned:`EmergencyBrakeApp`)**: Monitors the lead vehicle's
   deceleration and triggers an ETSI **DENM** (Cause ``99`` *Dangerous
   Situation*, SubCause ``1`` *Emergency Electronic Brake Engagement*) over
   :ned:`DenmService`. Because wireless broadcasts have no link-layer ACK,
   :ned:`EmergencyBrakeApp` supports **adaptive repetition scheduling** —
   repeating the DENM within the station's ETSI DCC airtime budget based on
   local channel load and estimated following-vehicle stopping margin (using
   incoming CAMs to identify dangerously short headways!).
2. **Receiver (:ned:`DenmHazardResponseApp`)**: Accepts incoming DENMs,
   filters duplicates by full ETSI **Action ID**
   ``(originatingStationId, sequenceNumber)``, optionally projects the event
   onto the vehicle's forward driving corridor, and tracks **multiple
   overlapping hazards simultaneously** — each with its own validity timer and
   cancellation state.
3. **In-Vehicle Propagation and Speed Arbitration**: Either commands
   :ned:`SumoMobility`'s speed arbiter directly (for pure V2X studies) or
   encodes the active demand into an **8-byte numbered state snapshot**
   (:ned:`BrakeCanApp` → CAN / Gateway / ECU / FlexRay or TSN →
   :ned:`BrakeActuator` / :ned:`BrakeCommandSink` → :ned:`SumoMobility`). If
   two cars ahead both send warnings and the first later cancels, the second
   warning's braking demand remains safely active.

.. _ug:sec:coop:intersections:

Smart Intersections: GLOSA and Emergency Corridor Priority
----------------------------------------------------------

Urban traffic lights force thousands of unnecessary stop-and-go cycles every
day, wasting energy (or EV battery range) and creating intersection rear-end
hazards. Two V2I applications built on ETSI **MAPEM** (lane geometry) and
**SPATEM** (live signal phase & remaining time) transform how vehicles approach
signalized junctions:

1. **Green Light Optimal Speed Advisory (GLOSA)**:
   Suppose a vehicle is at longitudinal distance :math:`d` from the stop bar
   and receives a SPATEM message announcing that its movement's next green
   phase spans the future interval :math:`[t_{\text{green,start}},\;
   t_{\text{green,end}}]`. To glide cleanly through the green window without
   coming to a full stop, the vehicle computes the feasible speed window:

   .. math::

      v_{\min} = \frac{d}{t_{\text{green,end}}}, \qquad
      v_{\max} = \frac{d}{t_{\text{green,start}}}

   Clamped to legal road limits :math:`[v_{\text{min,road}},\; v_{\text{limit}}]`,
   choosing a smooth speed inside :math:`[v_{\min}, v_{\max}]` replaces hard
   braking + idling + full-throttle launch with a gentle coast! In INET,
   :ned:`SumoIntersectionStateProvider` reads live SUMO signal programs and
   timing predictions into an RSU's :ned:`MapemService` and
   :ned:`SpatemService`, while :ned:`IntersectionObservationApp` computes
   advisory speeds and submits them to :ned:`SumoMobility`.

2. **Emergency Vehicle Corridor Priority (Signal Preemption)**:
   When an ambulance or fire truck approaches a red intersection,
   :ned:`CorridorPriorityApp` requests an early green phase through the RSU and
   :ned:`SumoScenarioManager`'s validated ``requestTrafficLightPhase()`` API
   (which checks that the controller's active program and phase still match
   before switching, rejecting stale requests). Notice the classic traffic
   engineering trade-off that co-simulation reveals immediately: giving priority
   to an emergency corridor can cut the emergency vehicle's trip time by over
   40%, **while simultaneously adding waiting delay to cross-street vehicles**.
   Closed-loop SUMO + ITS-G5 lets you measure both sides of that trade-off
   quantitatively!

.. _ug:sec:coop:platooning-merge:

Cooperative Platooning (CACC) and Highway On-Ramp Merging
---------------------------------------------------------

String Stability: Why Radar Alone Causes Phantom Traffic Jams
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

If you drive a line of ten cars equipped only with radar-based Adaptive Cruise
Control (ACC), each car reacts only *after* measuring a distance change from
the bumper directly in front of it. Because of sensor filtering and actuator
lag, a tiny 1 m/s tap of the brakes by Car 1 amplifies as it propagates
backward — Car 2 brakes harder, Car 3 brakes harder still, and by Car 10
traffic comes to a standstill (**string instability**, the root cause of
"phantom traffic jams").

**Cooperative Adaptive Cruise Control (CACC)** eliminates string instability by
sharing each vehicle's instantaneous speed, position, and acceleration over
**10 Hz ITS-G5 CAMs**. Because Car 5 receives Car 1's and Car 4's kinematics
within milliseconds over radio — before physical spacing even changes — every
platoon member responds in unison, damping braking waves instead of amplifying
them and allowing tighter, fuel-saving aerodynamic headways.

INET models CAM-driven car-following in :ned:`CooperativeCruiseControl` and
cooperative highway on-ramp gap negotiation in :ned:`CooperativeMergeApp`: when
a ramp vehicle announces its merge approach, a cooperating mainline vehicle
temporarily moderates its target speed to open a safe merge gap while SUMO's
underlying lane-change and right-of-way engine enforces physical collision
avoidance.

.. _ug:sec:coop:vru-shadowing:

Vulnerable Road Users (VRUs) and 3D Vehicular Obstruction Shadowing
-------------------------------------------------------------------

Urban intersections mix cars with **Vulnerable Road Users (VRUs)** —
pedestrians and cyclists who lack heavy metal crumple zones and are easily
hidden behind parked vans or building corners. INET models pedestrians
natively alongside vehicles via :ned:`SumoPedestrianMobility`, dynamic
``pedestrian[]`` hosts in :ned:`SumoNodeManager`, zebra crosswalks and
``WALK``/``WAIT`` signal heads in Qtenv, and roadside observation/awareness
exchanges.

Equally critical for realistic V2X evaluation is **3D vehicular radio
shadowing**. At 5.9 GHz, the radio wavelength is just **5.1 cm** — meaning
metallic car roofs and tall freight trucks act as substantial physical
obstacles that block the first Fresnel zone and introduce 10–20 dB (or total
NLOS) attenuation. By attaching :ned:`SumoPhysicalEnvironment` (with
vehicle-type body and cabin geometries) and probing spatial received power with
:ned:`SumoCoverageProbe`, you can measure exactly how intervening trucks create
moving radio dead zones and why multi-hop GeoBroadcast relaying or elevated
RSU placement is essential on busy multi-lane motorways.

.. _ug:sec:coop:methodology:

Designing Rigorous Automotive and Vehicular Simulation Studies
--------------------------------------------------------------

Co-simulating continuous wireless radios, real-time in-vehicle buses, RTOS
CPUs, and discrete-step road traffic is extraordinarily powerful — and also
notoriously easy to misinterpret if an experiment lacks careful controls.
Before publishing or drawing engineering decisions from an INET automotive
study, apply four core methodological rules:

1. **Always compare against a matched control**:
   Observing that a following car slowed down after receiving a DENM does
   *not* by itself prove the radio message caused the slowdown — SUMO's normal
   car-following model might have braked anyway! Always run a paired control
   with the **exact same SUMO network, route file, traffic seed, and OMNeT++
   seed**, toggling *only* the communication, scheduling, or V2X policy under
   test.

2. **Watch out for SUMO step-boundary quantization**:
   As we proved in :doc:`ch-sumo`, a coarse 100 ms SUMO step quantizes
   continuous millisecond bus/radio latencies into discrete 100 ms jumps. A
   2 ms FlexRay slot delay can appear to have *zero* effect at ``t = 810 ms``
   and a massive *100 ms* penalty at ``t = 898 ms``! Either **sweep the
   incident phase** uniformly across the traffic step or reduce SUMO's native
   ``step-length`` (e.g., to 10 ms or 1 ms) when comparing millisecond-scale
   in-vehicle architectures.

3. **Distinguish bit-exact reproducibility from statistical generalization**:
   Running the same configuration twice with the same OMNeT++ and SUMO seeds
   (including switching between TraCI and embedded ``libsumo``) verifies
   **determinism** — zero unintended nondeterminism. To make statistical claims
   about rear-end collision probability, channel congestion, or stopping
   clearance, vary independent random seeds, traffic realizations, and radio
   fading/interference episodes and report paired differences with confidence
   intervals.

4. **Verify causality end-to-end visually before aggregating scalars**:
   A missing braking event in a summary CSV could stem from a wireless radio
   collision, a DCC airtime throttle, a CAN acceptance-filter mismatch, an ECU
   buffer overflow, a gateway outage, or a severed FlexRay star branch. Always
   spot-check representative runs in Qtenv using
   :ned:`AutomotiveEventChainCanvasVisualizer`,
   :ned:`AutomotiveBusCanvasVisualizer`, and
   :ned:`ItsPacketExchangeCanvasVisualizer` to confirm that every stage of the
   chain behaves as intended before launching a large parameter sweep.

.. _ug:sec:coop:next:

Continuing Your Journey: Under the Hood in the Developer's Guide
----------------------------------------------------------------

.. admonition:: Capstone Check — Putting the Whole Book Together

   1. At 108 km/h (30 m/s), how many meters of stopping clearance does saving
      **200 ms** of end-to-end reaction latency recover — and which layers in
      the 7-stage latency budget can consume or save those 200 ms?
   2. Why does a radar-only ACC platoon suffer **string instability** while a
      CAM-fed CACC platoon damps braking ripples?
   3. Suppose a simulation shows a rear vehicle slowing down after receiving a
      DENM at ``t = 810 ms`` with a 100 ms SUMO step. What two methodological
      checks must you run before claiming your architecture improved stopping
      performance?

You have now completed the full user-level journey through in-vehicle and
vehicular communications in INET — from a single 12 V LIN door wire all the way
to closed-loop cooperative driving across live 5.9 GHz radio and SUMO road
traffic.

Whenever you are ready to inspect C++ class hierarchies, state machines, packet
serializers, or write your own custom automotive applications, protocols, or
SUMO observations, continue in the companion *INET Developer's Guide*:

- :doc:`/developers-guide/ch-can` — CAN / CAN FD / CAN XL & ISO-TP C++ pipeline
  and state machines
- :doc:`/developers-guide/ch-flexray` — FlexRay 17-state POC machine, clock
  correction, and event priority ordering
- :doc:`/developers-guide/ch-automotive-extensions` — LIN, SOME/IP, gateways,
  real-time ECU scheduler, canvas visualizers, and DBC/LDF/FIBEX Python codecs
- :doc:`/developers-guide/ch-its-g5` — ETSI ITS-G5 access profiles, DCC
  admission hooks, GeoNetworking, BTP sockets, and ASN.1 UPER codecs
- :doc:`/developers-guide/ch-sumo` — TraCI & embedded ``libsumo`` session
  architecture, step pipeline, and discontinuous mobility integration
