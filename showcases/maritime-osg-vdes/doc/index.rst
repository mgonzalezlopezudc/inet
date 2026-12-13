Three ships at North Light
==========================

Can a single broadcast reach three stations? Can three radios hear
a frame meant for just one ship? At sunset, follow **Aurora**,
**Meridian** and **Vega** past the lighthouse at **North Light**.
The fleet shares a VHF Data Exchange System (VDES) radio medium.
Switch between five views of the same two minutes of traffic.

.. figure:: media/roadstead.png
   :width: 100%
   :alt: At sunset three ships cross a coastal harbor. Cyan, gold and violet radio paths connect the ships and the lighthouse.

   **General** at 60.8 s in Qtenv. The counter shows 13 AIS transmissions,
   one ASM transmission and 49 terrestrial VDE transmissions so far.
   The arcs show the most recent radio receptions.

Enter the harbor
----------------

Use an OMNeT++ build with Qtenv, OpenSceneGraph and an OpenGL
compatibility context supporting GLSL 1.20. From the INET root,
with the OMNeT++ environment active, run

.. code-block:: shell

   source setenv
   opp_featuretool enable -r MaritimeOsgVdesShowcase
   make makefiles
   make -j4 MODE=release
   source setenv
   cd showcases/maritime-osg-vdes
   inet --release -u Qtenv -c General -r 0

Select **3D scene** in the network inspector. Press **Run** and pause
near 61 s. Drag to orbit and use the wheel to zoom. Change the name
after ``-c`` to try the other views. A wide inspector gives the ships
room to pass each other.

Read the lights
---------------

* A **ring** marks a transmitter starting a frame. The counter advances
  once, however many receivers hear the frame.
* An **arc** appears when a radio finishes receiving a frame without a
  bit error. A highlight travels toward that receiver. The radio can
  overhear traffic addressed to another station.
* The artwork remains for four simulated seconds. Repeated frames
  refresh the same directed path. Height, brightness and animation
  speed carry no information about radio range, power or latency.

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

**General** shows all three services from a fixed viewpoint. In the
single-service views the grey counters keep advancing. The filter
changes the picture while the radios continue to operate.

One broadcast, three deliveries
-------------------------------

Run **Broadcast**. Vega's application asks to send ``PILOT ABOARD``
at 12 s. Pause just before 60 s. Why is the ASM counter still zero?
Submitting a request leaves channel access to the MAC. In this run
the transmitter starts at 60.480 s. Advance to 61 s and count the arcs.

.. figure:: media/broadcast.png
   :width: 100%
   :alt: A gold ring surrounds Vega. Three gold arcs lead to Aurora, Meridian and North Light.

   The gold counter reads one. Each of the other three ASM applications
   receives Message 2 at about 60.506 s. The three delivery records
   establish that the broadcast reached all three applications.

Now try **Positions** and pause near 72 s. Find a ring around Aurora
or Meridian. Compare the number of paths with the cumulative AIS
count. The count includes earlier frames whose paths have faded.

.. figure:: media/ais.png
   :width: 100%
   :alt: Cyan AIS paths link the fleet to North Light and to neighboring ships.

   **Positions** at 71.8 s. The ships use Class A AIS independently
   of the ASM application. The two other services remain active.

Who received the berth plan?
----------------------------

Select **Bridge**. Follow Aurora's wake and watch the violet traffic
after 35 s. Aurora requests an 8,000-byte voyage report upload.
North Light receives the complete segment at 46.773 s. Aurora learns
that its request succeeded at 47.893 s. These are separate events.

.. figure:: media/aurora.png
   :width: 100%
   :alt: Close view of Aurora, its wake and the violet transmission ring, with North Light across the harbor.

   **Bridge** during the upload. A large segment needs several
   transmissions. Control frames also contribute to the violet count.

In **Duplex**, run to 89 s. North Light submitted a 7,400-byte berth
plan at 82 s. Several radios can hear the exchange. Only Meridian,
station 244001002, receives the plan at its application.

.. figure:: media/downlink.png
   :width: 100%
   :alt: Violet arcs reach several vessels during an addressed transfer from shore.

   North Light uses station ID 244000001. Look for its ID in the
   receive log of ``ship[1].terApp`` at 89.813 s. The shore application
   records completion at 91.093 s.

Check the evidence
------------------

Run the supplied comparison from the showcase directory.

.. code-block:: shell

   python3 check.py

It runs **Reference** without the observer, then the five views with
Cmdenv's simulated GUI refresh enabled. It compares transmission starts,
requests, local outcomes and deliveries in order, including their times.
For run 0 with seed set 1, expect 37 AIS, one ASM and 93 VDE-TER
transmissions. The five application deliveries counted here are the
three ASM copies and two VDE segments. AIS reports are counted separately
by each station's ``reporting`` module.

The lighthouse, ships, harbor buildings, turbines and wakes are generated
locally. The artwork enlarges the models by a factor of 1.7. Propagation
uses the actual station positions. The scene covers terrestrial services.
For a link beyond the horizon see the :doc:`satellite study
<../../vdes/satellite/doc/index>`. To explore a much slower wavefront,
visit the :doc:`underwater survey <../../maritime-osg-underwater/doc/index>`.

For configuration see :ref:`the VDES scene settings
<ug:sec:visualization:vdes-osg>`. The :doc:`developer walkthrough
</developers-guide/ch-maritime-visualization>` follows a frame from
the radio signal to the scene.
