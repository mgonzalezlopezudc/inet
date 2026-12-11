# ITS-G5 model architecture

> **Kind:** design · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [ITS-G5 anatomy](its-g5-anatomy.md), [IEEE 802.11 model architecture](ieee80211-model-architecture.md), [architecture rules](../rule/architecture.md)

When a car generates a CAM, its facilities service decides what to say and when to submit it. The router decides where to send it, and the MAC decides when it can go on air. The radio can start that transmission after the car has already moved. Those decisions use different state, so the model keeps that state with the component that controls the decision. For the modules and packet journeys, see the [ITS-G5 anatomy](its-g5-anatomy.md).

## State and its owners

| State | Owner and lifetime |
| --- | --- |
| Access configuration and PHY state | The `ItsG5Interface` NED composition selects the profile. The mode catalog supplies immutable PHY definitions, and the radio owns its current channel and activity. |
| Position and ITS time | Mobility supplies scene position and velocity. `ItsPosition` converts these on demand and adds the configured ITS epoch offset to simulation time in milliseconds. |
| Learned locations and forwarding | `GeoNetworking` owns expiring location and neighbor records, packet-rate estimates and recent GeoBroadcast sequence numbers per originator. A direct announcement refreshes neighbor presence, and a newer position vector refreshes the location. The router owns buffered packets until it forwards, expires or evicts them. |
| Transport endpoints | `Btp` owns the port-to-gate mapping and the active socket IDs. Each facilities service owns its `BtpSocket` and receive callback. |
| CAM generation | `CamService` owns the generation timer and the record of motion encoded in the last CAM to start transmission. |
| DENM actions | `DenmService` owns originated and received actions and tracks repetitions, updates, cancellations and expiry. |
| Congestion and channel access | The measurement module owns channel observations. `GeoNetworking` owns peer reports and the global busy-ratio calculation. `ItsG5Dcc` owns airtime accounting and admission. `Hcf` and the EDCA functions own deferred frames, queues and contention. |

The router looks up neighbors by the MAC portion of their GeoNetworking address. The facilities service uses the station ID carried in a CAM or DENM. A DENM action ID pairs that station ID with an action sequence number. For example, two submissions that repeat the same roadside warning carry the same DENM action ID but receive distinct GeoBroadcast sequence numbers. The router can recognize a duplicate of either packet, and the destination service can recognize both packets as the same warning. [Station identity](../../../src/inet/node/its/ItsStation.ned), [GeoNetworking address and headers](../../../src/inet/networklayer/geonetworking/GeoNetworking.cc), [DENM action handling](../../../src/inet/applications/its/DenmService.cc)

## Packet and service boundaries

Within a station, packets carry local tags between NED gates. The facilities service requests a BTP port and a GeoNetworking delivery type. BTP writes the port into its header and selects the GeoNetworking next-header value. The router turns the delivery request into network headers and gives the MAC a destination and user priority through `MacAddressReq` and `UserPriorityReq`. A receiving station reconstructs its local indications from the transmitted headers. For example, traffic class 2 stays in the GeoNetworking Common header. Each router maps it to IEEE 802.11 user priority 3 when submitting to its own MAC. [BTP tags](../../../src/inet/transportlayer/contract/btp/BtpPortTag.msg), [GeoNetworking tags](../../../src/inet/networklayer/geonetworking/GeoNetworkingReq.msg), [traffic-class mapping](../../../src/inet/networklayer/geonetworking/GeoNetworking.cc), [queue and frame checks](../../../tests/protocol/itsg5/end-to-end-stations.md)

Facilities services use `BtpSocket` to bind a port by direct call to the BTP module at the far end of their output gate. Datagrams travel over the gates. On receive, BTP selects the gate by destination port and attaches the socket ID. The socket calls the service only for a matching indication on an open socket. Rebinding assigns a new ID, so a queued indication for the old binding cannot reach the new callback. [BTP socket](../../../src/inet/transportlayer/contract/btp/BtpSocket.cc), [transport module](../../../src/inet/transportlayer/btp/Btp.cc)

