.. _ug:cha:automotive-ethernet:

Automotive Ethernet Backbones and Time-Sensitive Networking
===========================================================

In :doc:`ch-10base-t1s`, we saw how IEEE 802.3cg **10BASE-T1S** pushes
collision-free 10 Mbit/s Ethernet all the way out to edge sensors and actuators
over a single shared twisted pair without needing a switch at every node. Now
step inward from the vehicle's edge to its **central backbone**.

A modern Automated Driving and Software-Defined Vehicle (SDV) fuses raw streams
from surround-view cameras (hundreds of Mbit/s each), 4D imaging radar, lidar,
high-definition maps, and infotainment displays — while simultaneously carrying
safety-critical braking, steering, and propulsion commands between **Zonal
Gateways** and a **Central Vehicle High-Performance Computer (HPC)**. Neither
10 Mbit/s FlexRay nor 10–20 Mbit/s CAN XL can move gigabits per second of
sensor data.

If you know standard office Ethernet (100BASE-TX and 1000BASE-T), you might
assume automakers simply dropped regular enterprise Ethernet switches and Cat-6
cables into cars. In reality, doing so fails on **both** the physical layer
(weight, connectors, and electromagnetic emissions) **and** the link layer
(unbounded switch queueing jitter). This chapter explains how **Single-Pair
Automotive Ethernet** and **IEEE Time-Sensitive Networking (TSN)** solve both
challenges, bridging :doc:`ch-10base-t1s` cleanly to INET's full TSN reference
in :doc:`ch-tsn` and service-oriented middleware in :doc:`ch-someip`.

.. _ug:sec:autoeth:phy:

Why Office Ethernet Cannot Ride Inside a Car: Single-Pair Ethernet (BASE-T1)
----------------------------------------------------------------------------

Standard enterprise **100BASE-TX** requires two twisted pairs (four copper
wires) and **1000BASE-T** requires four twisted pairs (eight copper wires) plus
bulky, heavy RJ45 connectors that easily loosen under 15 years of road
vibration. Multiplying eight-wire Cat-6 cables across dozens of cameras,
radars, and zonal gateways would add kilograms of copper and bust automotive
electromagnetic compatibility (EMC) limits — radiating radio-frequency noise
directly into the car's own AM/FM, DAB, GNSS, and 5.9 GHz V2X antennas.

IEEE therefore created a dedicated family of **Single-Pair Automotive Ethernet
PHYs** (designated by the **``-T1``** suffix) engineered specifically for
15–40 meter in-vehicle harnesses:

- **One single unshielded twisted pair** (two lightweight copper wires) for
  both **100BASE-T1** (IEEE 802.3bw) and **1000BASE-T1** (IEEE 802.3bp),
  slashing harness weight and cost by up to 70% compared with four-pair cables.
- **Full-duplex over the exact same two wires**: How can two ECUs transmit and
  receive simultaneously at 1,000 Mbit/s on a single copper pair without
  drowning out the incoming signal? Every BASE-T1 PHY uses a **hybrid circuit**
  paired with an adaptive **digital echo canceller**. Because each transceiver
  knows the exact symbols it is transmitting at every instant, it subtracts its
  own local echo digitally from the wire voltage, leaving only the remote
  peer's incoming signal!
- **Bandwidth-efficient PAM3 / PAM4 modulation and scrambling**: Rather than
  emitting sharp high-frequency binary square waves that radiate like radio
  antennas, 100BASE-T1 encodes data into three voltage levels (**PAM3**,
  ``−1, 0, +1``) at just 66.67 Mbaud (keeping fundamental spectral energy
  below ~33 MHz — cleanly beneath the FM broadcast band!) and applies
  pseudo-random **scrambling** so repeating byte patterns never create sharp
  narrowband EMI spikes.

