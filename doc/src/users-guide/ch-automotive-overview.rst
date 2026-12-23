.. _ug:cha:automotive-overview:

Automotive and Vehicular Communications
=======================================

Modern vehicles are rolling distributed computer networks. A contemporary
passenger car contains anywhere from 30 to over 100 embedded microcontrollers
— called **Electronic Control Units (ECUs)** — responsible for everything from
opening a power window and aiming a side mirror to orchestrating anti-lock
braking, steering-by-wire, adaptive cruise control, and cooperative warnings
with neighboring vehicles on a highway.

If you already know general digital communications (Ethernet, IP, TCP/UDP, and
IEEE 802.11 Wi-Fi), you might wonder why automakers did not simply wire every
sensor and actuator in a car with standard office Ethernet and put a regular
Wi-Fi router on the roof. This chapter answers that question, introduces the
core engineering forces behind **in-vehicle** and **vehicular (V2X)**
communications, and maps out a coherent learning path through INET's
automotive models.

.. _ug:sec:automotive:why-different:

Why Vehicles Need Specialized Networks
--------------------------------------

Enterprise and Internet networks are designed to maximize *average throughput*
and *flexibility* across benign indoor environments. Automotive networks face
five sharply different constraints that reshape every layer of the stack:

1. **Hard real-time determinism**: When an anti-lock braking system (ABS)
   computes wheel slip every 5 milliseconds, a message that arrives 20 ms late
   is worse than useless — it is a safety hazard. What matters is not average
   latency, but a provable **worst-case latency bound** and low **jitter**
   (variation in arrival time).
2. **Functional safety and fault containment**: Under ISO 26262, safety-critical
   functions carry Automotive Safety Integrity Levels from **ASIL-A** (lowest)
   up to **ASIL-D** (highest, e.g., braking and steering). A single short-circuited
   sensor or a malfunctioning ECU stuck in an infinite transmit loop (a
   *"babbling idiot"*) must never silence the rest of the vehicle's bus.
3. **Harsh physical environment and EMC**: Under-the-hood electronics endure
   temperatures from −40 °C to +125 °C, severe vibration, and strong
   electromagnetic interference (EMI) from ignition coils and electric
   traction inverters. At the same time, cables inside the car must radiate
   almost zero electromagnetic noise so they do not jam the car's own radio
   receivers.
4. **Wiring harness weight and cost**: After the engine/battery and chassis,
   the copper wiring harness is often the third heaviest and most expensive
   component in a vehicle — easily exceeding 40–60 kg and 3 km of wire. Saving
   even one wire per door or replacing point-to-point cables with a shared
   single-pair bus directly saves weight, assembly time, and vehicle range.
5. **High-speed wireless mobility (V2X)**: Outside the vehicle, cars pass each
   other on opposite highway lanes at relative speeds exceeding 250 km/h. Two
   vehicles may remain within radio range for only a few seconds while
   experiencing rapid Doppler shifts and reflections from trucks and buildings.
   Standard Wi-Fi scanning, authentication, and DHCP handshakes would barely
   finish before the cars were already out of range.

.. admonition:: Core Distinction: "Fast" vs. "Real-Time" (and Fail-Safe vs. Fail-Operational)

   In general Internet networking, **"fast"** usually means high *average
   throughput* (e.g., downloading a file at 1 Gbit/s) and low *average
   latency*. In automotive engineering, **"real-time"** means **bounded
   worst-case latency**: a 500 kbit/s bus that *guarantees* a brake message
   arrives within 2.0 ms every single time is far safer than a 1 Gbit/s link
   that averages 0.1 ms but occasionally stalls for 40 ms during a traffic burst.

   Similarly, functional safety distinguishes two fault behaviors:

   - **Fail-safe**: When a fault occurs, the system can safely shut down (e.g.,
     disabling cruise control or an infotainment screen and handing control to
     the driver).
   - **Fail-operational**: Even after a single wire break, short circuit, or
     ECU crash, the system **must keep operating** until the vehicle reaches a
     safe stop (mandatory for steer-by-wire, brake-by-wire, and Level 3+
     automated driving). That requirement directly drives dual-channel FlexRay,
     active stars, and IEEE 802.1CB FRER Ethernet redundancy.

Two Organizing Axes of In-Vehicle Networks
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

As you read the chapters ahead, notice that almost every design trade-off in
in-vehicle networking sits along two orthogonal axes:

1. **Event-Triggered vs. Time-Triggered Access**: Event-triggered buses (like
   **CAN**) react immediately when an unscheduled event happens, arbitrating by
   priority — flexible and responsive, but subject to contention jitter under
   heavy load. Time-triggered networks (like **LIN**, **FlexRay Static**, and
   **TSN 802.1Qbv**) pre-allocate exact recurring time windows on a shared
   clock — rigid to configure, yet delivering mathematically provable
   microsecond bounds.
