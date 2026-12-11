# What the ITS-G5 model is made of

> **Kind:** design · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [protocol anatomy](protocol-anatomy.md), [IEEE 802.11 anatomy](ieee80211-anatomy.md)

On a simulated road, a car can announce where it is, and a roadside unit can warn vehicles about an event beyond its own radio range. `ItsStation` provides both paths. A Cooperative Awareness Message (CAM) carries awareness data such as a vehicle's position and motion. A Decentralized Environmental Notification Message (DENM) carries an event whose recipients are in a geographic area. Both use the Basic Transport Protocol (BTP) over GeoNetworking and ITS-G5 radio access. [Station composition](../../../src/inet/node/its/ItsStation.ned)

The model uses unsigned messages on one fixed 10 MHz channel per station. The simulation supplies the geographic coordinate system. For state ownership, timing and congestion feedback, see the [ITS-G5 model architecture](its-g5-model-architecture.md).

## Station composition

```mermaid
flowchart TB
    subgraph station[ItsStation]
        direction TB
        source[DenmEventSource on roadside units] -.->|trigger event| denm[DenmService]
        cam[CamService] -.->|sample motion| position[ItsPosition]
        denm -.->|query time| position
        gn[GeoNetworking] -.->|sample and convert| position
        cam <-->|CAM| btp[Btp]
        denm <-->|DENM| btp
        btp <-->|BTP datagrams| gn
        gn <-->|GeoNetworking packets| wlan[ItsG5Interface]
    end
    wlan <-->|Wireless signals| medium[Scalar IEEE 802.11 radio medium]
```

Solid arrows carry packets or wireless signals. Dotted arrows show local calls. The station's mobility module supplies the antenna's location and the position and velocity that `ItsPosition` converts into geographic coordinates, speed and heading. `ItsPosition` also supplies the common ITS time base. [Station composition](../../../src/inet/node/its/ItsStation.ned), [position model](../../../src/inet/networklayer/geonetworking/ItsPosition.cc)

| Part | Responsibility | Source |
| --- | --- | --- |
| `CamService`, `DenmService` | Generate and receive application messages. The codecs handle the modeled Release 2 containers as bytes using unaligned Packed Encoding Rules (UPER). | [CAM](../../../src/inet/applications/its/CamService.cc), [DENM](../../../src/inet/applications/its/DenmService.cc), [codecs](../../../src/inet/applications/its/ItsFacilitiesCodec.h) |
| `Btp` | Adds a four-byte BTP-A or BTP-B header. On receive, the destination port selects the service. CAM and DENM use BTP-B on ports 2001 and 2002, respectively. | [Transport](../../../src/inet/transportlayer/btp/Btp.cc), [headers](../../../src/inet/transportlayer/btp/BtpHeader.msg) |
| `GeoNetworking` | Uses beacons and single-hop broadcasts to learn neighbors. Sends one-hop packets and forwards packets toward a circular destination area. Chooses the MAC destination at each hop. | [Router](../../../src/inet/networklayer/geonetworking/GeoNetworking.cc), [forwarding](../../../src/inet/networklayer/geonetworking/GeoNetworkingForwarding.cc) |
| `ItsG5Interface` | Composes the IEEE 802.11 encapsulation, MAC and radio for the selected access profile. Its optional Decentralized Congestion Control (DCC) policy can defer new data exchanges. | [Interface](../../../src/inet/linklayer/ieee80211/ItsG5Interface.ned) |

## Access profiles

Both profiles operate outside the context of a basic service set (OCB). Two cars can exchange data directly on the same channel without scanning for an access point or associating. `Ieee80211MgmtOcb` sets the operating mode, and OCB data frames carry a wildcard BSSID. The MAC uses Enhanced Distributed Channel Access (EDCA), which gives traffic categories different contention settings. The interface disables Block Ack, aggregation and fragmentation. Unicast can still use an ordinary ACK and RTS/CTS protection. [Interface defaults](../../../src/inet/linklayer/ieee80211/ItsG5Interface.ned), [OCB management](../../../src/inet/linklayer/ieee80211/mgmt/Ieee80211MgmtOcb.cc), [EDCA defaults](../../../src/inet/linklayer/ieee80211/mac/channelaccess/Edcaf.cc), [OCB exchanges](../../../tests/protocol/wifi/itsg5/ocb-data-exchanges.md)

