.. _ug:cha:10BASE-T1S:

Ethernet 10BASE-T1S
===================

For decades, Ethernet lived strictly in the *switched* world: every host needed
its own dedicated point-to-point cable running to a port on an Ethernet switch.
In an office building that is trivial, but inside a car it creates an obvious
barrier — putting an Ethernet switch port, multiple twisted pairs, and a
high-power PHY on every ultrasonic parking sensor, smart headlamp, or seat
controller would be far too heavy and expensive. Historically, that forced
vehicles to mix Ethernet backbones with CAN and LIN edge buses bridged by
complex translation gateways.

**IEEE 802.3cg-2019 (10BASE-T1S)** — *"10 Mbit/s Single-Pair Ethernet, Short
Reach"* — removes that barrier. It runs standard 10 Mbit/s Ethernet frames
over a **single unshielded twisted pair** in a **shared multidrop bus
topology** (up to at least 8 nodes along 25 meters, no switch required!), and
replaces chaotic CSMA/CD collisions with **Physical Layer Collision Avoidance
(PLCA)** for deterministic, bounded latency. This chapter explains the theory
behind 10BASE-T1S and PLCA, and shows how to build and analyze 10BASE-T1S
networks in INET.

.. _ug:sec:10baset1s:theory:

Theoretical Foundations of 10BASE-T1S and PLCA
----------------------------------------------

Why Classic Half-Duplex CSMA/CD Fails in Vehicles
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

If you connect eight hosts onto a single shared coax or twisted-pair wire using
classic 1980s half-duplex Ethernet (**CSMA/CD**), every node listens for
silence and transmits whenever it wants. When two nodes start within one
propagation delay of each other, their signals collide, both abort, and both
pick a random **binary exponential backoff** wait. Under heavy traffic,
collisions cascade, utilization collapses, and worst-case latency becomes
**unbounded** — completely unacceptable for automotive control loops.

Yet notice a subtle insight: in a short 25-meter automotive bus, propagation
delay end-to-end is only ~125 nanoseconds (just 1.25 bit-times at 10 Mbit/s!).
Instead of letting nodes collide and back off randomly, **PLCA** inserts a
lightweight **Reconciliation Sublayer (RS)** right between the standard
Ethernet CSMA/CD MAC and PHY to coordinate silent, collision-free turns on the
wire.

How Physical Layer Collision Avoidance (PLCA) Works
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

PLCA assigns each node on the multidrop bus a unique integer identifier
``localNodeId`` from ``0`` to ``N − 1`` (where ``N = nodeCount``):

- **Node 0 is the PLCA Coordinator**: It starts every round-robin **transmit
  cycle** by broadcasting a short 20-bit-time **BEACON** symbol (2 µs at
  10 Mbit/s).
- **Transmit Opportunities (TOs)**: Immediately after the BEACON, **TO 0**
  belongs to Node 0, followed sequentially by **TO 1** (Node 1), **TO 2**
  (Node 2), and so on up to **TO N − 1**.
- **Use it or yield it in 2 µs**: When a node's own TO arrives:

  - If the node has a frame queued, its PLCA sublayer immediately asserts a
    **COMMIT** signal on the wire to claim the medium and lets its Ethernet MAC
    transmit the full Ethernet frame (and optionally a bounded burst of
    additional frames when burst mode is configured). Because every other node
    sees the wire busy (carrier sense), **zero collisions occur**.
  - If the node has *nothing* to send, it stays silent. After a brief
    **TO timer** (nominally **20 bit-times = 2 µs**), every node on the bus
    automatically increments its local TO counter to the next node!

- **Restarting the cycle**: Once ``TO = nodeCount − 1`` finishes (either with
  a frame or 2 µs of silence), Node 0 emits the next **BEACON** and a fresh
  round begins immediately.

.. figure:: figures/plca_multidrop_cycle.png
   :align: center
   :width: 100%

   Ethernet 10BASE-T1S single-pair multidrop topology with
   :ned:`EthernetPlcaInterface` layer stack (A) and a collision-free PLCA
   Transmit Opportunity cycle (B), showing how silent nodes yield in just
   20 bit-times (2 µs) while active nodes claim the wire with ``COMMIT``.

.. admonition:: Worked Latency Bound: Why PLCA Is Deterministic

   Consider ``N = 8`` ECUs sharing a 10 Mbit/s 10BASE-T1S bus, each sending up
   to 128-byte Ethernet frames (including preamble, IFG, and framing, roughly
   :math:`T_{\text{frame}} \approx 120\text{ }\mu\text{s}`). Even in the
   absolute worst case — where all 7 other ECUs transmit back-to-back right
   before your ECU's turn — your maximum waiting time before starting
   transmission is strictly bounded by:

   .. math::

      T_{\text{wait,max}} \le T_{\text{BEACON}} + (N - 1) \cdot T_{\text{frame}}
                          \approx 2\text{ }\mu\text{s} + 7 \times 120\text{ }\mu\text{s}
                          = 842\text{ }\mu\text{s}

   And when the other 7 ECUs are idle, the cycle zips past them in just
   :math:`7 \times 2\text{ }\mu\text{s} = 14\text{ }\mu\text{s}`! Unlike
   pure static TDMA (which wastes empty slots) or CSMA/CD (which suffers random
   collision backoff), PLCA achieves **both high utilization and a tight,
   provable worst-case latency bound** — while carrying genuine Ethernet/IP/UDP
   packets with zero gateway protocol conversion!

.. _ug:sec:10baset1s:overview:

Overview of INET's 10BASE-T1S Model
-----------------------------------

INET implements select features of IEEE 802.3cg-2019 in both point-to-point
and multidrop topologies.

