.. _ug:cha:underwater:

Underwater motion, access and routing
=====================================

A vehicle moves above a seabed sensor. Should the sensor transmit
immediately, wait for a slot or pass the report to a relay? The decision
depends on three kinds of information. The mobility model supplies physical
positions, the medium determines which signals arrive, and the forwarding
algorithm uses whatever position estimates have been made available to it.

Put every depth in the same frame
---------------------------------

.. figure:: maritime/qtenv-underwatermobility.png
   :width: 65%
   :alt: Qtenv shows the survey vehicle, sensor and buoy over the bathymetric grid.

   ``Survey`` in ``showcases/underwatermobility``. The orange route is a
   projection of the prepared track. Select ``Vertical`` to see depth
   change while horizontal position stays fixed.

Enable ``UnderwaterMobilityExamples``. The survey uses a local Cartesian
frame with height increasing upward. With the surface at zero, a sensor at 30
m depth has Z = −30 m. A vehicle at Z = −10 m directly above it is still 20 m
away. At 1,500 m/s that separation adds 13.33 ms to an acoustic path.

In ``examples/underwatermobility`` the prepared three-dimensional tracks and
bathymetry constrain the route before replay. Check clearance along the legs
as well as at the waypoints. The static canvas overlay does not steer the
vehicle. Use ``Drift`` to inspect the prepared horizontal displacement and
``waypoint-mission.ini`` in the showcase to follow a planned dwell.

Let a sampling event change motion
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Enable ``UnderwaterMissionPropulsionShowcase``. From
``showcases/underwatermobility`` run the following pair.

.. code-block:: sh

   for c in Timeout EarlyCompletion; do
       inet --release -u Cmdenv -f livepropulsion.ini -c "$c" -r 0
   done

:ned:`UnderwaterMissionMobility` approaches the sample point, waits and
follows the leg selected by completion or timeout.
:ned:`SurveyPropulsionEnergyConsumer` accounts for propulsion separately from
radio energy. The two runs spend 15 s moving at 4 W and either three or two
seconds sampling at 1 W. Look for 63 J and 62 J respectively. The 1 J
difference is the cost of the extra second of dwell.

Choose an access method
-----------------------

For a single packet, first check :doc:`ch-acoustic`. Then put two sensors on
opposite sides of a buoy. Each is 150 m from the buoy but 300 m from the
other sensor. A sensor can hear a quiet channel for 200 ms after the other
starts transmitting. Carrier sensing cannot eliminate this interval.

.. list-table::
   :header-rows: 1

   * - Interface
     - Decision
     - What to check
   * - :ned:`AcousticInterface`
     - Send when ready
     - Overlap at the receiver
   * - :ned:`AcousticCsmaInterface`
     - Sense the local channel
     - Propagation between senders
   * - :ned:`AcousticSlottedAlohaInterface`
     - Attempt at a common slot boundary
     - ``epoch``, ``slotDuration``, ``probability``
   * - :ned:`AcousticTdmaInterface`
     - Use a designated slot in each frame
     - ``slotCount``, ``assignedSlot`` and guard time
   * - :ned:`AcousticFamaInterface`
     - Reserve time using a request and grant
     - Round trip, control airtime and listening energy
   * - :ned:`AcousticToneAccessInterface`
     - Contend using a separate tone band
     - Tone range, synchronization and the second radio's power

With ``AcousticNetworkingExamples`` enabled, run ``SlottedAloha`` and
``StaticTdma`` in ``examples/acousticnetwork``. For a matched two-source
experiment use ``schedule.ini`` in ``showcases/acousticnetwork``. A 2 s slot
with a 0.5 s guard allows at most 1.5 s for the entire transmission. Check
the maximum allowed frame against this bound, even if your application
usually sends short packets.

For Slotted FAMA enable ``AcousticReservationMac`` and
``AcousticReservationMacShowcases``. Compare ``Aloha`` and ``Fama`` in
``showcases/acousticfama``. For tone access add ``AcousticToneObservation``
and ``AcousticToneMac``. Use ``tonecomparison.ini`` with ``ToneShortRange``
and compare only with the two short-range controls in that file. Include both
radios in energy totals.

Choose who forwards
-------------------