2. **Signal-Oriented vs. Service-Oriented Communication**: Legacy buses pack
   fixed numeric *signals* (wheel speed, coolant temperature) into cyclic
   broadcast frames defined in static databases (DBC/LDF/FIBEX). Modern
   Software-Defined Vehicles add *service-oriented* IP middleware (**SOME/IP**)
   so high-bandwidth sensors and software features can discover each other and
   exchange data strictly on demand.

.. _ug:sec:automotive:latency-budget:

The Master Framework: End-to-End Latency Budgets & Mental Bridge
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Before diving into individual bus protocols, keep one unifying equation in mind
as you read the entire book. Whenever a safety-critical command travels from a
physical event (a lead car slamming on its brakes, or a wheel slipping on ice)
to a physical actuator, its total worst-case delay is the sum of **seven
distinct stages**:

.. math::

   T_{\text{e2e,max}} = T_{\text{v2x}} + T_{\text{pack}} + T_{\text{access}}
                        + T_{\text{wire}} + T_{\text{gw/tsn}} + T_{\text{cpu}}
                        + T_{\text{act}} \le D_{\text{safety}}

Every chapter ahead exists to understand, measure, and strictly bound one or
more terms in that sum — and every concept maps cleanly onto ideas you already
know from general digital communications:

.. figure:: figures/automotive_latency_budget.png
   :align: center
   :width: 100%

   Top (A): The seven stages that compose an end-to-end automotive control-loop
   latency budget. Bottom (B): A quick mental bridge translating familiar
   Internet/Wi-Fi concepts into their automotive and vehicular equivalents.

.. _ug:sec:automotive:domains:

Vehicle Functional Domains and E/E Architecture Evolution
---------------------------------------------------------

Because no single protocol is simultaneously dirt-cheap (like a single-wire
door bus), strictly deterministic (like a 10 Mbit/s dual-channel brake bus),
and capable of carrying gigabit camera streams, vehicles partition their
electronics into **functional domains** and interconnect them through
progressively more integrated **Electrical/Electronic (E/E) architectures**.

The five classic functional domains are:

- **Body and Comfort**: doors, windows, mirrors, seats, wipers, climate
  control, and exterior lighting. Latency requirements are relaxed (tens of
  milliseconds), data rates are tiny (a few bytes per poll), and **unit cost**
  dominates.
- **Powertrain**: engine management, battery management (BMS), electric motor
  inverter, and transmission control. Requires tight 1–10 ms control loops,
  high noise immunity, and reliable priority arbitration.
- **Chassis and Active Safety**: anti-lock braking (ABS), electronic stability
  control (ESC), electric power steering (EPS), and active suspension. Often
  requires **ASIL-D** fault tolerance, redundant channels, and strictly bounded
  jitter.
- **ADAS and Automated Driving**: radar, lidar, surround cameras, sensor
  fusion, and path planning. Demands high bandwidth (100 Mbit/s to multi-Gbit/s)
  combined with tight time synchronization.
- **Infotainment, Diagnostics, and Telematics / V2X**: head unit, instrument
  cluster, OBD-II diagnostics, over-the-air (OTA) software updates, and
  Vehicle-to-Everything (V2X) radio links.

Over the past three decades, vehicle E/E architectures have evolved through
three distinct generations — all of which you can build and compare directly
in INET:

.. figure:: figures/automotive_ee_evolution.png
   :align: center
   :width: 100%

   Evolution of in-vehicle E/E architectures — from Distributed flat buses to
   Domain-Centralized gateways and modern Zonal computers coupled with external
   V2X communications. Icons shown are INET's realistic automotive node icons.

1. **Distributed (Legacy) Architecture**: Each function gets its own dedicated
   ECU (one for ABS, one for the engine, one for each door) wired onto flat
   shared **CAN** and **LIN** buses. This kept individual ECUs simple, but as
   features multiplied past 70–100 ECUs, wiring harnesses became heavy and
   shared buses saturated.
2. **Domain-Centralized Architecture**: Related functions are consolidated into
   powerful **Domain Controllers** (Powertrain, Chassis, Body, Infotainment)
   connected through a **Central Gateway** that bridges legacy CAN buses,
   deterministic **FlexRay** chassis clusters, and a high-speed **Automotive
   Ethernet** backbone. Diagnostics enter via **ISO-TP / UDS** over CAN or
   Ethernet.