Position and time use direct queries. `GeoNetworking` samples `ItsPosition` to build a source position vector or to decide whether it can advance a packet toward its destination. The facilities services use the same time base to stamp messages and interpret expiry. The roadside event source calls `DenmService::trigger` with the event and destination area. `DenmService` also exposes update and cancellation calls. [Position queries](../../../src/inet/networklayer/geonetworking/ItsPosition.cc), [event source](../../../src/inet/applications/its/DenmEventSource.cc), [DENM service](../../../src/inet/applications/its/DenmService.cc)

### Facilities and BTP classes

Each filled diamond marks a socket member owned by a facilities service. The callback interface delivers a received packet to that service, and `IBtpSocketService` provides the operations for binding and closing its port. [Socket declaration](../../../src/inet/transportlayer/contract/btp/BtpSocket.h), [binding interface](../../../src/inet/transportlayer/contract/btp/IBtpSocketService.h), [CAM service](../../../src/inet/applications/its/CamService.h), [DENM service](../../../src/inet/applications/its/DenmService.h)

```mermaid
classDiagram
    direction TB
    class SocketCallback["BtpSocket::ICallback"] {
        <<interface>>
        socketDataArrived(socket, packet, indication)
    }
    class IBtpSocketService {
        <<interface>>
        bindSocket(inputGate, port, socketId)
        closeSocket(inputGate, socketId)
    }
    CamService *-- BtpSocket : socket
    DenmService *-- BtpSocket : socket
    SocketCallback <|.. CamService
    SocketCallback <|.. DenmService
    BtpSocket --> SocketCallback : calls on delivery
    BtpSocket ..> IBtpSocketService : binds and closes
    IBtpSocketService <|.. Btp
```

### Position and coordinate classes

`ItsPosition` queries mobility through `IMobility` and converts through `IGeographicCoordinateSystem`. For example, `GeoNetworking` uses `sample()` when writing the source position and `toScene()` when comparing distances to a destination area. [Position contract](../../../src/inet/networklayer/geonetworking/ItsPosition.h), [source position](../../../src/inet/networklayer/geonetworking/GeoNetworking.cc), [forwarding decisions](../../../src/inet/networklayer/geonetworking/GeoNetworkingForwarding.cc)

```mermaid
classDiagram
    direction TB
    class ItsPosition {
        sample() ItsPositionSample
        getTimestamp()
        toSimulationTime(timestamp)
        toScene(position)
    }
    class IMobility {
        <<interface>>
    }
    class IGeographicCoordinateSystem {
        <<interface>>
    }
    GeoNetworking --> ItsPosition : queries position
    ItsPosition --> IMobility : reads position and velocity
    ItsPosition --> IGeographicCoordinateSystem : converts coordinates
```

## Congestion measurement and admission

Channel busy ratio describes how much of a measurement window the channel was occupied. Airtime accounting measures how long this station itself transmitted. The DCC policy uses both to determine when the station can start another data exchange.

```mermaid
flowchart TB
    medium[Radio medium] -->|Signal arrivals for profile 1| meter[Profile-specific measurement]
    radio[Radio] -->|Radio state| meter
    meter -->|Local busy ratio| gn[GeoNetworking]
    neighbors[Neighbor routers] <-->|SHB congestion reports| gn
    meter -->|Local busy ratio| dcc[ItsG5Dcc]
    gn -->|Global busy ratio when configured| dcc
    radio -->|Completed transmissions| dcc
    dcc -.->|Admission changed signal| hcf[Hcf]
    hcf -->|Can this exchange start now?| dcc
```

