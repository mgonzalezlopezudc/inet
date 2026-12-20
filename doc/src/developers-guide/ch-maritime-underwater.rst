Underwater radios, motion and forwarding
========================================

When a packet disappears underwater, first find the last event that actually
took place. Did a signal arrive? Did the receiver attempt it? Did the relay
have a usable estimate when it had to transmit? These events belong to
distinct modules. Extending one of them should leave useful evidence at the
other two.

Keep propagation and attenuation consistent
-------------------------------------------

Under ``physicallayer/wireless/acoustic`` the analytical model separates
propagation time, frequency-dependent loss and background noise. The
dimensional analog model can evaluate attenuation at the center frequency or
approximate it over the band. Its ``approximateAttenuation()`` hook receives
the path loss object and attenuation function. An imported channel can use
its own gain curve to integrate each cell.

In ``acousticimport``, ``AcousticChannelData`` reads the dataset and binds
endpoint IDs to radios. Trace a packet through
``ImportedAcousticPropagation``, ``ImportedAcousticPathLoss`` and
``ImportedAcousticMediumAnalogModel``. Use the same ordered pair and
departure snapshot for delay and gain. For a packet leaving just before a
snapshot change, a lookup made at arrival could combine two different channel
states.

When adding an importer, convert the external format offline. Verify the
manifest, coordinates, time bounds, direction and frequency support before
simulation. Compare a static direct path with its analytic delay. Use a
second case where the transmitter moves between snapshots. A reciprocal test
with identical gains can hide transposed endpoint IDs. Start with
``AcousticChannelBinding_1.test`` and ``AcousticMobileBinding_1.test`` in
``tests/module``.

The analytical noise module ``AcousticBackgroundNoise`` accepts shipping
activity and wind speed. Its spectrum covers 1 to 50 kHz. Keep absolute power
conventions consistent with ``AcousticReceiver``. In
``ImportedAcousticRadioMedium``, ``mobileReplay`` selects moving endpoints.
``MobileAcousticMobility`` obtains its trajectory from the validated endpoint
ID. The optional ``interpolateSnapshots`` setting applies only inside
qualified mobile intervals. Test a boundary and a gap in addition to an
interior point.

Commit a stochastic decision once
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

An observer might query a signal repeatedly while it is in flight. A random
draw in a query makes the outcome depend on who is watching. The paired
``AcousticPerMedium`` and ``AcousticPerReceiver`` prevent that dependency.

1. The medium authorizes the whole-signal decision for the receiving
   radio and transmission. Its public getters require an existing
   cached decision.
2. ``AcousticPerReceiver::commitDecision()`` checks possibility and
   attempt. A skipped signal leaves the attempt counter unchanged.
3. For an attempt, select minimum or mean linear SNIR using the profile.
   Look up the predicted packet error rate. At zero and one the
   outcome is deterministic. Intermediate values consume one draw
   from the receiver's local RNG 0.
4. ``computeReceptionResult()`` propagates the prediction into the
   result. A listener should inspect that result without resampling.

Run ``AcousticPerReceiver_1.test``, ``ImportedAcousticPer_1.test`` and
``tests/protocol/janus/JanusPerReception.test`` when changing this path.
Check draw count and the reservation consequence alongside delivery. A JANUS
message that is lost can change later access even after the interfering
signal has ended.

For a new profile begin at ``AcousticPerRadio``. Its
``AcousticPerTransmitter`` and receiver must agree on the service length and
timing before the error table is meaningful. For JANUS, ``JanusApplication``
feeds the MAC. The ordinary ``JanusTransmitter`` and ``JanusReceiver``
implement baseline framing and reception. ``JanusPerRadio`` pairs
``JanusPerTransmitter`` and ``JanusPerReceiver`` to keep the phased signal
and one whole-frame error decision together.

Respect the frame boundary
~~~~~~~~~~~~~~~~~~~~~~~~~~

A duration change in ``FixedAcousticModemTransmitter`` must agree with the
paired receiver, the medium duration bound and the energy consumer's active
interval. For the optical model, ``OpticalPathLoss::computeLinkGain()`` uses
transmitter and arrival geometry. Inspect the modeled axes when testing beam
and field-of-view limits. Exercise the aligned case, then rotate just the
receiver. ``OpticalGeometryComposition_1.test`` and
``OpticalUdpInterface_1.test`` check different layers of that path.

``FixedModemTimingTx`` filters the service unit before
``FixedAcousticModemRadio``. Its ``FixedAcousticModemReceiver`` and
transmitter do not add a generic PHY header. On optical links
``OpticalRadioMedium`` uses ``OpticalPropagation`` for transit time. A change
to beam geometry belongs in the gain calculation. A change to the power
decision belongs in ``OpticalReceiver``.

Extend channel access
---------------------

``linklayer/acoustic`` contains the slotted ALOHA and TDMA MACs. Both use
``AcousticSlotTiming``. A slot calculation has to handle an empty queue, a
packet arriving exactly on a boundary and a previous transmission using that
same boundary. Check the maximum PHY duration against the slot minus its
guard at initialization.