3. **Zonal Architecture (Software-Defined Vehicle, SDV)**: Instead of grouping
   wiring by *function*, sensors and actuators are wired to the physically
   nearest **Zonal Gateway** (Front-Left, Front-Right, Rear) using short local
   **LIN**, **CAN FD/XL**, or **10BASE-T1S** multidrop links. Zonal gateways
   forward data over a time-synchronized **Ethernet TSN** backbone to a
   **Central Vehicle High-Performance Computer (HPC)** running service-oriented
   **SOME/IP** software and receiving external **ETSI ITS-G5** V2X messages.

.. _ug:sec:automotive:protocol-landscape:

The Protocol Landscape: Choosing the Right Tool
-----------------------------------------------

Think of a modern vehicle's network as a **hierarchy**, much like memory
caches in a CPU: slow, ultra-cheap sub-buses at the very edge; medium-speed,
battle-tested control buses in the middle; and deterministic high-speed links
in the backbone — plus wireless V2X connecting the vehicle to the surrounding
road environment.

.. figure:: figures/automotive_protocol_landscape.png
   :align: center
   :width: 100%

   Engineering trade-off landscape of automotive and vehicular protocols
   modeled in INET, mapped by nominal data rate (vertical log axis) and timing
   determinism (horizontal axis), alongside higher-layer middleware and traffic
   co-simulation.

The table below summarizes how every automotive protocol in INET fits into
this hierarchy and where it is covered in this guide:

.. list-table:: Summary of automotive and vehicular technologies in INET
   :header-rows: 1
   :widths: 17 15 17 25 26

   * - Technology
     - Typical Speed
     - Medium Access
     - Primary Automotive Role
     - User's Guide Chapter
   * - **LIN 2.2A**
     - 19.2 kbit/s
     - Single-master cyclic schedule
     - Ultra-low-cost 1-wire body sensors & actuators (doors, mirrors, lamps)
     - :doc:`ch-lin`
   * - **Classical CAN / CAN FD / CAN XL**
     - 500 kbit/s – 20 Mbit/s
     - Non-destructive bitwise CSMA/CR
     - Powertrain, body, diagnostics (ISO-TP/UDS), heavy vehicles (J1939)
     - :doc:`ch-can`
   * - **FlexRay v3.0.1**
     - 10 Mbit/s (×2 ch)
     - Hybrid TDMA (static) + FTDMA (dynamic)
     - Safety-critical x-by-wire chassis & redundant backbone
     - :doc:`ch-flexray`
   * - **10BASE-T1S**
     - 10 Mbit/s
     - Single-pair multidrop PLCA
     - Switchless all-Ethernet edge connectivity in zonal vehicles
     - :doc:`ch-10base-t1s`
   * - **Automotive Ethernet & TSN**
     - 100 Mbit/s – 10 Gbit/s
     - Single-pair full-duplex + 802.1Qbv / gPTP / FRER
     - High-bandwidth deterministic backbone for domain & zonal HPCs
     - :doc:`ch-automotive-ethernet`, :doc:`ch-tsn`
   * - **SOME/IP & SD**
     - Over IP/UDP
     - Service-oriented RPC & discovery
     - Dynamic middleware for SDVs, ADAS, and infotainment services
     - :doc:`ch-someip`
   * - **Gateways & ECU RTOS**
     - Cross-bus + CPU
     - Routing, buffering, fixed-priority RTOS
     - Bridging CAN/LIN/FlexRay/TSN, ECU scheduling, DBC/LDF/FIBEX tooling
     - :doc:`ch-automotive-platform`
   * - **ETSI ITS-G5**
     - 6 – 27 Mbit/s
     - 5.9 GHz OCB (802.11p / 802.11bd) + DCC
     - Cooperative V2V/V2I safety (CAM, DENM, MAPEM, SPATEM)
     - :doc:`ch-its-g5`
   * - **Eclipse SUMO**
     - Co-simulation
     - Discrete traffic steps (TraCI / libsumo)
     - Realistic microscopic road traffic, signals, pedestrians & 3D shadowing
     - :doc:`ch-sumo`
   * - **Cooperative Driving & Studies**
     - End-to-end V2X + Bus + Traffic
     - EEBL, GLOSA, CACC, Merge, Matched Controls
     - Full closed-loop connected-vehicle use cases & rigorous methodology
     - :doc:`ch-cooperative-driving`

.. _ug:sec:automotive:icons-and-reading-path:

How to Read This Book: A Coherent Learning Path
-----------------------------------------------

The automotive chapters of this User's Guide are structured as a progressive
course — each chapter builds on the limitations uncovered by the previous one:

1. **Start at the edge with** :doc:`ch-lin` **(LIN)**: Learn how a single wire
   and a master-owned schedule eliminate expensive quartz crystals in door and
   mirror ECUs — and see why master polling cannot react immediately to
   unscheduled emergencies.