`ItsG5LocalBusyRatio` (profile 1) counts time covered by same-channel 10 MHz IEEE 802.11 arrivals above −85 dBm. Overlapping arrivals count once. The scalar medium must deliver qualifying arrivals even during a local transmission, so its arrival filters must be disabled. `ItsG5RadioEnvironmentMeasurement` (profile 2) counts time spent transmitting or reporting a busy or receiving radio state, and reports whole-percent occupancy. Both publish `localChannelBusyRatio` in 100 ms windows and report an unavailable ratio when observation is suspended by sleep or off. [Profile 1 observer](../../../src/inet/linklayer/ieee80211/itsg5/ItsG5LocalBusyRatio.cc), [profile 2 observer](../../../src/inet/linklayer/ieee80211/itsg5/ItsG5RadioEnvironmentMeasurement.cc)

With network congestion reporting enabled, the router puts its local busy ratio, its estimate for one-hop neighbors and transmit power into outgoing single-hop broadcasts (SHBs). It stores incoming reports from direct SHBs that refresh the source position, and each report has its own expiry. Once a previous local sample is available, the router periodically publishes the maximum of that sample and the one- and two-hop estimates as `globalChannelBusyRatio`. `ItsG5Dcc` uses the global value when finite and otherwise uses the local measurement. [SHB receive path](../../../src/inet/networklayer/geonetworking/GeoNetworking.cc), [congestion reporting](../../../src/inet/networklayer/geonetworking/GeoNetworkingCongestion.cc), [DCC policy](../../../src/inet/linklayer/ieee80211/itsg5/ItsG5Dcc.cc)

`ItsStation.globalCongestionEnabled` configures the reporting path. `wlan.dccEnabled` controls whether the MAC uses the access policy. Both default to enabled. The local measurement module is present in either access profile. [Station wiring](../../../src/inet/node/its/ItsStation.ned), [interface configuration](../../../src/inet/linklayer/ieee80211/ItsG5Interface.ned)

When `Hcf` prepares a new data exchange, it passes the planned local transmissions to `IDataTransmissionAdmission`. The projection covers all data copies and any local RTS. Peer responses and interframe spaces determine the gaps between those transmissions. `ItsG5Dcc` checks the 4 ms limit for data airtime, the 30 ms airtime budget in a rolling one-second window, and the required off-time after data. `Hcf` drops a frame if its exchange can never meet the limits. When it can fit later, `Hcf` retains the frame and uses its timer and admission-change notifications to decide when to contend again. [Admission contract](../../../src/inet/linklayer/ieee80211/mac/contract/IDataTransmissionAdmission.h), [HCF implementation](../../../src/inet/linklayer/ieee80211/mac/coordinationfunction/Hcf.cc), [DCC policy](../../../src/inet/linklayer/ieee80211/itsg5/ItsG5Dcc.cc), [DCC limits](../../../src/inet/linklayer/ieee80211/itsg5/ItsG5Dcc.h)

`DataTransmissionExchange` is the proposal `Hcf` builds for the policy. Its interval offsets run from the first proposed PHY transmission. The DCC implementation evaluates that proposal through the same admission interface that `Hcf` uses for any configured policy. [Exchange and policy declarations](../../../src/inet/linklayer/ieee80211/mac/contract/IDataTransmissionAdmission.h), [HCF declaration](../../../src/inet/linklayer/ieee80211/mac/coordinationfunction/Hcf.h), [ITS-G5 policy declaration](../../../src/inet/linklayer/ieee80211/itsg5/ItsG5Dcc.h)

```mermaid
classDiagram
    direction LR
    class IDataTransmissionAdmission {
        <<interface>>
        isAvailable()
        canEverAdmit(exchange)
        getEarliestStart(exchange, now)
    }
    class DataTransmissionExchange {
        intervals
        dataAirtime
    }
    Hcf --> IDataTransmissionAdmission : queries
    Hcf ..> DataTransmissionExchange : builds
    IDataTransmissionAdmission ..> DataTransmissionExchange : takes as input
    IDataTransmissionAdmission <|.. ItsG5Dcc
```