For request/grant access follow ``linklayer/acousticfama``. For the separate
contention band follow ``linklayer/acoustictlohi`` and
``physicallayer/wireless/acoustictone`` together. A tone changes access state
even when no data packet is decoded. Compare idle power with and without the
tone radio before attributing an energy difference to fewer data
transmissions.

Trace ``AcousticSlottedAlohaMac`` and ``AcousticTdmaMac`` with the same
packet readiness times to isolate slot selection. ``AcousticFamaMac`` needs
the identity of a DATA transmission to associate it with the reservation.
``AcousticFamaIdentityRadio`` can expose that identity separately from
whole-frame success. ``AcousticToneAccessMac`` instead uses the dedicated
``AcousticTonePort``. Its ``AcousticToneObserver`` observes a contention
round on a band separate from the data channel.

In ``JanusMac``, follow ``acquirePacket()`` into ``startOrdinaryAccess()``
and ``completeObservation()``. A pending single repeat has its own timer.
Check both a matching follow-up and a missing one. Emergency eligibility
depends on the FIFO head. Searching farther down the queue would change the
modeled service discipline.

Publish a position estimate
---------------------------

.. figure:: maritime/depth.svg
   :width: 100%
   :alt: Anchor exchanges feed a local estimator and depth adapter. A relay hold outlives the original fix and must be canceled.

   An illustrative hold starts under fix A. Fix B is available before
   the planned transmission, but it cannot extend A's validity. Test
   equality at the original deadline as well as a late timer.

The ranging components use a local producer and explicit module paths. In
``applications/ranging/exchange``, the sequential
``SyntheticRangingEndpoint`` advances on response or timeout and passes a
committed ``SyntheticRangeObservationGroup`` to
``RuntimeRangePositionEstimator::acceptObservationGroup()``. Keep the
initiator's reference IDs and coordinate frame consistent with the survey. An
unknown reference and an unavailable observation are different inputs.

The estimator validates the producer, solves the static geometry and
schedules reevaluation at expiry. The signal ``positionEstimateChanged``
tells the adapter to read ``getResult()``. In
``applications/ranging/runtime``, ``RuntimeDepthAdapter::synchronize()``
subtracts estimated height from the configured surface, converts to
millimeters and calls ``updateLiveDepth()``. An unusable result leads to
``withdrawLiveDepth()``. Keeping this in an adapter allows static depth and
prepared traces to use the same forwarder.

``UnderwaterForwarder`` keeps the chosen depth and estimate expiry with a
pending DBR transmission. ``scheduleNext()`` considers that expiry alongside
the holding timer. ``expire()`` removes an invalidated candidate even if
another fix is now available. A withdrawal also clears pending work. Check
``tests/protocol/ranging/SyntheticMultiAnchorExchange.test`` and
``tests/protocol/underwaterrouting/LiveDbrDepth.test``, then compare the
three runs in :doc:`/users-guide/ch-underwater`.

Use ``SyntheticRangeReplay`` for a prepared input without a live exchange.
For the live comparison, ``RuntimeRoutingRecorder`` records the estimate and
forwarding path. Align events on simulation time before attributing a missing
transmission to a failed range.

.. _dg:underwater:guidance:

Trace an estimate to a waypoint decision
----------------------------------------

Start with :ref:`the two waypoint runs <ug:underwater:guidance>`.
In ``InformationWaypoint``, one position update can change the next
movement command and the next acoustic exchange. To change one decision,
first identify which listener owns it. The files below are in
``src/inet/applications/ranging/exchange``.

1. **Sample.** In ``UnderwaterSensorFusion.cc``,
   :ned:`UnderwaterNavigationSensor` reads simulated motion and emits
   ``navigationSample`` every 0.25 s. It also receives ``observationGroup``
   from the ranging endpoint and emits a group with synthetic measurement
   errors. The filter subscribes to the sensor. Subscribing directly to the
   endpoint would bypass those errors.
2. **Update.** In the same file, ``UnderwaterPositionFusion::receiveSignal()``
   copies valid range values and timestamps into a pending list.
   ``processSample()`` assigns each usable range to the nearest retained
   sample and replays the filter from the earliest affected sample.
   A range older than the history or beyond ``maxRangeAge`` is discarded.
   The filter emits ``positionUncertainty`` and then ``positionEstimate``.
   The estimate is a local object. Copy any fields needed after the
   synchronous signal callback returns.
3. **Move.** In ``UnderwaterWaypointController.cc``, the controller checks
   frame, timestamp and finite values before scheduling estimate expiry.
   While uncertainty is too high it commands a hold, even inside the
   arrival radius. Otherwise it compares ``estimatedDistance`` plus
   ``arrivalMargin`` with ``arrivalTolerance``. On acceptance it emits
   ``completedWaypoint`` before advancing the index. The subsequent
   ``commandX/Y/Z`` components can already target the next waypoint.
   A zero command calls ``hold()``. A nonzero command calls ``moveBy()``.

