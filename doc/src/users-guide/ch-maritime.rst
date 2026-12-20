.. _ug:cha:maritime:

Maritime networks
=================

Maritime and underwater networking spans environments that behave nothing like
terrestrial office Wi-Fi or fiber backbones. Above the sea surface, ships share
narrow VHF marine channels over tens of kilometers while coastal stations and
low-Earth-orbit (LEO) satellites come in and out of view. Beneath the surface,
radio waves attenuate within meters; acoustic modems take their place, but
sound travels through seawater at roughly :math:`1{,}500\text{ m/s}`—two
hundred thousand times slower than light—turning every transmission into a
seconds-long event where propagation delay rivals packet duration. Between
these two worlds sit surface buoys and gateways that bridge incompatible
physical layers and hold measurements in storage whenever the next link is
closed.

Because of these physics, designing a maritime simulation starts with deciding
**which event you actually want to observe**. A ship can transmit an AIS
position report on schedule without a coast station ever decoding it. A moored
buoy can receive a seabed temperature reading and hold it in memory for minutes
before a satellite pass or coastal contact opens. Measuring only radio-layer
reception in either study tells you very little about how fresh—or how stale—a
display looks to an operator ashore.

.. figure:: maritime/journeys.svg
   :width: 100%
   :alt: A vessel reports its position directly to shore. A sensor reaches a buoy through a relay and uses a separate surface service.

   Two archetypal journeys through the INET maritime models. Follow the upper
   path to study direct surface radio reporting (AIS and VDES). Follow the
   lower path to study a seabed measurement that crosses acoustic relays,
   buffer storage at a surface gateway, and a separate backhaul link to shore.

.. tip:: Key Mental Model — Decompose Every Maritime Delay into Three Clocks

   Whenever an observation arrives late ashore, split its end-to-end age into
   :math:`T_{\text{total}} = T_{\text{wait}} + T_{\text{tx}} + T_{\text{prop}}`:
   **waiting** (MAC slot, gateway FIFO, or DTN contact gap), **airtime**
   (frame duration at low acoustic/VHF bitrates), and **propagation**
   (:math:`d / 1{,}500\text{ m/s}` underwater). New to the stack? Start with the
   :docs:`Maritime Seabed-to-Shore Tutorial <tutorials/maritime/doc/index.html>`,
   browse the :docs:`Learning Map & Model Decision Matrix <tutorials/maritime/doc/learning-map.html>`,
   or test equations live in the
   :docs:`Interactive Maritime Physics Explorer <tutorials/maritime/doc/explorer.html>`.

How this part of the guide is organized
---------------------------------------

.. figure:: maritime/maritime-stack-layers.svg
   :width: 100%
   :align: center

   Four-layer INET Maritime protocol stack spanning physical channels and
   ocean-current mobility, acoustic/VDES/JANUS MACs, multi-hop routing and
   BPv7 DTN gateways, and 3D OpenSceneGraph visualization.

The maritime chapters follow the protocol stack and physical environment from
surface radio down to the seabed and back to shore:

.. toctree::
   :maxdepth: 1

   ch-ais
   ch-vdes
   ch-acoustic
   ch-underwater
   ch-janus
   ch-bundles
   ch-observations

* :doc:`ch-ais` covers the terrestrial Automatic Identification System (AIS):
  time-slotted VHF channel access (SOTDMA, RATDMA, ITDMA, and FATDMA),
  packet-level reception, vessel track extrapolation, NMEA 0183 export, and
  closed-loop co-simulation.
* :doc:`ch-vdes` introduces the VHF Data Exchange System (VDES), combining
  AIS, Application-Specific Messages (ASM), coastal terrestrial VDE
  (VDE-TER), and satellite VDE (VDE-SAT) on a shared maritime radio medium.
* :doc:`ch-acoustic` explains the physics and link budgets of underwater
  acoustic and optical links—geometric spreading, Thorp absorption, Wenz
  ambient noise, imported channel snapshots, BELLHOP ray tracing, and
  Beer–Lambert optical beams.