Because INET's default Ethernet model fuses CSMA/CD MAC and PHY logic into one
module, the 10BASE-T1S model provides cleanly separated CSMA/CD MAC and PHY
layers so that the :ned:`EthernetPlca` Reconciliation Sublayer can sit directly
between them. Key modules for multidrop topologies include:

- :ned:`EthernetPlcaHost`: models a network node equipped for multidrop links.
- :ned:`EthernetPlcaInterface`: models a network interface with the three-layer
  ``MAC ↔ PLCA ↔ PHY`` stack.
- :ned:`EthernetPlca`: implements the IEEE 802.3cg PLCA control and data state
  machines (Coordinator BEACON, TO counter, COMMIT, burst mode).
- :ned:`EthernetCsmaMac`: implements the Ethernet CSMA/CD MAC protocol suitable
  for use above PLCA.
- :ned:`EthernetCsmaPhy`: implements the Ethernet CSMA/CD PHY protocol suitable
  for use below PLCA.
- :ned:`EthernetMultidropLink`: models a segment of the single twisted-pair
  cable (carrying propagation delay).
- :ned:`WireJunction`: universal passive wiring tap joining trunk segments and
  node drop stubs.

.. _ug:sec:10baset1s:p2p:

Point-to-Point Links
--------------------

In point-to-point mode (just two nodes on a single twisted pair, full-duplex),
PLCA is unnecessary. Use INET's standard Ethernet model — specifically the
:ned:`EthernetLink` channel (configured at ``10Mbps``) and
:ned:`EthernetInterface` containing the full-duplex :ned:`EthernetMacPhy`
module.

.. _ug:sec:10baset1s:multidrop:

Building Multidrop Links in INET
--------------------------------

To construct an Ethernet 10BASE-T1S multidrop bus, connect multiple
:ned:`EthernetPlcaHost` modules through :ned:`EthernetMultidropLink` channels
and :ned:`WireJunction` taps. Set the cable length (or delay) on each channel
to model physical propagation delay along the trunk and stubs:

.. code-block:: ned

   network ZonalMultidropBus
   {
       submodules:
           coordinator: EthernetPlcaHost {
               @display("p=100,100;i=automotive/realistic/gateway");
           }
           sensor1: EthernetPlcaHost {
               @display("p=260,100;i=automotive/realistic/ecu");
           }
           actuator1: EthernetPlcaHost {
               @display("p=420,100;i=automotive/realistic/ecu");
           }
           tap0: WireJunction;
           tap1: WireJunction;
       connections:
           coordinator.ethg++ <--> EthernetMultidropLink { length = 2m; } <--> tap0.port++;
           sensor1.ethg++     <--> EthernetMultidropLink { length = 1m; } <--> tap0.port++;
           tap0.port++        <--> EthernetMultidropLink { length = 4m; } <--> tap1.port++;
           actuator1.ethg++   <--> EthernetMultidropLink { length = 1m; } <--> tap1.port++;
   }

In ``omnetpp.ini``, assign unique consecutive PLCA node IDs starting at ``0``
(Coordinator) and set ``nodeCount`` on Node 0:

.. code-block:: ini

   *.coordinator.eth[0].plca.localNodeId = 0
   *.coordinator.eth[0].plca.nodeCount = 3
   *.sensor1.eth[0].plca.localNodeId = 1
   *.actuator1.eth[0].plca.localNodeId = 2

For mixed zonal vehicle networks, you can seamlessly attach a 10BASE-T1S
multidrop segment to a :ned:`StandardHost`, :ned:`EthernetSwitch`, or
:ned:`TsnSwitch` by replacing only the interface facing the multidrop bus with
:ned:`EthernetPlcaInterface`. Ensure that **every** interface sharing the
multidrop wire uses :ned:`EthernetPlcaInterface`.

.. _ug:sec:10baset1s:results:

Result Analysis and State-Machine Visualization
-----------------------------------------------

The 10BASE-T1S modules record detailed vectors and scalars across
:ned:`EthernetCsmaMac`, :ned:`EthernetPlca`, and :ned:`EthernetCsmaPhy`. Key
statistics to inspect when diagnosing PLCA cycles include:

- TX queue length
- MAC state machine state
- PLCA transmit opportunity ID (``TO``)
- PLCA control state machine state
- PLCA data state machine state (``BEACON``, ``COMMIT``, data forwarding)
- PHY state machine state
- PHY transmitted and received signal types

Because understanding how BEACONs, TO transitions, and MAC transmissions
interlock across multiple nodes can be subtle, plot these statistics together
on a stacked multi-subplot chart with a shared time axis in the OMNeT++ Result
Analysis Tool:

1. Select the desired statistics on the **Browse data** page.
2. Right-click and choose **Plot using line chart on separate axis with
   Matplotlib**.
3. Open the chart configuration dialog, go to the **Line** tab, and enable
   **Display enums as colored strips**.

.. note::

   For long-running simulations, enum state vectors grow large and can slow
   interactive chart rendering. Open the chart configuration dialog and set a
   focused start/end window on the **Input** tab to zoom cleanly into a few
   PLCA cycles.

.. _ug:sec:10baset1s:next:

Where to Go Next
----------------

10BASE-T1S brings collision-free 10 Mbit/s Ethernet to edge sensors and
actuators over a single twisted pair. To connect zonal gateways to a central
vehicle computer at **100 Mbit/s to 10 Gbit/s** with sub-microsecond clock
synchronization (gPTP), time-aware gate shaping (IEEE 802.1Qbv), and seamless
frame redundancy (FRER), continue to :doc:`ch-tsn` (**Time-Sensitive
Networking**), and then step up to service-oriented IP middleware in
:doc:`ch-someip` (**SOME/IP**).
