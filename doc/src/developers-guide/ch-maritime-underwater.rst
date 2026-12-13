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
