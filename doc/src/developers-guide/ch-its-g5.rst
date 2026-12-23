.. _dg:cha:its-g5:

ETSI ITS-G5 Architecture
========================

This chapter describes the C++ architecture of INET's ETSI ITS-G5 Release 2
implementation, spanning the IEEE 802.11p/802.11bd access layer, DCC admission
control, GeoNetworking, Basic Transport Protocol (BTP), and Facilities
services. For vehicular wireless theory (Doppler spread, 10 MHz OCB, NGV
midambles, ETSI EN 303 797 DCC duty-cycle fairness, and GeoBroadcast routing)
and user-level configuration, see :doc:`/users-guide/ch-its-g5` and
:doc:`/users-guide/ch-cooperative-driving`.

.. _dg:sec:itsg5:design-rationale:

Design Rationale: Polymorphic Access Profiles and Clean DCC Hooks
-----------------------------------------------------------------

Rather than duplicating INET's entire IEEE 802.11 MAC/PHY codebase to support
both Profile 1 (IEEE 802.11p) and Profile 2 (IEEE 802.11bd NGV), INET injects
ITS-G5 behavior through three narrow, composable C++ contracts:

- :cpp:`IDataTransmissionAdmission` (implemented by :cpp:`ItsG5Dcc`): Allows
  :cpp:`Hcf` to query ``isAvailable()``, ``canEverAdmit()``, and
  ``getEarliestStart()`` before starting EDCA channel access — cleanly
  decoupling ETSI EN 303 797 airtime/off-time congestion control from core
  802.11 contention logic.
- :cpp:`IIeee80211LlcProtocolSelector` (implemented by :cpp:`ItsG5Llc`): Lets a
  Profile 2 station dynamically switch per packet between native NGV **EPD**
  framing and backwards-compatible **LLC/SNAP** framing (``NON_NGV_10``)
  without altering upper layers.
- :cpp:`IDataTransmissionRepetition` (implemented by :cpp:`ItsG5Tx`): Injects
  0–3 SIFS-spaced group-frame repetitions in Profile 2 while :cpp:`ItsG5Mac`
  suppresses duplicates using :msg:`ItsG5RepetitionTag`.

.. _dg:sec:itsg5:overview:

Layered C++ Architecture
------------------------

The ITS-G5 stack spans ``src/inet/linklayer/ieee80211/itsg5/``,
``src/inet/linklayer/ieee80211/mgmt/``,
``src/inet/physicallayer/wireless/ieee80211/mode/``,
``src/inet/networklayer/geonetworking/``, ``src/inet/transportlayer/btp/``,
and ``src/inet/applications/its/``.

.. figure:: figures/dev_itsg5_architecture.png
   :align: center
   :width: 100%

   C++ layered architecture, protocol groups, BTP sockets, polymorphic
   802.11p/802.11bd contracts, and three-layer closed-loop DCC feedback inside
   :ned:`ItsStation`.

.. admonition:: Concrete C++ Walkthrough: Tracing One Multi-Hop DENM Through :ned:`ItsStation`

   1. :cpp:`DenmService` UPER-encodes a hazard event (Cause 99 / SubCause 1),
      prepends the 4-byte BTP-B header (port ``2002``) via
      :cpp:`BtpSocket::prepareDatagram()`, attaches :msg:`GeoNetworkingReq`
      (``geoBroadcast = true``, ``trafficClass = 0``), and sends down to
      :cpp:`Btp`.
   2. :cpp:`GeoNetworking` queries :cpp:`ItsPosition` for the current WGS84
      pose, prepends Basic + Common + GBC headers (44 B), checks whether the
      station is outside the target area (selecting the closest neighbor MAC
      from its ``LocationTable`` for greedy unicast), maps ``trafficClass = 0``
      to ``UserPriorityReq(7)`` (``AC_VO``), and sends down with EtherType
      ``0x8947``.
   3. Inside :ned:`ItsG5Interface`, :cpp:`ItsG5Llc` chooses EPD or LLC/SNAP
      framing, and :cpp:`Hcf` queries :cpp:`ItsG5Dcc::canEverAdmit()` and
      :cpp:`getEarliestStart()` before contending via EDCA ``AC_VO``.
   4. On Profile 2 (802.11bd), :cpp:`ItsG5Tx` emits 0–3 SIFS-spaced copies
      tagged with :msg:`ItsG5RepetitionTag`, while receiving :cpp:`ItsG5Mac`
      suppresses duplicates before delivering once upward to
      :cpp:`GeoNetworking` → :cpp:`Btp` → :cpp:`DenmService`.