.. list-table:: Automotive Single-Pair Ethernet PHY family
   :header-rows: 1
   :widths: 17 17 15 21 30

   * - Standard
     - Speed & Duplex
     - Topology
     - Line Coding
     - Typical Vehicle Role
   * - **10BASE-T1S** (802.3cg)
     - 10 Mbit/s half-duplex (PLCA)
     - Multidrop bus (≤ 25 m)
     - 4B/5B + DME
     - Switchless zonal edge sensors, lamps, body I/O (:doc:`ch-10base-t1s`)
   * - **100BASE-T1** (802.3bw)
     - 100 Mbit/s full-duplex
     - Point-to-point (≤ 15 m)
     - 3B2T + PAM3 + echo cancel
     - Domain links, cameras, gateways, diagnostics
   * - **1000BASE-T1** (802.3bp)
     - 1 Gbit/s full-duplex
     - Point-to-point (≤ 15–40 m)
     - 80B/81B + RS-FEC + PAM3
     - Zonal-to-HPC backbone, radar/lidar aggregation
   * - **MultiGBASE-T1** (802.3ch)
     - 2.5 / 5 / 10 Gbit/s full-duplex
     - Point-to-point (≤ 15 m)
     - PAM4 + LDPC (shielded)
     - Central ADAS sensor fusion & HPC-to-HPC trunk

Crucially, **every BASE-T1 PHY carries standard IEEE 802.3 Ethernet frames**
upward to the MAC layer — meaning VLANs (IEEE 802.1Q), TSN switches, IPv4/IPv6,
UDP/TCP, and SOME/IP run identically across 10 Mbit/s edge buses and 10 Gbit/s
backbones without protocol translation gateways!

.. figure:: figures/automotive_ethernet_phy_comparison.png
   :align: center
   :width: 100%

   Top (A): Why four-pair office Ethernet is replaced by single-pair
   full-duplex ``BASE-T1`` using PAM3 and adaptive digital echo cancellation.
   Bottom (B): How IEEE 802.1Qbu frame preemption pauses jumbo camera frames
   mid-flight, slashing TSN guard-band waste from 121.8 µs down to 9.9 µs at
   100 Mbit/s.

.. _ug:sec:autoeth:why-tsn:

Why Standard Switched Ethernet Fails Hard Real-Time Control
-----------------------------------------------------------

Even with full-duplex 100BASE-T1 or 1000BASE-T1 links (eliminating wire
collisions completely), **ordinary switched Ethernet is still non-deterministic**
inside the switches themselves.

Suppose a Zonal Switch shares one 100 Mbit/s egress link to the Front-Right
brake zone between two flows: a high-bandwidth ADAS camera sending 1,500-byte
video packets and an urgent 64-byte emergency brake command. Even if you mark
the brake packet with the highest IEEE 802.1Q strict priority:

1. **Non-preemptive head-of-line blocking**: If a 1,522-byte (wire-size)
   camera frame started transmitting just **1 µs** before the brake command
   arrived at the switch egress port, the switch cannot abort it. At
   100 Mbit/s, the brake command must wait up to:

   .. math::

      T_{\text{block}} = \frac{1{,}522\text{ bytes} \times 8\text{ bits/byte}}{100 \times 10^6\text{ bit/s}}
                       \approx 121.8\text{ }\mu\text{s}

   And if the brake packet crosses four switches, blocking and cross-traffic
   bursts accumulate unpredictably at every hop.
2. **No shared clock**: Independent switch oscillators drift apart, making it
   impossible to align periodic sensor sampling and actuator commands across
   the car to microsecond accuracy.
3. **Slow failure recovery**: Classic Ethernet Spanning Tree (RSTP) takes tens
   to hundreds of milliseconds to detect a severed backbone cable and reconverge
   — an eternity for an ASIL-D brake-by-wire command.

.. _ug:sec:autoeth:tsn-pillars:

The Four Pillars of Automotive Time-Sensitive Networking (TSN)
--------------------------------------------------------------

**IEEE 802.1 Time-Sensitive Networking (TSN)** upgrades standard switched
Ethernet into a hard real-time, fault-tolerant automotive backbone through four
complementary mechanisms that mirror — and generalize — the guarantees we saw
earlier in FlexRay:

