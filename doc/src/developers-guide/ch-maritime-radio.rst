AIS and VDES applications
=========================

Adding an application that sends binary data should not require a new slot
scheduler. Start with ``applications/ais/AisBinaryBroadcastApp.cc`` and
follow one Message 8 to a receiving vessel. The example uses an application
socket, a typed service request and the station's existing MAC.

Follow a position report first
------------------------------

Open ``node/ais/AisVessel.ned`` and locate the mobility, reporting, MAC and
radio port submodules. ``AisReporting::getMotion()`` reads navigation state.
``makeReport()`` constructs an AIS message using the report type and
communication state supplied by the MAC. The station can use a separate
antenna mobility provider for propagation. Substituting antenna motion for
navigation motion would silently change the reported position.

``AisMac`` plans reports and maintains a local ``AisSlotMap``. The receiving
station has its own map populated from what it can hear. A new scheduling
policy should be exercised with two transmitters that have different views of
the same receiving station. A shared, omniscient slot table would remove
precisely the collisions the harbor examples measure.

In ``linklayer/ais``, ``AisMessage.msg`` defines typed chunks.
``AisMessageSerializer`` encodes the logical payload. ``AisFrameCodec``
handles framing, including stuffing and the frame check. Test a new field
first at the logical bit boundary, then with the radio framing enabled. Two
payloads of the same byte length can need different numbers of transmitted
bits. A reservation must cover the emitted frame.

Inspect a chain in Qtenv
~~~~~~~~~~~~~~~~~~~~~~~~

Expand ``AisRadioPort``. The transmitting radio uses ``AisTransmitter``. The
two listening chains normally use ``AisTunableRadio`` with ``AisReceiver``.
Follow the center frequency of the chain that actually decoded the frame.
Retuning the other chain later should have no effect on a stored reception.
``AisSocket::processMessage()`` obtains the frequency from the received
packet's ``SignalBandInd`` tag.

The radio medium operates on scalar signals. When inspecting a
``WirelessSignal``, the listening and arrival objects can be exposed through
interface pointers. Preserve the descriptor conversions in
``BandListening.msg`` and ``Arrival.msg`` when changing those types. Open a
received burst in Qtenv and compare the encoded bit length with the decoded
AIS payload length.

Add a Message 8 producer
------------------------

Use the application's existing ``socketIn`` and ``socketOut`` gates. In the
local initialization stage set the socket output gate and callback. Call
``bind()`` from the start operation. The bind request is asynchronous.
Schedule application work only after ``socketBound(AIS_SUCCESS)``. Pass
non-timer messages for this socket to ``processMessage()``.

The following fragment runs inside a bound application's send event. The two
integers are the designated area code and function identifier used by the
example. The socket copies the bytes into an ``AisServiceRequest`` and
returns a request ID.

.. code-block:: cpp

   const std::string text = par("applicationData").stdstringValue();
   const std::vector<uint8_t> bytes(text.begin(), text.end());
   const auto id = socket.broadcast(0, 1, bytes);
   EV_INFO << "Submitted Message 8 request " << id << "\n";

``AisSocket::send(Packet *)`` rejects generic packets. Implement the typed
callbacks declared in ``linklayer/ais/AisSocket.h``. Their lifetimes matter.

* ``broadcastCompleted(id, result)`` completes the local request. A
  successful handoff says nothing about how many peers heard it.
* ``broadcastReceived(message, frequency)`` receives a borrowed reference.
  Copy fields needed after the callback. The socket owns the incoming
  message during ``processMessage()`` and deletes it on return.
* ``close()`` initiates an orderly close from the bound state. A completion
  can still arrive while closing. ``destroy()`` clears the local binding
  immediately. The example cancels its send timer and destroys the
  socket on stop or crash.

Use ``BinaryBroadcastFatdma`` in ``examples/ais`` to trace the 100-byte
payload. Check the 121 s submission, the 121.653333 s local result and the
receiver's later 121.749171 s decode. For regression coverage see
``M13716AisBinary8Payload.test``, ``M13716AisBinary8Lifecycle.test`` and
``M13716AisBinary8Restart.test`` in ``tests/protocol/ais``.

