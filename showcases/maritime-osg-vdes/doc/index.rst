Three ships at North Light
==========================

Can a single maritime broadcast reach three stations simultaneously, and can
three radios physically overhear a frame addressed to just one ship? At sunset,
follow **Aurora**, **Meridian**, and **Vega** past the coastal lighthouse at
**North Light** as the fleet shares a VHF Data Exchange System (VDES) radio
medium across five filtered 3D views of the same two minutes of traffic.

Unlike underwater acoustics—where sound crawls at :math:`1500\text{ m/s}`—VHF
radio waves cross a coastal harbor at :math:`c \approx 3 \times 10^8\text{ m/s}`
in microseconds (:math:`\tau = d / c \sim 10^{-5}\text{ s}`). Instead of slow
expanding wavefronts, the visual story above the water is dominated by shared
spectrum access, TDMA scheduling, and multi-burst protocol exchanges.

.. figure:: media/roadstead.png
   :width: 100%
   :alt: At sunset three ships cross a coastal harbor. Cyan, gold and violet radio paths connect the ships and the lighthouse.

   **General** at 60.8 s in Qtenv. The cumulative HUD shows 13 AIS, one ASM,
   and 49 terrestrial VDE transmissions so far, while glowing arcs highlight
   the most recent radio receptions.

Entering the Harbor
-------------------

This showcase requires OMNeT++ with Qtenv, OpenSceneGraph (OSG), and an OpenGL
compatibility context supporting GLSL 1.20. From the INET root with the OMNeT++
environment active, build and launch the overview:

.. code-block:: shell

   source setenv
   opp_featuretool enable -r MaritimeOsgVdesShowcase
   make makefiles
   make -j4 MODE=release
   source setenv
   cd showcases/maritime-osg-vdes
   inet --release -u Qtenv -c General -r 0

Open the **3D scene** tab in the network inspector, press **Run**, and pause
near 61 s. Drag to orbit and scroll to zoom; widening the inspector window
gives the ships room to pass cleanly. Replace ``General`` after ``-c`` to
switch among the other camera and service views.

Reading the Lights
------------------

Each visual primitive maps to a specific physical-layer event rather than an
application-layer guarantee:

* A **ring** expands around a transmitter when its radio starts a frame,
  tracking the moving vessel. The transmission counter increments once per
  frame, regardless of how many stations receive it.
* A **directed arc** with a midpoint arrowhead appears when a receiver
  completes a frame, with a highlight gliding toward that station. For
  VDE-TER, data fragments arch higher and brighter than control frames
  (bulletins, grants, and acknowledgments), addressed unicast deliveries shine
  at full brightness while overheard unicast receptions are dimmed, and frames
  corrupted by bit errors are highlighted in coral-red.
* A **live packet ticker** above the lower-left service counters logs the most
  recent timestamped transmissions and addressed receptions (or ``[ERR]``
  events). Visual markers persist for four simulated seconds and stay anchored
  to moving ships; arc height, brightness, and animation speed are purely
  visual—they do not encode range, received power, or latency.

.. list-table::
   :header-rows: 1
   :widths: 23 32 45

   * - View
     - Radio activity
     - What to look for
   * - **Positions**
     - Cyan · AIS
     - Routine ship reports and shore transmissions
   * - **Broadcast**
     - Gold · ASM
     - One application-specific message from Vega
   * - **Duplex**
     - Violet · VDE-TER
     - Control traffic and two addressed transfers
   * - **Bridge**
     - All three services
     - A moving viewpoint centered on Aurora

**General** displays all three VDES services from a fixed harbor viewpoint. In
the single-service views, notice that the greyed-out counters still advance—the
filter hides visual arcs without silencing the underlying radios.

One Broadcast, Three Deliveries
-------------------------------

Run **Broadcast**. Vega's application requests to transmit ``PILOT ABOARD`` at
12 s, yet if you pause just before 60 s the ASM counter still reads zero.
Submitting a message to the link layer delegates transmission timing to the MAC
scheduler; in this run, Vega's radio finally gains channel access at 60.480 s.
Advance to 61 s and count the gold arcs radiating outward.

.. figure:: media/broadcast.png
   :width: 100%
   :alt: A gold ring surrounds Vega. Three gold arcs lead to Aurora, Meridian and North Light.

   The gold counter reads one while three arcs connect Vega to Aurora,
   Meridian, and North Light. Each receiving ASM application delivers Message 2
   at about 60.506 s—confirming that a single transmission yielded three
   distinct application deliveries.

Next, run **Positions** and pause near 72 s. Locate an active cyan ring around
Aurora or Meridian and compare the few currently visible paths against the
higher cumulative AIS count, which tallies earlier frames whose four-second
visual arcs have already faded.

.. figure:: media/ais.png
   :width: 100%
   :alt: Cyan AIS paths link the fleet to North Light and to neighboring ships.

   **Positions** at 71.8 s. Ships transmit Class A AIS position reports
   independently of ASM while the other two services remain active in the
   background.

Who Received the Berth Plan?
----------------------------

Switch to **Bridge** to ride along with Aurora's wake and watch the violet
VDE-TER traffic after 35 s. Aurora submits an 8,000-byte voyage report upload
to shore: North Light assembles the complete segment at 46.773 s, and Aurora
learns that its request succeeded at 47.893 s—two separate events on opposite
ends of the link.

.. figure:: media/aurora.png
   :width: 100%
   :alt: Close view of Aurora, its wake and the violet transmission ring, with North Light across the harbor.

   **Bridge** during Aurora's upload. A multi-kilobyte transfer requires
   multiple radio bursts, and accompanying signaling frames also increment the
   violet transmission counter.

Finally, open **Duplex** and run to 89 s. At 82 s, North Light submitted a
7,400-byte berth plan addressed specifically to Meridian (station 244001002).
The bright, high violet data arc and arrowhead connect North Light directly to
Meridian (logged in the lower-left ticker), while fainter violet arcs show
Aurora and Vega physically overhearing the same bursts without delivering the
berth plan to their application layers.

.. figure:: media/downlink.png
   :width: 100%
   :alt: Violet arcs reach several vessels during an addressed transfer from shore.

   North Light transmits as station ID 244000001. Check the receive log of
   ``ship[1].terApp`` at 89.813 s for that ID; the shore application records
   transfer completion later at 91.093 s.

Checking the Evidence
---------------------

From ``showcases/maritime-osg-vdes``, run the automated invariance check:

.. code-block:: shell

   python3 check.py

The script executes **Reference** without the 3D observer and then all five
views with Cmdenv's simulated GUI refresh active, confirming that transmission
starts, requests, local completions, and application deliveries match in exact
order and timestamp. For run 0 with seed set 1, expect 37 AIS, 1 ASM, and 93
VDE-TER transmissions, together with five application deliveries (the three ASM
copies plus the two VDE-TER segments); AIS reports are tallied separately by
each station's ``reporting`` module.

The lighthouse, ships, harbor buildings, turbines, and wakes are generated
procedurally and enlarged by a factor of 1.7 for readability, while radio
propagation always uses true station coordinates. This scene focuses on
terrestrial VDES services—for beyond-the-horizon links, see the
:doc:`satellite study <../../vdes/satellite/doc/index>`, and to experience a
much slower acoustic wavefront, visit the
:doc:`underwater survey <../../maritime-osg-underwater/doc/index>`.

For scene parameters, see :ref:`the VDES scene settings
<ug:sec:visualization:vdes-osg>`. The :doc:`developer walkthrough
</developers-guide/ch-maritime-visualization>` traces a frame all the way from
the radio signal to the OpenSceneGraph scene graph.