| Access profile | PHY mode set | Payload encapsulation |
| --- | --- | --- |
| **1** | `p`, legacy 10 MHz OFDM | `Ieee80211LlcLpd` adds LLC/SNAP. |
| **2** | `bd`, with native 10 MHz next-generation vehicular (NGV) and legacy 10 MHz OFDM modes | `ItsG5Llc` uses EtherType Protocol Discrimination (EPD) for native NGV and LLC/SNAP for backward-compatible `NON_NGV_10`. |

**Example with both profiles.** A profile 2 sender can reach a profile 1 receiver by transmitting GeoNetworking packets as `NON_NGV_10`. Setting `ItsStation.legacyGeoNetworking` enables that format for GeoNetworking on the profile 2 station, including on relay output. `ItsG5Llc` applies the fallback when the packet has no explicit `ItsG5TransmissionReq`. Otherwise, the request selects the format. With neither a request nor a matching legacy EtherType, the default is native NGV. A profile 2 receiver identifies the encapsulation from the PHY mode reported by the radio. [Mixed-profile showcase](../../../showcases/wireless/itsg5/doc/profiles.rst), [LLC selection](../../../src/inet/linklayer/ieee80211/itsg5/ItsG5Llc.cc), [packet format request](../../../src/inet/linklayer/ieee80211/itsg5/ItsG5TransmissionReq.msg), [MAC receive path](../../../src/inet/linklayer/ieee80211/mac/Ieee80211Mac.cc)

The profile 2 rate selector chooses the legacy PHY mode for `NON_NGV_10`, including for an RTS protecting legacy data. For NGV, the rate selector combines the chosen modulation and coding scheme with the requested midamble spacing, and the radio uses that mode to build and check the PHY header. A request can add up to three copies of a `NON_NGV_10` group data frame. `ItsG5Tx` sends the copies a short interframe space apart, and a profile 2 receiver uses frame identity and timing to suppress duplicate delivery. [Rate selection](../../../src/inet/linklayer/ieee80211/itsg5/ItsG5RateSelection.cc), [radio](../../../src/inet/physicallayer/wireless/ieee80211/packetlevel/Ieee80211Radio.cc), [transmit repetitions](../../../src/inet/linklayer/ieee80211/itsg5/ItsG5Tx.cc), [receive suppression](../../../src/inet/linklayer/ieee80211/itsg5/ItsG5Mac.cc)

### Profile 2 access classes

Profile 2 specializes the shared IEEE 802.11 classes at four points. `ItsG5Llc` selects encapsulation and identifies the received format, `ItsG5RateSelection` selects the transmit mode, `ItsG5Tx` sends repetitions, and `ItsG5Mac` suppresses received repetitions. The hollow triangles point to C++ base classes or interfaces. The `tx` submodule relationship comes from NED. [Interface composition](../../../src/inet/linklayer/ieee80211/ItsG5Interface.ned), [transmit submodule](../../../src/inet/linklayer/ieee80211/itsg5/ItsG5Mac.ned), [receive selector contract](../../../src/inet/linklayer/ieee80211/llc/IIeee80211LlcProtocolSelector.h)

```mermaid
classDiagram
    direction TB
    class IIeee80211LlcProtocolSelector {
        <<interface>>
        getProtocolForPacket(packet)
    }
    Ieee80211LlcLpd <|-- ItsG5Llc
    IIeee80211LlcProtocolSelector <|.. ItsG5Llc
    Ieee80211Mac ..> IIeee80211LlcProtocolSelector : queries on receive
    Ieee80211Mac <|-- ItsG5Mac
    ItsG5Mac *-- ItsG5Tx : tx submodule
    Tx <|-- ItsG5Tx
    QosRateSelection <|-- ItsG5RateSelection
```

## A car announces its position

`CamService` samples the car's motion, encodes the CAM and submits it to BTP. `GeoNetworking` sends it as a Single-Hop Broadcast (SHB). A receiving router learns the sender's position from the SHB, and BTP uses port 2001 to deliver the CAM to the receiving service. A newer position refreshes the neighbor record. On the sending side, the SHB announces the position itself, so the router reschedules its next beacon. [CAM service](../../../src/inet/applications/its/CamService.cc), [SHB path](../../../src/inet/networklayer/geonetworking/GeoNetworking.cc), [CAM checks](../../../tests/protocol/itsg5/cam-dissemination.md)