* :doc:`ch-underwater` moves up to 3D underwater mobility, propulsion energy,
  propagation-aware medium access (CSMA, Slotted ALOHA, TDMA, Slotted FAMA,
  and tone-based access), depth- and pipe-based forwarding (Flooding, DBR,
  VBF, HH-VBF), and sequential acoustic ranging for live 3D localization.
* :doc:`ch-janus` details NATO's standardized digital underwater acoustic
  signaling protocol (ANEP-87 JANUS), including its 1.1 s baseline frame,
  energy sensing, adaptive background estimation, and single-repeat
  reservations.
* :doc:`ch-bundles` introduces Delay-Tolerant Networking (DTN) using the
  Bundle Protocol (BPv7), store-carry-forward relays, contact-plan scheduled
  routing, TCPCLv4 convergence with mutual TLS, and end-to-end Bundle Protocol
  Security (BPSec).
* :doc:`ch-observations` brings the layers together in end-to-end marine
  observatory gateways: threshold and batched sensing, gateway queue pacing,
  adaptive multi-bearer link ranking, and Age of Information (AoI) tracking.

Run a first experiment
----------------------

Before diving into individual subsystems, run a minimal end-to-end maritime
gateway experiment to see how underwater acoustics and surface backhaul
interact. Enable the project feature ``MaritimeObservationGatewayExamples``
together with its dependencies and build INET. With the OMNeT++ and INET
environments loaded, run the following two configurations from the INET root.
(Throughout this guide, commands assume a release build; substitute
``--debug`` as the first argument if you built the debug library.)

.. code-block:: sh

   cd examples/maritimegateway
   inet --release -u Cmdenv -c AcousticToWired -r 0
   inet --release -u Cmdenv -c AcousticToRadio -r 0

In both configurations, a seabed sensor transmits a short observation upward to
a surface buoy positioned :math:`150\text{ m}` above it. At an underwater sound
speed of :math:`1{,}500\text{ m/s}`, the acoustic propagation delay alone is
:math:`\tau = 150 / 1{,}500 = 0.100\text{ s}` (100 ms). When the buoy receives
the acoustic frame, its gateway application terminates the underwater UDP
exchange and originates a brand-new surface transmission to shore. In
``AcousticToWired``, that surface hop uses an Ethernet link; in
``AcousticToRadio``, it uses a separate unit-disk wireless radio. Swapping the
surface backhaul leaves the underwater acoustic path completely untouched.

In run 0 of each 15 s simulation, the gateway accepts and submits exactly one
observation record, and the shore sink counts one unique observation carrying
11 useful bytes. In the reference runs, the record arrives ashore at
``2.384019 s`` over Ethernet and ``2.384893 s`` over radio—a difference of less
than a millisecond, because almost the entire latency budget is spent on the
slow acoustic hop shared by both configurations. Of course, a single packet on
an otherwise idle link only establishes a baseline; contention, queueing, and
closed contact windows dominate once traffic scales up.

When diagnosing gateway experiments, always check the gateway's ``accepted``,
``submitted``, and ``queueWait`` statistics before looking at unique
observations at the shore sink:

1. If the gateway accepted a record but never submitted it, inspect the surface
   service window, queue limits, and record expiry settings.
2. If submission succeeded yet the shore sink remains empty, check the
   destination IP address, UDP port, and routing path beyond the buoy.

To trace an observation by its persistent identity across multiple hops and
protocol translations, see :doc:`ch-observations`.

Find a starting configuration
-----------------------------

For a moving vehicle, first decide whose position matters. To control a
survey from uncertain onboard measurements, start with
:ref:`navigation and waypoint arrival <ug:underwater:guidance>`. To study
what vehicles can agree on after exchanging packets, start with
:ref:`cooperative missions <ug:underwater:cooperation>`. The
:docs:`maritime learning map <tutorials/maritime/doc/learning-map.html>`
compares the underlying channel and networking models.

The table below maps common maritime research questions to ready-to-run
configurations. Each row lists the OMNeT++ project feature to enable and the
working directory relative to the INET root. Inside that directory, launch
``inet --release -u Qtenv -c NAME -r 0`` to inspect a single run visually, or
switch to ``Cmdenv`` for batch result collection. Keep in mind that higher run
numbers (``-r 1``, ``-r 2``, …) may sweep a parameter rather than merely
changing the random seed—always check the configuration's iteration variables
before aggregating runs as independent repetitions.