2. **Move to event-driven priority arbitration in** :doc:`ch-can` **(CAN, CAN
   FD, CAN XL & ISO-TP)**: Discover how differential wired-AND signaling lets
   multiple ECUs arbitrate bit-by-bit with zero collision loss, how error
   confinement isolates faulty nodes, how CAN evolved toward 2048-byte
   payloads, and how ISO-TP carries multi-kilobyte diagnostics.
3. **Add hard time-triggered determinism and fault tolerance in**
   :doc:`ch-flexray` **(FlexRay)**: See why safety-critical x-by-wire systems
   combine static TDMA slots, independent dual channels, active stars, and
   distributed Fault-Tolerant Midpoint (FTM) clock synchronization.
4. **Bring Ethernet to the edge and backbone with** :doc:`ch-10base-t1s`
   **(10BASE-T1S PLCA)**, :doc:`ch-automotive-ethernet` **(Single-Pair
   Automotive Ethernet & TSN Theory)**, and :doc:`ch-tsn` **(INET TSN
   Reference)**: Understand how PLCA turns a single twisted pair into a
   collision-free multidrop Ethernet bus, how PAM3 full-duplex echo
   cancellation runs 100 Mbit/s–10 Gbit/s over one pair, and how gPTP,
   802.1Qbv gates, frame preemption, and FRER scale determinism to gigabit
   zonal backbones.
5. **Step up to software-defined middleware in** :doc:`ch-someip`
   **(SOME/IP)**: Contrast traditional cyclic signal broadcasting with
   dynamic service discovery and remote procedure calls over IP/UDP.
6. **Integrate the whole car in** :doc:`ch-automotive-platform` **(Gateways,
   ECU Scheduling & Connected Vehicle Platform)**: Combine CAN, LIN, FlexRay,
   TSN Ethernet, fixed-priority real-time CPU scheduling, signal databases
   (DBC/LDF/FIBEX), and Qtenv automotive visualizers to compare Distributed,
   Domain, and Zonal vehicles end-to-end.
7. **Connect the vehicle to the road in** :doc:`ch-its-g5` **(ETSI ITS-G5)**
   and :doc:`ch-sumo` **(Eclipse SUMO Co-Simulation)**: Learn how 5.9 GHz OCB
   radios, three-layer Decentralized Congestion Control, and geographic routing
   deliver cooperative warnings across moving highway traffic — and how
   closed-loop SUMO coupling turns received radio packets into real braking and
   signal decisions.
8. **Master end-to-end connected vehicle applications and study design in**
   :doc:`ch-cooperative-driving` **(Cooperative Driving & Connected Vehicle
   Studies)**: Tie every in-vehicle and vehicular layer together across EEBL
   stopping-margin physics, GLOSA smart intersections, CACC platooning,
   cooperative merging, 3D truck shadowing, and rigorous experimental
   methodology.

For readers who want to look under the hood at the C++ class hierarchies,
packet pipelines, state machines, and extension hooks, the companion
*INET Developer's Guide* mirrors this path in :doc:`/developers-guide/ch-can`,
:doc:`/developers-guide/ch-flexray`, :doc:`/developers-guide/ch-its-g5`,
:doc:`/developers-guide/ch-sumo`, and
:doc:`/developers-guide/ch-automotive-extensions`.

.. _ug:sec:automotive:icon-legend:

Visual Conventions and Qtenv Automotive Icons
---------------------------------------------

Throughout this book's diagrams — and in INET's live Qtenv simulations —
typical automotive objects are represented using INET's built-in automotive
icon set (``images/automotive/realistic/``, alongside alternative ``prism``
and ``original`` sets sharing the same names and size suffixes ``_vs``,
``_s``, ``_l``, ``_vl``):

.. figure:: figures/automotive_icon_legend.png
   :align: center
   :width: 100%

   Complete visual vocabulary of INET's twelve realistic automotive icons used
   across this guide's architectural diagrams and live Qtenv canvases.

Any NED node can adopt these icons directly through its display string, for
example ``@display("i=automotive/realistic/gateway;is=s")``.

.. admonition:: Chapter Check — Make Sure You Can Explain

   1. Why can a 500 kbit/s CAN bus be *safer* for braking than an unshaped
      1 Gbit/s office Ethernet link?
   2. What is the difference between **fail-safe** and **fail-operational**
      requirements, and why does steer-by-wire demand the latter?
   3. How do **Distributed**, **Domain-Centralized**, and **Zonal** E/E
      architectures trade off wiring harness weight against compute
      centralization and real-time scheduling complexity?