.. _dg:sec:itsg5:access:

Access Layer Profiles and DCC Admission
---------------------------------------

Both profiles share :cpp:`Ieee80211MgmtOcb` (which sets
``mib->mode = Ieee80211Mib::OCB``) and EDCA QoS inside :cpp:`Hcf`.

- **Profile 1 (IEEE 802.11p)**: uses standard :cpp:`Ieee80211LlcLpd`,
  :cpp:`Ieee80211Mac`, :cpp:`QosRateSelection`, and
  :cpp:`ItsG5LocalBusyRatio` (which listens to ``signalArrivalStartedSignal``
  on the scalar medium and merges intervals above −85 dBm over 100 ms windows).
- **Profile 2 (IEEE 802.11bd NGV)**: introduces:

  - :cpp:`Ieee80211NgvMode` (:cpp:`Ieee80211NgvDataMode`,
    :cpp:`Ieee80211NgvHeaderMode`, :msg:`Ieee80211NgvPhyHeader`) under mode
    set ``"bd"``.
  - :cpp:`ItsG5Llc` (implementing :cpp:`IIeee80211LlcProtocolSelector`): selects
    :msg:`Ieee802EpdHeader` for native NGV frames and LLC/SNAP for
    ``NON_NGV_10`` frames (controlled by :msg:`ItsG5TransmissionReq` or
    :par:`legacyEtherType`).
  - :cpp:`ItsG5RateSelection`: chooses 10 MHz OFDM for ``NON_NGV_10`` and
    :cpp:`Ieee80211NgvMode` (MCS + midamble periodicity 4/8/16) for NGV.
  - :cpp:`ItsG5Tx` (implementing :cpp:`IDataTransmissionRepetition`) and
    :cpp:`ItsG5Mac`: transmit 0--3 SIFS-spaced group copies and suppress
    duplicate receptions using :msg:`ItsG5RepetitionTag`.
  - :cpp:`ItsG5RadioEnvironmentMeasurement`: samples 100 ms radio busy/TX
    states quantized to whole percentages.

**DCC admission (:cpp:`ItsG5Dcc`)**: implements
:cpp:`IDataTransmissionAdmission` (``isAvailable()``, ``canEverAdmit()``,
``getEarliestStart()``), which :cpp:`Hcf` queries before starting a channel
access exchange. :cpp:`ItsG5Dcc` subscribes to ``transmissionEndedSignal`` (to
enforce the 30 ms rolling 1 s airtime budget and 4 ms per-exchange limit),
``localChannelBusyRatio``, and optional ``globalChannelBusyRatio``, emitting
``dataTransmissionAdmissionChangedSignal`` and
``effectiveChannelBusyRatioSignal`` (consumed by :cpp:`CamService` when
congestion feedback is enabled).

.. _dg:sec:itsg5:geonet-btp:

GeoNetworking, Protocol Groups, and BTP Sockets
-----------------------------------------------

- **Protocol registration**: :cpp:`GeoNetworking::protocol`
  (``"geonetworking"``) registers in ``ProtocolGroup::getEthertypeProtocolGroup()``
  at ``0x8947``. Upper-layer next headers register in
  :fun:`GeoNetworking::getNextHeaderProtocolGroup()` (mapping
  ``GEO_NETWORKING_BTP_A``, ``GEO_NETWORKING_BTP_B``, and
  ``GEO_NETWORKING_IPV6``).