The profile 1 capture in the road showcase shows how the receiving stack finds each layer. The MAC starts with a broadcast destination. The LLC/SNAP EtherType names GeoNetworking, the GeoNetworking Common header names BTP-B, and the BTP-B destination port selects the CAM service. Native NGV puts the same GeoNetworking EtherType in its EPD header. The diagram shows the relevant fields in wire order and omits the MAC trailer. [Profile 1 capture](../../../showcases/wireless/itsg5/doc/profiles.rst), [GeoNetworking headers](../../../src/inet/networklayer/geonetworking/GeoNetworkingBasicHeader.msg), [BTP headers](../../../src/inet/transportlayer/btp/BtpHeader.msg)

```mermaid
flowchart LR
    mac[802.11 MAC header<br/>Broadcast destination] --> llc[LLC/SNAP header<br/>EtherType 0x8947]
    llc --> gn[GeoNetworking headers<br/>SHB, next header 2]
    gn --> btp[BTP-B header<br/>Port 2001]
    btp --> cam[CAM bytes]
```

## A warning reaches a circle beyond the roadside unit

In the end-to-end station fixture, four stations sit at 0, 60, 120 and 180 m along a road. The roadside unit at 0 m submits a DENM to BTP port 2002 and requests a GeoBroadcast (GBC) to a circle centered at 150 m with a radius of 37 m. The relay at 60 m is outside the circle. The vehicle at 120 m and the final receiver at 180 m are inside. [End-to-end station fixture](../../../tests/protocol/itsg5/ItsG5EndToEnd.test), [scenario and checks](../../../tests/protocol/itsg5/end-to-end-stations.md)

```mermaid
flowchart TB
    source[Roadside unit at 0 m] -->|Unicast| relay[Relay at 60 m]
    subgraph area[" "]
        direction TB
        first[Vehicle at 120 m<br/>Inside the circle] -->|Broadcast| second[Receiver at 180 m<br/>Inside the circle]
        first -->|Local delivery| denm[Vehicle's DenmService]
    end
    relay -->|Unicast| first
```

Outside the circle, the router chooses a known neighbor that is closer to its center. Inside the circle, a router can both deliver to its own BTP module and broadcast to reach other stations in the area. A packet with one hop remaining is eligible for local delivery only. Each relay sets the link destination for its next hop and preserves the original GeoNetworking source and GBC sequence number so receivers can identify duplicates across hops. [Forwarding implementation](../../../src/inet/networklayer/geonetworking/GeoNetworkingForwarding.cc), [GBC checks](../../../tests/protocol/itsg5/geonetworking-gbc.md)

Suppose the relay at 60 m receives the warning before learning of a suitable next hop. The packet's store-carry-forward flag tells it to buffer the packet when set and to fall back to broadcast when clear. The router rechecks buffered packets when a beacon or SHB arrives. It forwards with a reduced lifetime if a neighbor becomes available in time, or drops the packet when its lifetime runs out. [Forwarding and lifetime handling](../../../src/inet/networklayer/geonetworking/GeoNetworkingForwarding.cc), [buffering checks](../../../tests/protocol/itsg5/geonetworking-gbc.md)

## Where to observe the path

`camGenerated` and `denmSubmitted` mark submissions at the facilities layer. `camTransmitted` marks the first radio transmission start for a particular CAM, and `camReceived` and `denmReceived` mark messages that the receiving service accepts. A station's optional capture records outgoing IEEE 802.11 MAC frames on transmission completion. The GeoNetworking and BTP dissectors can follow the headers to the facilities payload bytes. [Station composition](../../../src/inet/node/its/ItsStation.ned), [GeoNetworking dissector](../../../src/inet/networklayer/geonetworking/GeoNetworkingProtocolDissector.cc), [BTP dissector](../../../src/inet/transportlayer/btp/BtpProtocolDissector.cc), [showcases](../../../showcases/wireless/itsg5/doc/index.rst)

The end-to-end station checks exercise both access profiles and the mixed legacy format over INET's simulated radio. A separate interoperability test uses Vanetza as a peer at the GeoNetworking boundary. For example, it feeds a Vanetza-produced CAM into the INET router and checks that the CAM service receives it on BTP-B port 2001 with the expected station ID and position. The regular protocol suite replays the checked-in bytes. The external test also sends INET's output bytes back to Vanetza. [End-to-end station checks](../../../tests/protocol/itsg5/end-to-end-stations.md), [Vanetza test architecture](its-g5-model-architecture.md#vanetza-interoperability)