For example, at 12.75 s in run 0, the estimated distance to waypoint 0 is
0.053 m and the margin is 0.989 m. Their sum fits within 1.10 m.
Uncertainty is 0.659 m, between the two thresholds, so the existing motion
state matters. Use ``navigationState`` to distinguish a hold from a missing
estimate. Check true arrival error separately with
``showcases/underwaterranging/check_waypoint_navigation.py``.

Change how the next anchor is chosen
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

In ``SyntheticRangingEndpoint.cc``, ``advanceAcquisition()`` selects a gap
after exchange completion. A switch to fast acquisition can advance a
pending timer. A switch to relaxed acquisition leaves an already scheduled
request in place. The controller's estimate expiry and the endpoint's
uncertainty expiry are independent timers.

With information selection or failure backoff enabled, ``startRequest()``
calls ``selectAnchor()`` before transmission. Skip anchors still in backoff.
If all are deferred, schedule the earliest retry and emit
``anchorBackoffWait``. With fresh scores, prioritize untried or overdue
anchors. For a gain-based choice require a snapshot newer than the
candidate's last successful response. Fall back to the first eligible
anchor in rotation when no score applies. Preserve the rotation order
for ties.

Test a policy change in ``showcases/underwaterranging/anchor-selection.ini``.
Compare ``RoundRobinSingleOutage`` with ``RoundRobinDeferredSingleOutage``.
Setting ``anchorFailureBackoff`` to 5 s reduces mean failed observations
from six to three, but position error increases from 0.615 to 0.658 m
root mean square. Inspect request times and anchor IDs before judging
the policy by its failure count. The adjacent ``check_anchor_selection.py``
reconstructs choices and checks for fewer failures on each seed.

.. _dg:underwater:docking:

Trace a lost docking confirmation
----------------------------------

In ``showcases/maritimecooperation/formation-docking.ini``, ``first.app[0]``
is the station and ``second.app[0]`` is the vehicle. Run the
:ref:`three docking controls <ug:underwater:cooperation>` and align
``dockMessageSent``, ``dockMessageReceived`` and ``dockState`` on each peer.
Inspect ``chargingPower`` on the vehicle. The relevant handlers are in
``src/inet/applications/underwatercooperation/CooperativePeerApps.cc``.

.. figure:: maritime/lost-confirmation.svg
   :width: 100%
   :alt: The station receives the arrival and sends confirmation. The vehicle never receives it and draws no charging power.

   In ``DockingLostConfirmation`` the acoustic noise burst covers the
   confirmation. The station and vehicle disagree about the state of
   the exchange until the 20.5 s lease deadline.

- **Reservation.** ``CooperativeDockApp::grant()`` records the request,
  enters ``RESERVED``, schedules the lease deadline and sends a grant.
  On a matching arrival within tolerance, the station enters
  ``OCCUPIED`` and sends confirmation (message type 4) at 6.653 s.
- **Permission.** In ``Docking`` the vehicle receives type 4 at 6.855 s.
  ``CooperativeDockingVehicleApp::receiveDockMessage()`` checks the token,
  deadline and waiting state. Charging and clearance must finish strictly
  before the deadline. The vehicle enters ``CHARGING`` and
  ``setCharging(true)`` emits ``powerGenerationChanged``. The station
  becomes available on receipt of the release at 13.559 s.
- **Loss.** In ``DockingLostConfirmation``, type 4 appears only on the
  sending side. The vehicle stays in ``AWAITING_CONFIRMATION`` until
  timeout. Expect no charging power transition. The station frees the
  berth on lease expiry.
- **Crash.** In ``DockingCrashCharging``, the vehicle crashes at 9 s.
  ``CooperativePeerApp::handleCrashOperation()`` dispatches to the vehicle's
  ``stopControl()``. Its ``haltManeuver()`` cancels the step timer and
  turns charging off. The recorded power falls from 3 W to zero while
  the station still waits for lease expiry.

Use ``check_formation_docking.py`` beside the INI to check both peers'
state sequences and the battery trace. For fleet decisions, follow
``CooperativeFleetTaskApp.cc`` for cost rows and
``CooperativeFleetFormationApp.cc`` for heartbeat and vote handling.
A missing row prevents local assignment. An election can succeed
without every member if a candidate has a strict majority.
See :doc:`ch-testing` for the navigation and cooperation campaign commands
and the inputs required by the checkers.

Respond to a sampling request
-----------------------------

``UnderwaterMissionMobility`` enters its dwell phase and emits
``sampleRequested`` with a local request ID. The example
``UnderwaterSampleCompletionTimer`` schedules a reply. A matching
``UnderwaterSampleCompletion`` at ``sampleCompletedIn`` during the dwell
selects the completed leg. The existing phase timer performs the transition.
A late reply cannot alter a departure already in progress.

Subscribe to ``underwaterMissionPhaseChanged`` for phase-based loads, as
``SurveyPropulsionEnergyConsumer`` does. Check the integral of each power
interval, including the final parked state. For a prepared three-dimensional
BonnMotion track, verify the very first position and velocity before
inspecting later mobility notifications. The initial Z coordinate determines
which links can exist at simulation time zero.