**Example with a deferred data frame.** Suppose a station finishes transmitting data at 200 ms, the busy ratio stays below 62%, and there is room in its rolling budget. The policy's 25 ms minimum off-time makes the next exchange eligible at 225 ms. An EDCA grant at 210 ms is too early, so `Hcf` defers the frame and must gain channel access again before sending. If the station owes an ACK during that wait, it sends the ACK at the response time. The radio reports its completed airtime to `ItsG5Dcc`, which charges it to the rolling budget. [Local airtime checks](../../../tests/protocol/wifi/itsg5/local-dcc-airtime.md), [HCF admission checks](../../../tests/protocol/wifi/itsg5/hcf-data-admission.md)

## Facilities timing and feedback

**CAM generation and transmission.** Suppose a vehicle samples its motion and submits a CAM at 1.000 s, and the radio starts the transmission at 1.025 s. The interval until another generation is measured from 1.000 s. The reference for the next motion check changes at 1.025 s to the position, speed and heading carried by that CAM. The value comes from the earlier sample, even if the car has moved during the wait. `CamTransmissionTag` carries those values to the local radio notification, and repeated copies share a packet tree ID so the service counts the transmission start once. [CAM scheduling and feedback](../../../src/inet/applications/its/CamService.cc), [CAM transmission tag](../../../src/inet/applications/its/CamTransmissionTag.msg)

```mermaid
sequenceDiagram
    participant CAM as CamService
    participant Stack as BTP and GeoNetworking
    participant MAC as IEEE 802.11 MAC
    participant PHY as Radio
    Note over CAM: 1.000 s, sample motion and record generation
    CAM->>Stack: Submit CAM with motion tag
    Stack->>MAC: Submit single-hop broadcast
    Note over MAC: Wait for admission and channel access
    MAC->>PHY: Send frame
    PHY-->>CAM: 1.025 s, transmissionStarted for that CAM
    Note over CAM: Record transmitted motion for future checks
```

Vehicle CAM generation uses periodic motion checks and an interval deadline that can fall between checks. A motion trigger must satisfy the configured CAM minimum interval. The roadside service follows its configured periodic interval. The access policy applies to the submitted frame when the MAC tries to send it. [CAM scheduling](../../../src/inet/applications/its/CamService.cc), [MAC admission](../../../src/inet/linklayer/ieee80211/mac/coordinationfunction/Hcf.cc)

**DENM action validity.** The sender schedules repeated submissions within both the configured repetition window and the action's validity period. Each submission requests the remaining validity as the GeoNetworking packet lifetime. The router encodes that lifetime and reduces it when releasing a buffered packet. On submission to the access layer, the remaining lifetime limits how long the packet can wait in EDCA. The destination computes when its action record expires from the DENM detection time and validity. It discards expired messages in ITS time before scheduling any receiver timer. It checks detection and reference times when receiving an update, and retains an accepted cancellation until its expiry so a repeated active message cannot reopen the action. [DENM timing](../../../src/inet/applications/its/DenmService.cc), [GeoNetworking lifetime handling](../../../src/inet/networklayer/geonetworking/GeoNetworkingForwarding.cc), [EDCA deadline tracking](../../../src/inet/linklayer/ieee80211/mac/lifetime/EdcaTransmitLifetimeHandler.cc)

## Initialization and lifetime boundaries

- **During initialization**, the interface validates the profile and channel, and BTP validates a distinct port for each pair of service gates. The router installs its EtherType mapping at the local stage and reads the assigned MAC address at the network-layer stage. The services bind their sockets at the final stage, when the observers also begin their measurement if the radio is active. With DCC enabled, independently initiated data waits until the policy has a finite busy-ratio sample. [Interface initialization](../../../src/inet/linklayer/ieee80211/ItsG5Interface.cc), [BTP](../../../src/inet/transportlayer/btp/Btp.cc), [router](../../../src/inet/networklayer/geonetworking/GeoNetworking.cc), [admission readiness](../../../src/inet/linklayer/ieee80211/itsg5/ItsG5Dcc.h)
- **During operation**, the router handles `beaconEnabled` and `congestionEnabled` by updating its timers. Disabling congestion reporting also clears stored reports. The observers follow the radio mode, and the profile 2 MAC clears its short-lived receive repetition records on channel change, stop and crash. Facilities and router timers and state are cleaned up on destruction. [Router parameters](../../../src/inet/networklayer/geonetworking/GeoNetworking.ned), [congestion transitions](../../../src/inet/networklayer/geonetworking/GeoNetworkingCongestion.cc), [MAC repetition lifetime](../../../src/inet/linklayer/ieee80211/itsg5/ItsG5Mac.cc)