Enable ``UnderwaterForwarding``. The forwarding overlay exchanges records
over UDP through the acoustic interface. Set a distinct ``originId`` for each
participant and configure the source's hop budget, age limit and payload. The
overlay's forwarding decision is separate from IPv4 route selection. In
``showcases/underwaterrouting`` compare the dense configurations against the
sparse and void topologies.

* :ned:`UnderwaterFlooding` forwards a first copy after jitter. Count
  relay transmissions as well as distinct deliveries.
* :ned:`UnderwaterDbr` uses depth-based routing (DBR). An observation
  sent at 200 m depth makes 100 m of upward progress at a 100 m relay.
  A candidate with less progress waits longer, allowing another copy
  to suppress its pending transmission.
* :ned:`UnderwaterVbf` uses a fixed source-to-target forwarding pipe.
  Compare ``VbfPipeEdgeEstimate`` and ``VbfOutsidePipeEstimate``.
  Moving the estimated position can exclude a relay whose physical
  radio still receives the packet.
* :ned:`UnderwaterHhVbf` constructs the pipe from the previous
  forwarder toward the target at each hop. Configure the local and
  target coordinates in meters. The radius and range parameters ending
  in ``Mm`` use millimeters.

Obtain a position from ranges
-----------------------------

Use ``SyntheticAcousticRanging`` to replay prepared observations in
``examples/syntheticacousticranging``. The supplied XML lets you inspect the
estimator inputs independently of packet timing. For live exchanges enable
``SyntheticAcousticRangingExchange``. An initiator visits the responders in
order. A timeout also consumes part of the freshness budget for the first
successful range.

Sequential acoustic ranging
----------------------------

Set ``acquisitionMode = "sequential"`` on the initiating
:ned:`SyntheticRangingEndpoint`. Each line in ``anchorList`` gives the
responder ID, a unique survey reference and its clock rate. For a requester with four anchors, use::

    *.requester.endpoint.initiator = true
    *.requester.endpoint.acquisitionMode = "sequential"
    *.requester.endpoint.anchorList = "2,a,1\n3,b,1\n4,c,1\n5,d,1"
    *.requester.endpoint.acquisitionStartTime = 100ms
    *.requester.endpoint.interAnchorInterval = 10ms

A response or timeout advances acquisition. Leave the default external
mode in place when another module triggers exchanges.

The :ned:`RuntimeRangePositionEstimator` needs at least four
noncoplanar survey references in the same frame. Give each reference its
Cartesian coordinates in meters::

    *.requester.estimator.anchorPositions = "a,0,0,0\nb,4,0,0\nc,0,4,0\nd,0,0,4"
    *.requester.estimator.maxObservationAge = 5.5s
    *.requester.estimator.maxRangeResidual = 0.1m

The estimator discards stale samples and rejects ill-conditioned geometry
and excessive residuals. A common error in surveyed positions can bias
a fit even when its residual is small.

Bind the two modules reciprocally within a node to feed the estimator
from committed exchanges::

    *.requester.endpoint.estimatorModule = "^.estimator"
    *.requester.estimator.producerModule = "^.endpoint"

The frame identifier and reference sets must agree. Stopping the requester
withdraws its observations. Restart requires fresh exchanges. The estimate
alone leaves node mobility unchanged. Forwarding uses it only through
the explicit adapter below.

Supply a relay with live depth
------------------------------

Enable ``RuntimeUnderwaterRanging`` and ``RuntimeRoutingShowcase``. From
``showcases/underwaterranging`` run ``DbrIdeal``, ``DbrReplayBias`` and
``DbrLive``. The first uses a configured reference depth. The second isolates
the effect of biased survey data. The third adds acquisition time and a
temporary outage. The ranging medium is separate from the data medium.

.. code-block:: ini

   *.relay.liveDepth = true
   *.relay.app[0].dbrEstimateFrame = "tank"
   *.relay.app[0].useLiveDepth = true
   *.relay.app[0].depthAdapterModule = "^.adapter"

Here ``liveDepth`` is a parameter of this example node. The last three
settings belong to its DBR forwarder. Follow the reciprocal paths in
:doc:`ch-routing`. A valid estimate is available for only part of the run. In
``DbrLive`` it disappears at 5.743 s and returns at 8.215 s. A valid physical
link throughout that gap cannot supply missing depth information.

The :docs:`underwater networking studies
<showcases/underwater/networking.html>` show how to isolate each cause of
loss. Continue with :doc:`ch-observations` to carry a surviving record to
shore.