.. figure:: figures/automotive_ethernet_tsn.png
   :align: center
   :width: 100%

   Top (A): Zonal Automotive Ethernet backbone linking a Central Vehicle HPC to
   Front-Left and Front-Right TSN switches over single-pair full-duplex
   1000BASE-T1 links with IEEE 802.1CB (FRER) seamless ring redundancy. Bottom
   (B): Inside a TSN switch egress port, where IEEE 802.1Qbv Gate Control Lists
   and Guard Bands protect express braking traffic from jumbo camera frames.

1. **Sub-Microsecond Time Synchronization — IEEE 802.1AS (gPTP)**:
   Just as FlexRay relied on a shared macrotick grid, TSN synchronizes every
   switch and zonal controller to a common **Grandmaster (GM)** clock using the
   **generalized Precision Time Protocol (gPTP)**. Each link continuously
   measures its own peer-to-peer propagation delay (``Pdelay_Req`` /
   ``Pdelay_Resp``), and every bridge measures the exact *residence time* a
   ``Sync`` message spent inside its switch fabric, correcting the timestamp on
   the fly. The result is sub-microsecond alignment across the entire car
   (with multi-domain gPTP providing backup grandmasters so no single clock
   failure breaks synchronization).

2. **Time-Aware Shaping & Guard Bands — IEEE 802.1Qbv (TAS) + 802.1Qbu**:
   Each TSN switch egress port separates traffic into up to 8 priority queues
   (e.g., ``Q7`` for scheduled braking/steering, ``Q6`` for ADAS video, ``Q0``
   for best-effort OTA updates), each guarded by an electronic **transmission
   gate** controlled by a repeating **Gate Control List (GCL)** synchronized to
   gPTP (Panel B above).

   - During the **Express window**, only ``Q7`` opens — giving safety-critical
     control frames a completely empty wire with near-zero jitter!
   - Right before ``Q7`` opens, the switch enforces a **Guard Band** (closing
     all lower-priority gates for one maximum frame duration) so no jumbo
     1,500-byte video frame can spill over into the Express window.
   - **How IEEE 802.1Qbu / 802.3br (Frame Preemption) recovers wasted Guard
     Band airtime**: Holding the link idle for a full 1,522-byte guard band
     wastes ~122 µs per cycle at 100 Mbit/s. Frame preemption solves this by
     letting an Express frame **pause** an in-progress preemptable best-effort
     frame after as little as **64–124 bytes**, send the urgent brake frame
     immediately, and then seamlessly resume the remaining fragments of the
     paused frame! That shrinks the guard band by **> 10×** (from ~122 µs down
     to ~10 µs at 100 Mbit/s).

   .. admonition:: Worked Guard-Band Calculation: Why Preemption Saves Bandwidth

      Consider a 100 Mbit/s zonal Ethernet link running a **1 ms** IEEE 802.1Qbv
      cycle:

      - **Without Frame Preemption**: Guard band = :math:`1{,}522\text{ B} \approx 121.8\text{ }\mu\text{s}`
        — burning **12.2%** of the link's entire bandwidth on dead guard air
        every single millisecond!
      - **With IEEE 802.1Qbu Frame Preemption**: Worst-case non-preemptable
        fragment = :math:`124\text{ B} \approx 9.9\text{ }\mu\text{s}` —
        slashing guard-band overhead to **under 1%** while preserving the exact
        same zero-jitter guarantee for ``Q7`` express frames.

3. **Credit-Based Shaping — IEEE 802.1Qav (CBS)**:
   High-rate ADAS cameras and infotainment streams generate back-to-back frame
   bursts that could starve other traffic even outside Express windows. CBS
   assigns each AVB/ADAS class a **credit counter** that decreases while the
   queue transmits (at ``sendSlope``) and refills while packets wait (at
   ``idleSlope``), smoothing bursts evenly across time without needing rigid
   microsecond GCL slots for every camera frame.

