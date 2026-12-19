.. _ug:cha:underwater:

Underwater motion, access and routing
=====================================

Picture an autonomous survey vehicle gliding above a seabed sensor while a
surface buoy waits overhead. Should the sensor transmit immediately, wait for
an assigned time slot, reserve the channel with a handshake, or hand its
reading to an intermediate relay? In underwater acoustic networks, that
decision is governed by three separate layers of reality: the **mobility
model** determines true 3D physical coordinates, the **acoustic medium**
determines which signals survive propagation and interference, and the
**forwarding protocol** acts solely on whatever position or depth estimates
have been delivered to it.

Keep every depth in the same coordinate frame
---------------------------------------------

.. figure:: maritime/qtenv-underwatermobility.png
   :width: 65%
   :alt: Qtenv shows the survey vehicle, sensor and buoy over the bathymetric grid.

   The ``Survey`` scenario in ``showcases/underwatermobility``. The orange line
   projects the prepared 3D vehicle track onto the horizontal plane. Switch to
   the ``Vertical`` configuration to watch depth vary while horizontal position
   remains fixed.

Enable ``UnderwaterMobilityExamples`` to explore 3D underwater motion. The
survey scenarios use a local Cartesian coordinate frame in which **height
increases upward**: the sea surface sits at :math:`Z = 0\text{ m}`, so a
seabed sensor at 30 m depth has :math:`Z = -30\text{ m}`. Even when an AUV at
:math:`Z = -10\text{ m}` is directly overhead horizontally, the vertical
separation is still :math:`20\text{ m}`, which at :math:`1{,}500\text{ m/s}`
adds :math:`20 / 1{,}500 \approx 13.33\text{ ms}` of acoustic transit time.

In ``examples/underwatermobility``, prepared 3D tracks and bathymetric grids
constrain the route before replay. Always check bottom clearance along entire
track legs—not just at individual waypoints—and remember that the static canvas
overlay is purely visual and does not steer the vehicle. Run ``Drift`` to
inspect prepared current-induced horizontal displacement, and open
``waypoint-mission.ini`` in ``showcases/underwatermobility`` to follow a
planned station-keeping dwell.

Let a sampling event change vehicle motion and propulsion energy
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

To couple sensing events directly with AUV trajectory and battery draw, enable
``UnderwaterMissionPropulsionShowcase`` and run the following matched pair from
``showcases/underwatermobility``:

.. code-block:: sh

   for c in Timeout EarlyCompletion; do
       inet --release -u Cmdenv -f livepropulsion.ini -c "$c" -r 0
   done

Here :ned:`UnderwaterMissionMobility` guides the vehicle to the sampling site,
waits for either completion or timeout, and then follows the corresponding
departure leg. :ned:`SurveyPropulsionEnergyConsumer` meters mechanical
propulsion separately from radio electronics. Both runs spend 15 s cruising at
:math:`4\text{ W}` (:math:`60\text{ J}`), followed by either 3 s or 2 s of
sampling dwell at :math:`1\text{ W}`. Total propulsion energy therefore comes
out to **63 J** (``Timeout``) and **62 J** (``EarlyCompletion``)—the exact 1 J
difference isolates the cost of one extra second of station-keeping.

Why underwater MAC protocols differ from terrestrial Wi-Fi
----------------------------------------------------------

In terrestrial Wi-Fi, radio waves cross 300 m in a single microsecond—orders of
magnitude shorter than a packet—so carrier sensing tells every nearby station
almost instantaneously whether the channel is busy. Underwater, the ratio of
propagation delay to packet duration,

.. math::

   \beta = \frac{\tau_{\text{prop}}}{T_{\text{tx}}}

is no longer negligible. Place two seabed sensors 150 m on opposite sides of a
surface buoy (300 m apart). At :math:`1{,}500\text{ m/s}`, a packet takes
:math:`100\text{ ms}` to reach the buoy and **200 ms** to reach the peer
sensor. That means Sensor B can listen to a completely silent channel for a
full 200 ms *after* Sensor A has already begun transmitting—transmitting right
into the middle of A's frame at the buoy. Carrier sensing cannot eliminate a
blind window caused by waves still in flight.