.. list-table::
   :header-rows: 1
   :widths: 31 38 31

   * - Research question
     - Project feature
     - Directory and configuration
   * - Which coastal stations can hear a ship?
     - ``AisExamples``
     - ``examples/ais``, ``MixedFleet``
   * - Can a ship combine terrestrial and satellite VDE?
     - ``VdesExamples``
     - ``examples/vdes``, ``IntegratedVdes``
   * - Which :ref:`VDES radios <ug:sec:visualization:vdes-osg>` heard the frame?
     - ``MaritimeOsgVdesShowcase``
     - ``showcases/maritime-osg-vdes``, ``General``
   * - How much acoustic power reaches the hydrophone?
     - ``AcousticAnalyticalExamples``
     - ``showcases/acoustic``, ``AmbientNoise``
   * - How does an underwater :ref:`dive look in 3D <ug:sec:visualization:maritime-osg>`?
     - ``MaritimeOsgShowcase``
     - ``showcases/maritime-osg-underwater``, ``Dive``
   * - When can two seabed sensors safely transmit?
     - ``AcousticNetworkingShowcases``
     - ``showcases/acousticnetwork``, ``Csma``
   * - What future window does a JANUS receiver reserve?
     - ``JanusExamples``
     - ``examples/janus``, ``SingleRepeat``
   * - Does an underwater relay have a valid live depth?
     - ``RuntimeRoutingShowcase``
     - ``showcases/underwaterranging``, ``DbrLive``
   * - Will a future DTN contact open before expiry?
     - ``DtnCollectionShowcase``
     - ``showcases/dtncollection``, ``CollectionScheduledLate``
   * - Which surface bearer delivers the freshest reading?
     - ``AdaptiveObservationShowcase``
     - ``showcases/maritimegatewayvde/adaptive``, ``ShoreSat``

Choose the right clock: latency vs. Age of Information
------------------------------------------------------

One of the most important habits in maritime network analysis is keeping the
clocks straight. Even for a single packet crossing a single link, three
distinct intervals add up to total arrival time:

.. math::

   T_{\text{total}} = T_{\text{wait}} + T_{\text{tx}} + T_{\text{prop}}

where :math:`T_{\text{wait}}` is the queueing or channel-access wait before
the first bit leaves the transmitter, :math:`T_{\text{tx}} = L / R` is the
serialization time (airtime or water-time) for a frame of :math:`L` bits at
bit rate :math:`R`, and :math:`T_{\text{prop}} = d / c` is the physical
propagation delay over distance :math:`d` at wave speed :math:`c`.

When an observation is stored at a buoy or DTN relay, a fourth concept enters:
**Age of Information (AoI)**, defined at any instant :math:`t` as

.. math::

   \Delta(t) = t - t_{\text{gen}}^{\text{latest}}(t)

where :math:`t_{\text{gen}}^{\text{latest}}(t)` is the original creation
timestamp of the most recent observation received at shore by time :math:`t`.
Suppose a seabed sensor samples the water at :math:`t = 4\text{ s}`, the buoy
receives it at :math:`6\text{ s}`, and shore receives it at :math:`14\text{ s}`:

* Its **end-to-end delivery delay** is :math:`14 - 4 = 10\text{ s}`.
* At :math:`t = 19\text{ s}`, if no newer sample has arrived ashore, the
  reading on the operator's screen is :math:`19 - 4 = 15\text{ s}` old.
* If a retransmission delivers a **duplicate** of that same :math:`4\text{ s}`
  sample at :math:`17\text{ s}`, the duplicate does *not* make the displayed
  reading any younger—only a freshly generated observation resets the age
  sawtooth.

For worked simulation studies and plots, browse the :docs:`maritime showcases
<showcases/maritime/index.html>`. If you plan to extend INET with a new
maritime radio, MAC protocol, or gateway adapter in C++, start with the
:doc:`maritime developer guide </developers-guide/ch-maritime>`.