Observe a receiver without changing it
--------------------------------------

``AisReporting`` emits ``reportReceived`` before deleting the received
packet. A listener such as ``AisVesselTracker`` can update its own state
synchronously. Separate the last report time from the last usable position.
An unavailable position in a new report cannot refresh the old position's
validity. For an observer that needs a persistent record, copy the decoded
values while the signal is being delivered.

``AisNmeaRecorder`` converts selected station events to NMEA sentences.
``AisNmeaUdpApp`` exports them through the live UDP example. Preserve
sentence order and line endings when splitting a multipart report. In
``emulation/transportlayer/udp/ExtLowerUdp.cc`` the socket ID map owns socket
objects. The file-descriptor lookup and scheduler callback refer to them. On
close remove the callback before releasing the owning entry. Use the loss and
early-stop controls in ``examples/aisnmea/test_nmea_live.py`` to separate
radio loss from export shutdown.

For closed-loop motion, ``MaritimeCoSimulationCoordinator::receiveSignal()``
collects decoded reports. ``exchange()`` passes observations and state to the
controller at a barrier. ``ExternalSegmentMobility`` advances the accepted
segment between barriers. Preserve the ordering of reports at a boundary and
validate each endpoint before applying new motion. Compare a recorded run and
its replay with the same barrier interval.

Choose a VDES service
---------------------

``AsmSocket`` provides ordinary and scheduled broadcasts, addressed requests
and geographical delivery. ``VdeSocket`` has short and allocated data
operations. The example in ``applications/vdes/VdeTrafficApp.cc`` selects the
satellite service with ``setServiceProtocol(sat::vdeSatProtocol)`` before
binding. An allocated segment uses ``sendSegment()``. A short message uses
``sendShortData()`` with a delivery mode. Match ``sendCompleted()`` by
issuing socket and request ID.

A ship's station combines multiple schedules on one piece of equipment.
Follow ``VdesTransmissionCoordinator::canAccess()`` while evaluating a
candidate and ``admit()`` when committing to a transmission.
``canUseSharedSatelliteUplink()`` checks the shared-band constraint.
``impairsReception()`` answers a separate receive-side question. Polling a
candidate must not reserve it.

To change terrestrial rate feedback follow ``VdeTerLinkQuality::add()``
through ``recommendedLinkId()``, the receive session and the future
assignment. A recommendation alone does not switch the sender's active burst.
Compare the same application lengths with ``adaptiveMode`` on and off as
described in :doc:`/users-guide/ch-vdes`.

Map the station to its radio ports
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

In ``node/vdes/VdesVessel.ned`` select the service first. Enabling a radio
and adding a traffic application are separate choices. This lets a station
listen to control traffic even if it has no application data to offer.

.. list-table::
   :header-rows: 1

   * - Application
     - MAC and port
     - Decision to inspect
   * - ``AsmTrafficApp``
     - ``AsmMac`` and ``AsmRadioPort``
     - Does a decoded reservation exclude a candidate?
   * - ``VdeTrafficApp`` on the terrestrial service
     - ``VdeTerMac`` and ``VdeTerRadioPort``
     - Is the bulletin still valid at the intended transmission?
   * - ``VdeTrafficApp`` on the satellite service
     - ``VdeSatMac`` and ``VdeSatRadioPort``
     - Is the assigned uplink available on this vessel?

``VdesRadio`` pairs ``VdesTransmitter`` and ``VdesReceiver``. Inspect
``VdesCoSiteRadio`` for local equipment restrictions and ``VdesBandNoise``
for noise integrated over the listening band. Changing the bandwidth changes
the integrated background even with a fixed spectral density. On satellite
paths check the prescribed ``VdesSatelliteTrajectory`` and the visibility and
range calculation in ``VdeSatellitePathLoss`` before changing the decoder.

For a scheduling change start with ``M20922VdesTerSatelliteSharing.test`` in
``tests/protocol/vdes``. In the shared-channel showcase, record the satellite
downlink receipt, the skipped uplink opportunity and the eventual
acknowledgment independently. An unchanged receipt time can coexist with a
much later sender completion.