.. figure:: maritime/underwater-mac-timeline.svg
   :width: 100%
   :alt: Space-time diagram comparing CSMA's 200 ms blind collision window with Slotted FAMA RTS/CTS reservation and Static TDMA slots with guard time.

   Three strategies for sharing a slow acoustic channel. Top: CSMA suffers
   hidden-in-time collisions during the 200 ms peer propagation window. Bottom
   left: Slotted FAMA aligns RTS/CTS handshakes to slots of at least
   :math:`\tau_{\max} + T_{\text{ctrl}}` so neighbors hear the CTS and defer.
   Bottom right: Static TDMA eliminates contention altogether by pairing each
   assigned slot with a guard interval :math:`T_{\text{guard}} \ge \tau_{\max}`.

Choose an underwater access method
----------------------------------

For single-packet link budgets, verify your timings with :doc:`ch-acoustic`
first. Once multiple nodes share a channel, select the INET acoustic MAC
interface that matches your traffic pattern and synchronization capabilities:

.. list-table::
   :header-rows: 1
   :widths: 30 32 38

   * - Interface
     - Channel-access decision
     - Key parameters & pitfalls to check
   * - :ned:`AcousticInterface`
     - Transmit immediately when ready (ALOHA)
     - Frame overlap at the receiver
   * - :ned:`AcousticCsmaInterface`
     - Sense local carrier before transmitting
     - Peer-to-peer propagation blind window
   * - :ned:`AcousticSlottedAlohaInterface`
     - Contend only at common slot boundaries
     - ``epoch``, ``slotDuration``, ``probability``
   * - :ned:`AcousticTdmaInterface`
     - Transmit in an assigned slot each frame
     - ``slotCount``, ``assignedSlot``, and guard time
   * - :ned:`AcousticFamaInterface`
     - Reserve floor via slotted RTS / CTS handshake
     - Round-trip delay, control airtime, listening energy
   * - :ned:`AcousticToneAccessInterface`
     - Contend on a separate narrowband tone channel
     - Tone range, synchronization, and dual-radio power

With ``AcousticNetworkingExamples`` enabled, run ``SlottedAloha`` and
``StaticTdma`` in ``examples/acousticnetwork``, or run ``schedule.ini`` in
``showcases/acousticnetwork`` for a matched two-source comparison. In Static
TDMA, every transmission must complete *plus* clear the propagation guard
before the next slot begins:

.. math::

   T_{\text{tx}} \le T_{\text{slot}} - T_{\text{guard}}

For example, a 2.0 s slot with a 0.5 s guard time permits at most **1.5 s** of
frame airtime. Always verify your maximum frame size against this bound even
when routine payloads are short.

.. figure:: maritime/qtenv-acousticnetwork.png
   :width: 72%
   :alt: Qtenv canvas of the acousticnetwork showcase showing two sensors, a surface buoy sink, and the acoustic radio medium.

   ``Csma`` in ``showcases/acousticnetwork`` opened in Qtenv. The two sensors
   contend for the same buoy over the shared :ned:`AcousticRadioMedium`.

To evaluate floor-reservation access (**Slotted FAMA**), enable
``AcousticReservationMac`` and ``AcousticReservationMacShowcases``, then
compare ``Aloha`` against ``Fama`` in ``showcases/acousticfama``. Notice the
classic acoustic tradeoff: RTS/CTS saves long data frames from collisions, but
each handshake consumes round-trip latency and control energy. For out-of-band
tone contention, also enable ``AcousticToneObservation`` and
``AcousticToneMac``, and run ``ToneShortRange`` in ``tonecomparison.ini``
alongside the two matched short-range controls in that file—remembering to
include *both* radios when totaling node energy.

Choose who forwards: Flooding, DBR, VBF, and HH-VBF
---------------------------------------------------

In multi-hop underwater sensor fields, maintaining proactive IP routing tables
over slow, high-loss acoustic links is often impractical. Instead, underwater
overlays make receiver-based forwarding decisions using local depth or 3D
coordinates. Enable ``UnderwaterForwarding`` to run these overlays over UDP
through the acoustic interface. Assign each participant a distinct ``originId``
and configure the source's hop budget, age limit, and payload; keep in mind
that overlay forwarding decisions operate independently of IPv4 routing tables.

.. figure:: maritime/underwater-routing-geometry.svg
   :width: 100%
   :alt: Three-panel geometric diagram of Depth-Based Routing (DBR), Vector-Based Forwarding (VBF / HH-VBF), and 4-anchor 3D acoustic multilateration.

   How underwater forwarding protocols avoid blind flooding and how a relay
   acquires live depth. Left: DBR assigns shorter holding times to shallower
   relays so the best upward candidate suppresses deeper neighbors. Center: VBF
   and HH-VBF restrict forwarding to nodes inside a virtual cylinder (pipe) of
   radius :math:`W`. Right: Four noncoplanar acoustic anchors solve for live
   3D coordinates and depth via sequential two-way ranging.

