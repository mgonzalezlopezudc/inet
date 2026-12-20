.. _dg:cha:maritime:

Extending maritime models
=========================

Begin with one event whose meaning your change must preserve. If an
application submits a report, the station still has to find a transmission
opportunity. If a relay hears a packet, it still has to decide whether to
forward. If a gateway hands a record to a service, the destination may never
receive it. Each of these boundaries has a different owner in INET.

.. figure:: maritime/owners.svg
   :width: 100%
   :alt: The application passes a request to the MAC. The radio sends a frame to a peer. A local callback and a peer delivery are separate events.

   In a broadcast service, the sender can complete its local operation
   before any receiver has decoded the frame. An acknowledged service
   adds feedback. Keep the receiver's application event in both traces.

.. toctree::
   :maxdepth: 1

   ch-maritime-radio
   ch-maritime-underwater
   ch-maritime-visualization
   ch-maritime-delivery

Locate the change
-----------------

Paths below are relative to ``src/inet``. Start with the NED compound module
to find the connected instances. Follow the gates or signals into the
corresponding implementation. A parameter on an example network may simply
choose which submodules exist.

.. list-table::
   :header-rows: 1
   :widths: 28 37 35

   * - Change
     - Start here
     - Preserve this boundary
   * - Position report contents
     - ``applications/ais/AisReporting.cc``
     - MAC scheduling and slot allocation
   * - VHF equipment sharing
     - ``linklayer/vdes/VdesTransmissionCoordinator.cc``
     - Local equipment admission versus remote reception
   * - Acoustic channel data
     - ``physicallayer/wireless/acousticimport``
     - One departure snapshot for delay and gain
   * - Position estimates
     - ``applications/ranging/exchange``
     - Measurement validity versus simulated mobility
   * - :ref:`Waypoint acceptance <dg:underwater:guidance>`
     - ``applications/ranging/exchange/UnderwaterWaypointController.cc``
     - Estimated arrival versus true position
   * - Anchor selection
     - ``applications/ranging/exchange/SyntheticRangingEndpoint.cc``
     - Predicted information gain versus eligibility to transmit
   * - :ref:`Dock reservation and charging <dg:underwater:docking>`
     - ``applications/underwatercooperation/CooperativePeerApps.cc``
     - Station occupancy versus vehicle power generation
   * - Fleet assignment and leader election
     - ``applications/underwatercooperation``
     - Complete cost rows versus a majority of votes
   * - Survey scene and acoustic wavefronts
     - ``visualizer/osg/scene/MaritimeOsgVisualizer.cc``
     - Event sampling versus display refresh
   * - Relay suppression
     - ``applications/underwaterrouting/UnderwaterForwarder.cc``
     - One identity across copies
   * - Record selection
     - ``applications/maritimevde/MarineMultiBearerGateway.cc``
     - Preview versus committed removal from the queue
   * - Bundle storage
     - ``applications/dtn/BundleStore.cc``
     - Local retention versus encoded lifetime

For the supported combinations and example directories see the :doc:`User's
Guide </users-guide/ch-maritime>`. For the mechanics of representing data,
read :doc:`ch-packets`, :doc:`ch-tags` and :doc:`ch-sockets`.

Verify the event at both ends
-----------------------------

Start from one deterministic configuration. Record the submitting module,
identity, simulation time and outcome. At the receiver record the same
logical identity and the time when the application can use it. Changing a
packet name or constructing a new UDP datagram should leave that correlation
intact. A request ID can repeat on another socket. A simulation message ID
can change at an application boundary.

Use the protocol suites in ``tests/protocol`` for focused checks. The project
features ``AisTests``, ``VdesTests`` and ``JanusTests`` cover their
corresponding test support. Check the dependencies of the selected fixture,
particularly optional packet error models and transports. After building the
matching release library, run a small selection from the INET root in the
OMNeT++ test environment.

.. code-block:: sh

   opp_run_protocol_tests --load ./inet.opp -p inet -m release --no-build \
       -w '^tests/protocol/(dtn|janus)$' \
       -f '(BundleTcpSession|JanusPerReception)\.test$'

Each selected test runs several scenarios. The JANUS fixture checks seven
reception cases. The TCPCL fixture checks 18 session cases. Two passing test
files therefore describe 25 scenarios, not 25 independent measurements of one
traffic condition. For new behavior, include a case where the event should
occur, one where it must be absent and one boundary case such as completion
exactly at expiry.