- **Headers and tags**: :msg:`GeoNetworkingBasicHeader` (4 B),
  :msg:`GeoNetworkingCommonHeader` (8 B), :msg:`GeoNetworkingBeaconHeader`
  (24 B), :msg:`GeoNetworkingShbHeader` (28 B), and
  :msg:`GeoNetworkingGbcHeader` (44 B), serialized by
  :cpp:`GeoNetworkingHeaderSerializer`. Requests and indications cross the
  network boundary via :msg:`GeoNetworkingReq` and :msg:`GeoNetworkingInd`.
- **Forwarding**: Outside a GBC target area, :cpp:`GeoNetworking` performs
  greedy unicast forwarding to the neighbor closest to the area center (with
  optional store-carry-forward buffering). Inside the area, it delivers locally
  to :cpp:`Btp` and broadcasts via simple forwarding with duplicate sequence
  filtering and per-source rate limiting.
- **BTP socket layer**: :cpp:`Btp` implements :cpp:`IBtpSocketService`
  (``bindSocket``, ``closeSocket``) and maps BTP-B ports to dissectable payload
  protocols via :fun:`BtpProtocol::getBtpBPortProtocolGroup()` (``2003`` →
  ``InfrastructureProtocol::mapem``, ``2004`` → ``InfrastructureProtocol::spatem``).
  Facilities modules own a :cpp:`BtpSocket` and implement
  :cpp:`BtpSocket::ICallback` (:fun:`socketDataArrived()`).

.. _dg:sec:itsg5:facilities:

Facilities Services and UPER Codecs
-----------------------------------

:cpp:`CamService`, :cpp:`DenmService`, :cpp:`MapemService`, and
:cpp:`SpatemService` encode and decode ASN.1 UPER payloads using
``CamCodec.cc``, ``DenmCodec.cc``, ``MapemCodec.cc``, ``SpatemCodec.cc``, and
``Uper.h`` alongside :cpp:`ItsFacilitiesPacketSerializer`. :cpp:`CamService`
and :cpp:`DenmService` attach :msg:`CamPacket` / :msg:`DenmPacket` chunks
directly, whereas :cpp:`MapemService` and :cpp:`SpatemService` transmit
:cpp:`BytesChunk` payloads reinterpreted by
:cpp:`InfrastructureProtocolDissector`.

.. _dg:sec:itsg5:extending:

Adding a Facilities Service or Extending GeoNetworking
------------------------------------------------------

To add a new ETSI Facilities service (for example, IVIM or CPM):

1. Create a :cpp:`SimpleModule` owning a :cpp:`BtpSocket` and implementing
   :cpp:`BtpSocket::ICallback`.
2. Bind the socket at ``INITSTAGE_LAST`` and attach :msg:`GeoNetworkingReq`
   when transmitting:

.. code-block:: c++

   void MyItsService::initialize(int stage)
   {
       if (stage == INITSTAGE_LAST) {
           socket.setOutputGate(gate("btpOut"));
           socket.setCallback(this);
           socket.bind(2005); // BTP-B port
       }
   }

   void MyItsService::sendShbMessage(const Ptr<const Chunk>& payload)
   {
       auto *packet = new Packet("MyItsMsg", payload);
       socket.prepareDatagram(packet, 2005, 0); // BTP-B
       auto gnReq = packet->addTag<GeoNetworkingReq>();
       gnReq->setNextHeader(GEO_NETWORKING_BTP_B);
       gnReq->setTrafficClass(2);
       gnReq->setLifetime(1.0);
       gnReq->setGeoBroadcast(false);
       socket.send(packet);
   }

3. Optionally define a :cpp:`FieldsChunk`, :cpp:`FieldsChunkSerializer`, and
   :cpp:`Protocol` registered in :fun:`BtpProtocol::getBtpBPortProtocolGroup()`.
4. Add the submodule, gate pair, and port entry to :par:`btp.localPorts` in
   :ned:`ItsStation` (or a custom station compound module).

To extend :cpp:`GeoNetworking` (for example, adding GeoUnicast or
Contention-Based Forwarding), add the new header type and chunk in
``src/inet/networklayer/geonetworking/``, update
:cpp:`GeoNetworkingHeaderSerializer`, dissector/printer, and extend
:fun:`processRequest()`, :fun:`processReceivedPacket()`, and
``GeoNetworkingForwarding.cc``.