Compare the dense, sparse, and void topologies in
``showcases/underwaterrouting`` across four built-in forwarding modules:

* **:ned:`UnderwaterFlooding`:** Forwards the first copy of each unseen packet
  after a small random jitter. Simple and resilient, so always measure total
  relay transmissions alongside distinct deliveries to see its broadcast cost.
* **:ned:`UnderwaterDbr` (Depth-Based Routing):** Requires only a node's depth
  (no full 3D localization). Each receiving relay computes its upward depth
  progress :math:`\Delta d = d_{\text{prev}} - d_{\text{self}}`. For example,
  a packet sent from 200 m depth achieves :math:`\Delta d = 100\text{ m}` of
  upward progress at a 100 m relay. Shallower relays with larger
  :math:`\Delta d` schedule shorter holding timers; when the shallowest relay
  transmits first, deeper candidates overhear the copy and suppress their own
  pending transmissions.
* **:ned:`UnderwaterVbf` (Vector-Based Forwarding):** Constructs a single
  virtual routing cylinder ("pipe") directly from the source to the sink. Only
  relays inside the pipe radius participate. Compare ``VbfPipeEdgeEstimate``
  with ``VbfOutsidePipeEstimate`` to see how a small localization error can
  push a relay logically outside the pipe even while its physical radio hears
  every packet clearly.
* **:ned:`UnderwaterHhVbf` (Hop-by-Hop VBF):** Re-centers the virtual pipe
  from each *previous forwarder* toward the target at every hop, navigating
  around sparse voids that defeat a fixed source-to-sink pipe. Configure local
  and target positions in meters; note that radius and range parameters ending
  in ``Mm`` are specified in millimeters.

.. figure:: maritime/qtenv-underwaterrouting.png
   :width: 72%
   :alt: Qtenv canvas of the DbrDense multi-hop underwater routing showcase.

   ``DbrDense`` in ``showcases/underwaterrouting`` opened in Qtenv, showing the
   multi-hop seabed-to-surface relay geometry.

Obtain a live 3D position from sequential acoustic ranging
----------------------------------------------------------

Because GPS signals cannot penetrate seawater, underwater nodes determine
their coordinates through **acoustic multilateration**: measuring two-way
travel-time ranges :math:`r_i = \frac{1}{2}\,c\,\Delta t_{\text{RTT},i}` to at
least **four noncoplanar surveyed anchors** :math:`\mathbf{a}_i = (x_i, y_i,
z_i)` and solving the overdetermined system

.. math::

   \left\|\mathbf{p} - \mathbf{a}_i\right\|_2 = r_i, \qquad i = 1, \dots, N \ge 4

for the unknown 3D position :math:`\mathbf{p} = (x, y, z)`. Four noncoplanar
anchors are strictly required in 3D: three anchors leave a mirror ambiguity
across their plane, and four coplanar anchors leave vertical depth
ill-conditioned.

INET separates estimation from live packet timing so you can debug each piece:

* Enable ``SyntheticAcousticRanging`` to replay prepared range observations
  from XML in ``examples/syntheticacousticranging``, isolating estimator math
  and survey bias from radio timing.
* Enable ``SyntheticAcousticRangingExchange`` for live sequential exchanges:
  the initiator interrogates responders one by one. Remember that a missed
  reply (timeout) consumes part of the observation freshness budget before the
  next anchor is queried.

Sequential acoustic ranging
---------------------------

Set ``acquisitionMode = "sequential"`` on the initiating
:ned:`SyntheticRangingEndpoint`. Each line in ``anchorList`` specifies a
responder ID, a unique survey reference key, and its clock rate. For a
requester querying four anchors:

.. code-block:: ini

   *.requester.endpoint.initiator = true
   *.requester.endpoint.acquisitionMode = "sequential"
   *.requester.endpoint.anchorList = "2,a,1\n3,b,1\n4,c,1\n5,d,1"
   *.requester.endpoint.acquisitionStartTime = 100ms
   *.requester.endpoint.interAnchorInterval = 10ms

Each committed reply or timeout advances acquisition to the next anchor. (Leave
the default external mode active when an external coordinator triggers
exchanges.)