## Vanetza interoperability

`ItsStation` runs INET's GeoNetworking, BTP, facilities codecs, congestion control and IEEE 802.11 models. Vanetza serves as an independent test peer. The dedicated `run_interop.py` driver checks the pinned Vanetza revision, builds a standalone `inet_interop_peer` executable and exchanges binary files with the INET protocol test. The regular protocol suite reads the checked-in Vanetza fixtures directly. [Station composition](../../../src/inet/node/its/ItsStation.ned), [external driver](../../../tests/protocol/itsg5/vanetza/run_interop.py), [checked-in fixtures](../../../tests/protocol/itsg5/vanetza/fixtures/), [build and run instructions](../../../tests/protocol/itsg5/vanetza-interoperability.md)

The test connects `VanetzaBoundary` to `GeoNetworking.lowerLayerIn` and `lowerLayerOut`. This is where the station normally connects its access interface. The exchanged bytes start with the GeoNetworking Basic header and include the BTP header and payload. The test adapters supply link addresses separately. The test's `ItsG5Interface` supplies the configured station MAC address and transmit power. [INET test wiring and adapter](../../../tests/protocol/itsg5/VanetzaInteroperability.test), [Vanetza peer](../../../tests/protocol/itsg5/vanetza/interop_peer.cpp)

```mermaid
sequenceDiagram
    participant V as Vanetza peer
    participant F as Binary files
    participant B as VanetzaBoundary
    participant G as INET GeoNetworking
    V->>F: Write peer packets
    F-->>B: Read fixture bytes
    B->>G: Inject bytes with link addresses
    Note over G: BTP delivers to the receiving endpoint
    G->>B: Output newly originated packets
    B->>F: Write INET packets
    F-->>V: Read INET output
    Note over V: Check delivery and decoded fields
```

The exchange checks a BTP-A single-hop broadcast, a BTP-B CAM on port 2001 and a BTP-B DENM on port 2002 addressed to a circle. It checks endpoint delivery and fields such as the CAM station ID and position, the DENM action ID and circle radius, and the congestion word carried by a single-hop broadcast. These cases use shared unsigned GeoNetworking version 1 formats. INET's separate protocol fixtures exercise the relay rules, congestion calculation and radio behavior. [Interoperability cases](../../../tests/protocol/itsg5/vanetza-interoperability.md), [GeoBroadcast checks](../../../tests/protocol/itsg5/geonetworking-gbc.md), [network congestion checks](../../../tests/protocol/itsg5/geonetworking-dcc-net.md), [on-air station checks](../../../tests/protocol/itsg5/end-to-end-stations.md)

Vanetza also checks the facilities encoding. The reference-vector script uses `asn1tools` with pinned ETSI ASN.1 schemas to encode CAM and DENM messages. The peer decodes and re-encodes those bytes and supplies a vehicle CAM extension vector for INET to round-trip. INET's own UPER codec uses integer constraints generated directly from the pinned ETSI schemas by a script in the same test directory. [Reference vectors](../../../tests/protocol/itsg5/vanetza/reference_vectors.py), [Vanetza peer](../../../tests/protocol/itsg5/vanetza/interop_peer.cpp), [constraint generator](../../../tests/protocol/itsg5/vanetza/generate_facilities_constraints.py), [codec experiment](../../../tests/protocol/itsg5/vanetza/codec-experiment.md)