4. **Seamless Spatial Redundancy — IEEE 802.1CB (FRER)**:
   Recall how FlexRay protected ASIL-D braking by sending identical copies on
   independent Channel A and Channel B. **Frame Replication and Elimination for
   Reliability (FRER)** brings that exact zero-failover-time guarantee to
   switched Ethernet: the sender (or ingress switch) tags each critical frame
   with a sequence number and **replicates** it across two physically disjoint
   paths around the vehicle ring (Path A via Front-Left, Path B via
   Front-Right, Panel A above). The receiving switch keeps the first arriving
   copy and **eliminates** the duplicate. If a crash severs one cable, the
   surviving copy arrives in the exact same millisecond with **zero
   reconvergence delay**!

.. _ug:sec:autoeth:inet:

Assembling an Automotive Ethernet + TSN Backbone in INET
--------------------------------------------------------

INET provides comprehensive, modular implementations of all four TSN pillars
(detailed exhaustively in the immediately following chapter :doc:`ch-tsn`). In
an automotive simulation, you typically combine:

- :ned:`TsnClock` (or a :ned:`TsnDevice` acting as gPTP grandmaster on the
  Central HPC) running :ned:`Gptp` across all zonal links.
- :ned:`TsnSwitch` for each Zonal Gateway / Backbone Switch, with
  ``hasTimeSynchronization = true``, ``hasEgressTrafficShaping = true``, and
  optionally ``hasFramePreemption = true`` and ``hasStreamRedundancy = true``.
- :ned:`EthernetPlcaInterface` on edge ports of a :ned:`TsnSwitch` whenever a
  zonal switch bridges directly onto a 10BASE-T1S multidrop edge bus!
- :ned:`PeriodicGate` on egress queues (used both in full TSN switches and in
  lightweight zonal comparison models such as the zonal platform in
  :doc:`ch-automotive-platform`).

A minimal ``omnetpp.ini`` excerpt enabling gPTP synchronization and an
IEEE 802.1Qbv time-aware express window on a zonal switch port looks like this:

.. code-block:: ini

   # Enable gPTP time synchronization and egress gate shaping across zonal switches
   *.zonalSwitch*.hasTimeSynchronization = true
   *.zonalSwitch*.hasEgressTrafficShaping = true

   # Partition egress port into 2 queues: Q1 = Express Brake, Q0 = Best-Effort / ADAS
   *.zonalSwitch*.eth[*].macLayer.queue.numTrafficClasses = 2
   *.zonalSwitch*.eth[*].macLayer.queue.transmissionGate[1].initiallyOpen = true
   *.zonalSwitch*.eth[*].macLayer.queue.transmissionGate[1].durations = [200us, 800us]
   *.zonalSwitch*.eth[*].macLayer.queue.transmissionGate[0].initiallyOpen = false
   *.zonalSwitch*.eth[*].macLayer.queue.transmissionGate[0].durations = [200us, 678us, 122us]

Notice how ``transmissionGate[0]`` closes **122 µs** early (the Guard Band!)
before ``transmissionGate[1]`` opens its 200 µs Express Brake window at the
start of every 1 ms cycle.

.. _ug:sec:autoeth:next:

Where to Go Next
----------------

.. admonition:: Chapter Check — Make Sure You Can Explain

   1. How does a **100BASE-T1** or **1000BASE-T1** transceiver transmit and
      receive simultaneously on a single unshielded twisted pair while keeping
      radiated emissions below the FM radio band?
   2. Why does strict priority alone fail to guarantee microsecond jitter on a
      switched 100 Mbit/s Ethernet link shared with 1,500-byte camera frames?
   3. How do **Guard Bands** and **IEEE 802.1Qbu Frame Preemption** work
      together, and why does **IEEE 802.1CB (FRER)** replace Spanning Tree
      (RSTP) on ASIL-D zonal rings?

To dive into the complete INET configuration reference for every TSN mechanism
(per-stream filtering and policing, automatic gate schedule computation,
cut-through switching, credit-based shaping, frame preemption, and FRER stream
configurators), continue directly to :doc:`ch-tsn` (**Time-Sensitive
Networking**). Once you understand the deterministic Ethernet backbone, proceed
to :doc:`ch-someip` to see how modern Software-Defined Vehicles run dynamic,
service-oriented **SOME/IP** applications on top of it.