Next, configure :ned:`RuntimeRangePositionEstimator` with at least four
noncoplanar survey references in the same coordinate frame (coordinates in
meters):

.. code-block:: ini

   *.requester.estimator.anchorPositions = "a,0,0,0\nb,4,0,0\nc,0,4,0\nd,0,0,4"
   *.requester.estimator.maxObservationAge = 5.5s
   *.requester.estimator.maxRangeResidual = 0.1m

The estimator automatically discards stale range observations and rejects
ill-conditioned geometries or excessive fit residuals. Keep in mind a subtle
geodetic pitfall: if all surveyed anchor coordinates share a systematic offset,
the estimator can produce a *biased* position fix whose internal residual
nevertheless looks small.

Bind the endpoint and estimator reciprocally inside the node so committed
exchanges feed the solver:

.. code-block:: ini

   *.requester.endpoint.estimatorModule = "^.estimator"
   *.requester.estimator.producerModule = "^.endpoint"

Both modules must share the same frame identifier and reference set. Stopping
the requester withdraws its active observations, and restarting requires fresh
ranging exchanges. Computing a position estimate never alters the node's
physical mobility—forwarding protocols only see the estimate when wired through
an explicit adapter.

Supply a DBR relay with live depth
----------------------------------

To see localization directly drive routing behavior, enable
``RuntimeUnderwaterRanging`` and ``RuntimeRoutingShowcase`` and run
``DbrIdeal``, ``DbrReplayBias``, and ``DbrLive`` in
``showcases/underwaterranging``:

* ``DbrIdeal`` supplies an exact configured reference depth.
* ``DbrReplayBias`` injects biased survey data to isolate localization error.
* ``DbrLive`` adds real sequential acquisition latency and a temporary ranging
  outage on a dedicated ranging medium (kept separate from the data medium).

.. code-block:: ini

   *.relay.liveDepth = true
   *.relay.app[0].dbrEstimateFrame = "tank"
   *.relay.app[0].useLiveDepth = true
   *.relay.app[0].depthAdapterModule = "^.adapter"

Here ``liveDepth`` is a parameter of this showcase's relay node, while the
final three lines configure its DBR forwarder (see :doc:`ch-routing` for the
reciprocal path wiring). In ``DbrLive``, the relay's valid depth fix expires at
``5.743 s`` and does not recover until ``8.215 s``—demonstrating that even a
crystal-clear physical data link cannot forward DBR packets while the relay
lacks a fresh depth estimate.

Mobile AUV Ranging & Live 3D HH-VBF Forwarding
----------------------------------------------

For 3D vector routing (VBF and HH-VBF) on a **moving** AUV, sequential
multi-anchor acoustic ranging spans several seconds during which the vehicle
drifts meters between anchor replies. Enable ``timestampAtMidpoint = true`` on
``SyntheticRangingEndpoint`` together with ``motionCompensation = true`` and
``deadReckoningFusion = true`` on :ned:`RuntimeRangePositionEstimator`, then
wire the estimator to :ned:`UnderwaterForwarder` (``useLivePosition = true``)
through :ned:`RuntimePositionAdapter`.

.. figure:: maritime/mobile-ranging-hhvbf.svg
   :width: 100%
   :align: center

   Four non-coplanar ranging anchors feeding a moving 1.5 m/s relay AUV via
   midpoint timestamping, virtual-anchor motion compensation, and dead-reckoning
   fusion to drive live 3D HH-VBF forwarding inside a 12 m virtual pipe.

.. warning:: Common Pitfall — Static Trilateration on a Moving AUV

   Without motion compensation and dead-reckoning fusion, a 1.5 m/s AUV moves
   several meters during a 4-anchor sequential ranging round; static
   trilateration rejects the skewed ranges (``estimateUnavailable = 3``),
   dropping multi-hop HH-VBF delivery from **3 / 3** to **0 / 3**. Compare
   ``MobileLocalizedVbf`` against ``MobileUncompensatedVbf`` (and the 3-source
   ``ContentionTLohi`` vs. ``ContentionFama`` MAC study) in the
   :docs:`Maritime End-to-End Capstone Showcase <showcases/maritimecapstone/doc/index.html>`.

Explore the :docs:`underwater networking showcases
<showcases/underwater/networking.html>` to isolate each source of packet loss,
then continue to :doc:`ch-observations` to carry surviving readings across a
surface gateway to shore.
