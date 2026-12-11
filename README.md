# INET Framework for OMNEST/OMNeT++

[![Build: Linux](https://github.com/inet-framework/inet/actions/workflows/build-linux.yml/badge.svg)](https://github.com/inet-framework/inet/actions/workflows/build-linux.yml)
[![Build: macOS](https://github.com/inet-framework/inet/actions/workflows/build-macos.yml/badge.svg)](https://github.com/inet-framework/inet/actions/workflows/build-macos.yml)
[![Build: Windows](https://github.com/inet-framework/inet/actions/workflows/build-windows.yml/badge.svg)](https://github.com/inet-framework/inet/actions/workflows/build-windows.yml)

INET is an open-source communication network simulation framework for OMNEST/OMNeT++. It includes wired and wireless protocols, physical-layer models, and applications. Check that the selected models and assumptions are valid for your study. [INET website](https://inet.omnetpp.org) · [OMNeT++](https://omnetpp.org) · [License](LICENSE.md) · [Credits](CREDITS.md)

## Getting started

1. Follow the [installation instructions](INSTALL.md).
2. Run an [example](examples), work through a [tutorial](tutorials), or explore the [showcases](showcases/index.rst).
3. Define your topology in NED and configure runs in `omnetpp.ini`. You can build simulations from existing modules without writing C++.
4. To implement or extend a model, work under [`src/inet`](src/inet) and run `make makefiles` after adding source files. For external interfaces, enable the Emulation feature and regenerate the makefiles. [Emulation guide](doc/src/users-guide/ch-emulation.rst)

[Contributing](doc/project/guide/contribute-a-change.md) · [Recent changes](WHATSNEW) · [Development release notes](doc/whatsnew/README.md) · [Build and test workflows](https://github.com/inet-framework/inet/actions)

## INET and SUMO implementation

Eclipse SUMO determines where vehicles and pedestrians move, when they enter and leave, and how traffic signals change. OMNeT++ schedules the co-simulation, and INET models the packets, antennas, and wireless links of the road users equipped with network hosts. A car can pass a roadside receiver and lose radio contact as it moves away. A packet it receives can also cause its application to request a speed change from SUMO. [SUMO mobility in the INET user guide](doc/src/users-guide/ch-mobility.rst)

### Architecture

A SUMO configuration and its routes define the traffic scenario. `SumoScenarioManager` opens one session, advances it one native SUMO step at a time, and publishes a snapshot with the new traffic state. The default `traci` backend launches a headless SUMO child process and uses TraCI over loopback. The optional `embedded` backend runs SUMO in the INET process through `libsumo`. Both backends feed the same manager and allow one active SUMO session per OMNeT++ process. [Session interface](src/inet/mobility/sumo/SumoSession.h) · [Session lifecycle](doc/project/design/sumo-model-architecture.md#host-and-session-lifetimes)

```mermaid
flowchart TD
    SUMO["Eclipse SUMO<br/>Routes, road users, signals"] -->|Step observations| Manager["SumoScenarioManager"]
    Manager -->|Sampled poses| Mobility["Vehicle and pedestrian mobility"]
    Manager -->|"stepCompleted"| Nodes["SumoNodeManager"]
    Nodes -->|Creates and removes| Host["INET network hosts"]
    Mobility -->|Antenna pose| Host
    Host <-->|Packets through the radio medium| RSU["Roadside unit or another host"]
    Host -->|Application requests| Manager
    Manager -->|Queued traffic commands| SUMO
    Manager -->|Live snapshot| View["Qtenv overlays"]
    Map["SUMO road network XML"] -->|Geometry and signal link indices| View
```

The snapshot holds vehicle poses and lifecycle events. Configured observations add pedestrian poses and trip events, traffic-light states and timing, lane-area detector counts, and vehicle approach data. The optional node manager creates hosts for selected road users. A scenario can also bind a predefined host directly by SUMO ID. An unequipped car or pedestrian still affects SUMO traffic and can appear as a Qtenv marker. [Snapshot and observation fields](src/inet/mobility/sumo/SumoScenarioManager.h) · [Equipment parameters](src/inet/node/sumo/SumoNodeManager.ned)

#### Class diagram

The filled diamond shows session ownership. The mobility associations represent ID bindings. The node manager listens for step completion and manages the lifetimes of the hosts it creates. Radios read mobility through INET's usual interface. [Session and mobility classes](doc/project/design/sumo-anatomy.md#the-live-components) · [Node manager](src/inet/node/sumo/SumoNodeManager.h)

```mermaid
classDiagram
    direction TB
    class SumoSession {
        <<abstract>>
        +advance()
    }
    class SumoScenarioManager {
        +getSnapshot()
        +requestTrafficLightPhase()
    }
    class SumoMobility {
        +requestSpeed()
        +releaseSpeedControl()
        +requestRoute()
    }
    SumoSession <|-- SumoTraCISession
    SumoSession <|-- SumoEmbeddedSession
    SumoScenarioManager *-- "0..1" SumoSession : owns
    SumoScenarioManager -- SumoMobility : binds by vehicle ID
    SumoScenarioManager -- SumoPedestrianMobility : binds by person ID
    SumoNodeManager ..> SumoScenarioManager : listens for stepCompleted
    MobilityBase <|-- SumoMobility
    MobilityBase <|-- SumoPedestrianMobility
```

### What happens during one traffic step

With a 100 ms SUMO step, the manager updates traffic at 100 ms, 200 ms, and so on. The traffic event runs before an ordinary priority-zero event at the same timestamp. Between updates, the radio uses the last sampled pose. SUMO's Cartesian vehicle position is the center of the front bumper, and its heading is clockwise from north. INET uses that XY position at ground level and converts heading to yaw with `90° − heading`. [Clock, ordering and coordinates](doc/project/design/sumo-model-architecture.md#the-pose-a-packet-sees)

```mermaid
sequenceDiagram
    participant M as SumoScenarioManager
    participant S as SUMO session
    participant P as Bound mobility modules
    participant N as SumoNodeManager
    M->>S: Advance one native step and collect observations
    S-->>M: Traffic state for this step
    M->>M: Validate and publish the snapshot
    M->>P: Update bound poses and then notify listeners
    opt Dynamic hosts enabled
        M->>N: Deliver stepCompleted
        N->>M: Read the published snapshot
        N->>N: Remove and create hosts as needed
    end
    M->>S: Submit requests made before this step's timestamp
    Note over M: Ordinary events at this timestamp now run
```

In the basic showcase, the 100 ms sample places `lead` at `(20, 10, 0)` m and `follow` at `(10, 10, 0)` m. The broadcast at 150 ms uses those poses. If the send is scheduled at 200 ms, the traffic update runs first, so `lead` transmits from `(21.5, 10, 0)` m. Sampled movement can jump across a neighbor-cache boundary. When a registered radio has discontinuous mobility, the radio medium checks candidate radios directly using its configured filters. [Basic configuration](showcases/mobility/sumo/basic/omnetpp.ini) · [Sampled-position behavior](doc/project/design/sumo-model-architecture.md#the-pose-a-packet-sees)

### How road users become network hosts

| Setup | What happens in INET |
| --- | --- |
| Predefined vehicle host | `lead` and `follow` already exist in NED. Each `SumoMobility` binds to the matching ID and starts following it at the first sample. The host holds its last pose with zero motion when the vehicle arrives. [Basic network](showcases/mobility/sumo/basic/SumoVehicles.ned) |
| Dynamic vehicle host | At the first active sample for a selected car, the node manager creates a host in `vehicle[]` and initializes it at that pose. It removes the host at arrival. Optional ID and initial-type filters narrow eligibility. A seeded equipment rate determines which eligible cars get hosts, independent of entry order. [Node manager implementation](src/inet/node/sumo/SumoNodeManager.cc) |
| Dynamic pedestrian host | A usable on-foot sample can create a host in `pedestrian[]`. Standing at a red signal keeps the host alive. A gap in usable samples removes it, and a later usable sample can create a fresh host. In the beacon showcase, `walker` broadcasts at 1.135 s from the pose sampled at 1.1 s. The receiver on channel 1 gets the packet. The channel-6 control changes delivery while preserving the traffic trace. [Pedestrian beacon walkthrough](showcases/mobility/sumo/doc/index.rst#pedestrian-markers-and-beacons) |

### How packets can change traffic

In `SignalAdvisory`, the roadside unit broadcasts a UDP advisory at 135 ms. The packet carries the sampled signal state and next-switch time. The equipped car, `northCar`, matches the advisory to its upcoming movement. If it is fresh and the car can reach the junction within the remaining green interval at the advised speed, the application asks for 8.0 m/s for one second. The manager sends the request after publishing the 200 ms snapshot. The documented run first shows the slower speed at 300 ms, at 8.0 m/s versus 8.52 m/s in both controls. `SignalAdvisoryNoResponse` still receives the advisory. `SignalAdvisoryNoDelivery` uses a different Wi-Fi channel. [Signal advisory walkthrough](showcases/mobility/sumo/doc/index.rst#signal-advisory) · [Receiver implementation](src/inet/applications/sumo/SumoSignalAdvisoryReceiver.cc)

```mermaid
flowchart LR
    A["135 ms<br/>Roadside unit sends advisory"] --> B["Car receives it and queues a speed request"]
    B --> C["200 ms<br/>Manager publishes snapshot, then submits request"]
    C --> D["300 ms<br/>Next snapshot shows the slower car"]
```

Speed requests and releases, route replacements, and requests to switch a controller to a phase in its SUMO program all use the same queue. A request made exactly at 200 ms waits until after the 300 ms snapshot. Before applying a route change, the manager checks that the car is still on the route's first edge. Before applying a phase change, it checks that the controller still matches the expected program and phase. A detector-driven test requests entry into yellow and lets the configured program run yellow and all-red before opposing traffic gets green. [Traffic request implementation](src/inet/mobility/sumo/SumoScenarioManager.cc) · [Route and phase examples](doc/project/design/sumo-model-architecture.md#route-and-phase-requests)

### Examples and showcases

The live showcases use the `SumoShowcases` feature on Linux. For in-process SUMO, enable `SumoEmbedded` and select `backend = "embedded"` or use the roadside `Embedded` configuration. For live 3D, enable `SumoOsgShowcases` in a Qtenv build with OpenSceneGraph. With the live features enabled and INET built and on your path, run these from the INET root. [Build and backend instructions](doc/src/users-guide/ch-mobility.rst) · [Showcase guide](showcases/mobility/sumo/doc/index.rst)

```sh
(cd showcases/mobility/sumo/basic && inet -u Cmdenv -c General)
(cd showcases/mobility/sumo/roadside && inet -u Qtenv -c General)
(cd showcases/mobility/sumo/crossing && inet -u Qtenv -c PedestrianBeacon)
```

| Showcase | What to look for |
| --- | --- |
| [Road viewer](showcases/mobility/sumo/roads/omnetpp.ini) and [OSG road viewer](showcases/visualizer/osg/sumoroads/omnetpp.ini) | Open the road XML as a 2D canvas or flat 3D road surface. These viewers run without a live SUMO session or SUMO libraries. |
| [Basic](showcases/mobility/sumo/basic/omnetpp.ini) and [dynamic](showcases/mobility/sumo/dynamic/omnetpp.ini) | Compare two predefined Wi-Fi hosts with hosts created as cars enter. In `BackgroundTraffic`, a third car appears as a marker. |
| [Roadside telemetry](showcases/mobility/sumo/roadside/omnetpp.ini) | Follow the cars' UDP broadcasts as they enter and leave reception range. The documented 14 s run delivers 22 of 40 broadcasts with either backend. |
| [Building shadow](showcases/mobility/sumo/shadowing/omnetpp.ini) and [building conversion](showcases/wireless/sumobuildings/README.md) | Compare `General` and `BuildingShadow`. The latter loads a warehouse cuboid into INET's physical environment. Obstacle loss cuts the documented delivery count from 22 to 12 with the same traffic and send schedule. |
| [Hazard warning](showcases/mobility/sumo/hazardwarning/omnetpp.ini) | `follow` sends a UDP warning and `lead` requests a lower speed. Compare with `NoResponse` to see the effect of acting on the packet. |
| [Traffic lights](showcases/mobility/sumo/trafficlights/README.md) and [crossing](showcases/mobility/sumo/crossing/omnetpp.ini) | The signal renderer matches each movement's XML `linkIndex` to the corresponding character in the sampled signal state. At the crossing, use `PedestrianMarkers` to watch `walker`, `PedestrianBeacon` for the Wi-Fi example, or `SignalAdvisory` for feedback to SUMO. |
| [3D crossing](showcases/mobility/sumo/osg/crossing/omnetpp.ini) | Open `PedestrianMarkers3D` or `PedestrianBeacon3D` in Qtenv and switch between the canvas and 3D scene while paused. Both views use the same poses and signal states. |

The showcase guide records the run settings and comparisons. The test notes explain how to reproduce the standalone SUMO trace checks and the INET integration checks for timing, host lifetimes, traffic commands, and wireless delivery. [Showcase observations](showcases/mobility/sumo/doc/index.rst) · [SUMO integration checks](tests/misc/sumo/README.md)

### Measured showcase performance

The roadside receiver delivered 22 of 40 UDP broadcasts over 14 s with a clear path under either backend. Adding the warehouse reduced delivery to 12 of 40 with the same send schedule. The counts come from the two vehicle applications' `packetSent:count` scalars and the roadside application's `packetReceived:count` scalar. [Building-shadow setup](showcases/mobility/sumo/shadowing/omnetpp.ini) · [Roadside backend setup](showcases/mobility/sumo/roadside/omnetpp.ini)

![Bar chart showing 22 of 40 broadcasts delivered on the clear path with either backend and 12 of 40 with the warehouse](plan/pending/inet-sumo-figures/roadside-delivery.svg)

The advisory chart follows `northCar` from 0.1 to 1.6 s using the speeds in the manager's event-log samples. The response first appears in the 0.3 s sample. After the release at 1.2 s, the 1.3 s sample shows the car accelerating again. The two controls overlap throughout the plotted window. The lines hold each sampled value until the next SUMO step. [Signal advisory setup](showcases/mobility/sumo/crossing/omnetpp.ini)

![Step chart showing the advisory car at 8 metres per second from the 0.3 second sample until release takes effect, with both control traces overlapping above it](plan/pending/inet-sumo-figures/signal-advisory-speed.svg)

Each condition uses one Cmdenv debug run with run number and OMNeT++ seed set 0, SUMO seed 42, and equipment seed 42 where configured for the advisory. The figures describe these fixed runs. One run per condition gives no estimate of across-seed variability.

<details>
<summary>Reproduce the charts</summary>

Enable the live and embedded SUMO features, build the debug library, and use an OMNeT++ Python environment with Matplotlib and the native result-analysis API. Run from the INET root. The chart script reads the scalars and event logs from the named runs and writes the two SVGs. [Plot script](plan/pending/inet-sumo-figures/plot-showcase-results.py)

```sh
run_dir="$(mktemp -d)"
run_case() (
  cd "showcases/mobility/sumo/$1" &&
    inet --debug -u Cmdenv -c "$2" -r 0 --result-dir="$run_dir/$3" \
      --record-eventlog=true --eventlog-file="$run_dir/$3.elog" \
      --cmdenv-express-mode=false '--**.cmdenv-log-level=detail'
)
run_case shadowing General clear
run_case shadowing BuildingShadow shadow
run_case roadside Embedded embedded
run_case crossing SignalAdvisory response
run_case crossing SignalAdvisoryNoResponse no-response
run_case crossing SignalAdvisoryNoDelivery no-delivery
python3 plan/pending/inet-sumo-figures/plot-showcase-results.py \
  "$run_dir" plan/pending/inet-sumo-figures
```

</details>

### The crossing in Qtenv

Both captures show `PedestrianBeacon3D`, run 0, paused after the 5.0 s traffic step under TraCI in OMNeT++ Qtenv 6.4.0aipre2. The 2D canvas labels the pedestrian host and roadside unit and shows the vehicle lights and WALK/WAIT indications. The 3D view shows the same traffic snapshot from a different angle, with vehicle models, signal poles and the pedestrian on the sidewalk. The captures are cropped to the scene panes. [3D crossing configuration](showcases/mobility/sumo/osg/crossing/omnetpp.ini)

![Qtenv 2D crossing with two vehicle markers, the labelled pedestrian host and roadside unit, and WALK and WAIT signals](plan/pending/inet-sumo-figures/qtenv-crossing-2d.png)

![Qtenv 3D crossing at the same simulation time with two red cars, pedestrian and vehicle signal poles, and the pedestrian on the sidewalk](plan/pending/inet-sumo-figures/qtenv-crossing-3d.png)

With `SumoOsgShowcases` enabled, run `inet -u Qtenv -c PedestrianBeacon3D -r 0` from `showcases/mobility/sumo/osg/crossing`. Use **Run Until** with a stop time of 5.01 s to leave the 5.0 s snapshot on screen. Switch views using **Module** and **3D scene** in the network inspector toolbar. [Qtenv 3D walkthrough](showcases/mobility/sumo/doc/index.rst#viewing-the-crossing-in-3d)

## INET ITS-G5 implementation

[Standalone implementation summary](showcases/wireless/itsg5/doc/implementation-summary.md)

A car can announce where it is, a roadside unit can send a warning to cars beyond its own radio range, and an equipped car can learn the signal phase for its intended turn. INET models all three interactions over a shared 5.900 GHz, 10 MHz channel in the showcases. The synthetic road gives precise control over the radio topology. The SUMO road and intersection add sampled vehicle motion, station creation and removal, and live traffic-light state.

### Architecture

`ItsStation` composes mobility, position, facilities services, transport, routing and an ITS-G5 interface. The send path runs down the stack and the receive path runs back up. The diagram shows one station. [Station NED](src/inet/node/its/ItsStation.ned) · [Implementation anatomy](doc/project/design/its-g5-anatomy.md)

```mermaid
flowchart TB
    mobility["INET mobility or SUMO-backed mobility"]
    position["ItsPosition<br/>Geographic position, speed, heading and ITS time"]
    app["CAM and DENM<br/>Optional MAPEM and SPATEM"]
    btp["Btp<br/>BTP-B destination-port dispatch"]
    gn["GeoNetworking<br/>Neighbor table and geographic forwarding"]
    wlan["ItsG5Interface<br/>LLC, OCB QoS MAC and radio"]
    medium["Shared IEEE 802.11 radio medium"]
    mobility -.-> position
    mobility -.->|antenna position| wlan
    position -.-> app
    position -.-> gn
    app <-->|facilities payload| btp
    btp <-->|BTP datagram| gn
    gn <-->|GeoNetworking packet| wlan
    wlan <-->|wireless signal| medium
```

| Service | What travels over the radio | GeoNetworking delivery | BTP-B port |
|---|---|---|---:|
| Cooperative Awareness Message (CAM) | Station identity, position and motion | Single-Hop Broadcast (SHB) | 2001 |
| Decentralized Environmental Notification Message (DENM) | An event with an action ID and validity period | GeoBroadcast (GBC) | 2002 |
| MAP Extended Message (MAPEM) | Intersection geometry, lane connections and signal-group mapping | SHB | 2003 |
| Signal Phase and Timing Extended Message (SPATEM) | Signal-group phase and a timing bound | SHB | 2004 |

Facilities payloads use modeled Release 2 UPER encodings. BTP writes a four-byte header and demultiplexes by destination port. GeoNetworking writes the delivery type, chooses a MAC destination and maps the traffic class to Wi-Fi user priority. A receiving station reconstructs delivery indications from the transmitted headers. The modeled stack uses unsigned facilities messages. [Facilities sources](src/inet/applications/its/) · [BTP](src/inet/transportlayer/btp/Btp.cc) · [GeoNetworking](src/inet/networklayer/geonetworking/GeoNetworking.cc)

Both access profiles use outside-the-context-of-a-BSS (OCB) operation. Stations exchange frames directly on the channel without associating. EDCA handles contention. The profile defaults disable aggregation, fragmentation and Block Ack. Unicast can use ordinary ACK and RTS/CTS. [Access interface](src/inet/linklayer/ieee80211/ItsG5Interface.ned)

| Access profile | PHY and encapsulation | When to select it |
|---|---|---|
| **1** | Legacy 10 MHz OFDM, LLC/SNAP | A deployment of legacy ITS-G5 peers |
| **2** | IEEE 802.11bd at 10 MHz, with EPD for native NGV and LLC/SNAP for legacy `NON_NGV_10` | Native NGV between profile 2 peers, or legacy transmissions toward profile 1 peers |

Setting `legacyGeoNetworking = true` on a profile 2 station selects legacy GeoNetworking transmissions, including packets it relays. Profile 2 also models NGV midamble selection and optional SIFS-spaced copies of legacy group frames, with repetition suppression at a profile 2 receiver. [Profile settings and examples](showcases/wireless/itsg5/doc/profiles.rst) · [Profile 2 access classes](doc/project/design/its-g5-anatomy.md#profile-2-access-classes)

#### C++ classes and ownership

Each facilities service owns a `BtpSocket` and implements its receive callback. `Btp` owns the port bindings. `GeoNetworking` owns neighbor locations, recent GeoBroadcast identities and buffered packets. `ItsPosition` provides position and time on demand. `Hcf` owns channel access and consults a data-admission interface implemented by `ItsG5Dcc`. The NED station composition connects the packet path shown above. [State and interfaces](doc/project/design/its-g5-model-architecture.md) · [Admission implementation](src/inet/linklayer/ieee80211/itsg5/ItsG5Dcc.h)

```mermaid
classDiagram
    direction TB
    class SocketCallback["BtpSocket::ICallback"] {
        <<interface>>
    }
    class IBtpSocketService {
        <<interface>>
    }
    class IDataTransmissionAdmission {
        <<interface>>
    }
    CamService *-- BtpSocket : owns
    DenmService *-- BtpSocket : owns
    MapemService *-- BtpSocket : owns
    SpatemService *-- BtpSocket : owns
    SocketCallback <|.. CamService
    SocketCallback <|.. DenmService
    SocketCallback <|.. MapemService
    SocketCallback <|.. SpatemService
    BtpSocket --> SocketCallback : delivers
    BtpSocket ..> IBtpSocketService : binds and closes
    IBtpSocketService <|.. Btp
    GeoNetworking --> ItsPosition : samples and converts
    Hcf ..> IDataTransmissionAdmission : checks eligibility
    IDataTransmissionAdmission <|.. ItsG5Dcc
```

Congestion feedback crosses two boundaries. GeoNetworking exchanges busy-ratio reports in SHB packets and provides a global estimate to optional DCC admission. When CAM feedback is enabled, `CamService` uses the effective ratio reported by DCC to raise its minimum generation interval. Admission controls when a queued packet can transmit. CAM feedback controls how often a new CAM enters the stack. [Congestion feedback and ownership](doc/project/design/its-g5-model-architecture.md#congestion-measurement-and-admission)

### Three interactions to follow

#### A moving car sends a CAM

`CamService` samples motion from `ItsPosition` and compares it with the position encoded in the last CAM that started transmission. BTP-B sends the new CAM on port 2001. The receiver's router can learn the sender's position from the SHB header before BTP delivers the CAM. In `CamMoving`, a car at 15 m/s crosses the 4 m motion threshold between successive transmission samples in about 300 ms. The stationary case sends roughly once per second. The first transmission occurs at about 1.055 s in both four-second runs. [CAM walkthrough](showcases/wireless/itsg5/doc/cam.rst) · [CAM service](src/inet/applications/its/CamService.cc)

![Source MAC timeline for the parked and moving CAM cases.](https://raw.githubusercontent.com/mgonzalezlopezudc/media/67843ae8e5cdcd0fd52c0f4fd5a0307916a67e8b/showcases/wireless/itsg5/doc/cam-transmissions.png)

*Each mark is one captured source MAC transmission. Fresh seed-set-0 runs delivered 3 CAMs to the final receiver with the car parked and 10 with it moving.*

#### A roadside warning reaches a destination area

At 750 ms, the roadside station in `DenmGeoBroadcast` publishes a warning for a 38 m circle centered near the 150 m mark. Stations sit at 0, 60, 120 and 180 m. The relay at 60 m is outside the area. The two rightmost cars are inside it. The first warning takes the following path. [DENM walkthrough and capture commands](showcases/wireless/itsg5/doc/denm.rst)

```mermaid
sequenceDiagram
    participant RSU as Roadside station, 0 m
    participant R as Relay, 60 m
    participant V as Vehicle, 120 m
    participant E as Receiver, 180 m
    RSU->>R: Unicast GeoBroadcast, hop limit 10
    R->>V: Unicast same GeoBroadcast, hop limit 9
    Note over V,E: Both stations are inside the destination area
    V->>V: Deliver locally to DENM on port 2002
    V->>E: Broadcast same GeoBroadcast, hop limit 8
    E->>E: Deliver locally to DENM on port 2002
```

Outside the area, the router looks for a known direct neighbor closer to the center. With no advancing neighbor, it can buffer an eligible packet for store-carry-forward or fall back to broadcast according to the packet's request. Inside the area, it can deliver locally and rebroadcast subject to the hop limit and forwarding rules. The GeoBroadcast sequence identifies one network-layer submission. Repeated submissions can carry the same DENM action ID, so the receiving service recognizes the repeated warning. The router supports circular, rectangular and elliptical destination areas. [Forwarding code](src/inet/networklayer/geonetworking/GeoNetworkingForwarding.cc) · [Destination area types](doc/src/migration-guide/development/geonetworking-destination-areas.rst)

![Three captured DENM departures show two unicasts followed by an in-area broadcast.](showcases/wireless/itsg5/doc/summary-figures/denm-forwarding.png)

*The first two frames leave 0.415 ms apart. The in-area broadcast leaves 0.830 ms after the first frame.*

#### A vehicle learns its movement's signal phase

In the SUMO intersection, the roadside `SumoIntersectionStateProvider` provides the lane map and publishes signal state after each completed 100 ms SUMO step. MAPEM repeats every second. The vehicle's `IntersectionObservationApp` joins MAPEM and SPATEM by intersection and geometry revision, uses its ingress-to-egress lane pair to find a signal group, and expires the observation when the SPATEM sample is 300 ms old. In the example, west-to-east lanes 1 → 3 use group 2 and south-to-east lanes 2 → 3 use group 1. SUMO drives both vehicles. [Intersection walkthrough](showcases/wireless/itsg5/sumo/README.md#signalized-intersection) · [Provider](src/inet/applications/its/sumo/SumoIntersectionStateProvider.cc) · [Observer](src/inet/applications/its/sumo/IntersectionObservationApp.cc)

```mermaid
flowchart LR
    sumo["SUMO step snapshot"] --> provider["Roadside state provider"]
    provider --> map["MAPEM<br/>Lane pair → signal group"]
    provider --> spat["SPATEM<br/>Signal group → phase and timing bound"]
    map --> radio["BTP-B → SHB → ITS-G5"]
    spat --> radio
    radio --> app["Vehicle observer<br/>Phase, timing bound and observation age"]
    sumo --> view["Qtenv signal head<br/>Latest controller sample"]
```

### Showcases and runnable examples

Run the synthetic examples from `showcases/wireless/itsg5` with OMNeT++ configured and the INET debug build available. For SUMO, enable `ItsG5SumoShowcases` and install the native SUMO dependencies. [Showcase entry point](showcases/wireless/itsg5/doc/index.rst) · [SUMO setup](showcases/wireless/itsg5/sumo/README.md)

| Directory and configuration | What to inspect |
|---|---|
| Synthetic road · `CamStationary`, `CamMoving` | Source CAM spacing, speed in the payload and receiver CAM counts |
| Synthetic road · `DenmGeoBroadcast` | First-warning MAC destinations, hop limits and in-area delivery |
| Synthetic road · `Profile1`, `Profile2`, `Mixed`, `MixedNgv` | Final receiver delivery with legacy, native and mixed radio formats |
| Synthetic road · `Load` | One-way burst with local access-layer DCC enabled or disabled |
| Synthetic road · `CamCongestionFeedback` | Moving sender under background traffic, with facilities-layer feedback toggled for each profile |
| `sumo/` · `Profile1`, `Profile2`, `Mixed` | CAMs from moving SUMO vehicles, geographically scoped DENM and removal of an arriving station |
| `sumo/` · `Intersection`, `IntersectionProfile2`, `IntersectionMixed` in `intersection.ini` | MAPEM and SPATEM observations across a signal program and UTC hour boundary |

```sh
# From showcases/wireless/itsg5
inet --debug -u Cmdenv -c DenmGeoBroadcast -r 0

# From showcases/wireless/itsg5/sumo
inet --debug -u Cmdenv -f intersection.ini -c Intersection -r 0
```

For focused checks, the [end-to-end station fixture](tests/protocol/itsg5/end-to-end-stations.md) exercises the facilities stack over the simulated radio, and [the SUMO intersection fixture](tests/misc/sumo/sumo-its-g5-intersection.md) checks phase and timing delivery. The [Vanetza interoperability fixture](doc/project/design/its-g5-model-architecture.md#vanetza-interoperability) covers the packet boundary with another implementation.

### Measured performance

#### Delivery across access profiles

![Grouped bars show three CAMs and one DENM in each compatible case and zero of both in the mixed native-NGV case.](https://raw.githubusercontent.com/mgonzalezlopezudc/media/67843ae8e5cdcd0fd52c0f4fd5a0307916a67e8b/showcases/wireless/itsg5/doc/profile-delivery.png)

*Counts at the final receiver over 4 s, seed set 0. The mixed native-NGV case keeps the final receiver on profile 1. Selecting the legacy format on the profile 2 stations restores delivery in this scenario.* [Configurations and captures](showcases/wireless/itsg5/doc/profiles.rst)

#### Access-layer DCC under a fixed burst

![DCC-on and DCC-off receiver busy-ratio traces over time.](https://raw.githubusercontent.com/mgonzalezlopezudc/media/67843ae8e5cdcd0fd52c0f4fd5a0307916a67e8b/showcases/wireless/itsg5/doc/channel-busy-ratio.png)

The sender offers 40 broadcast packets of 1,200 bytes every 4 ms starting at 120 ms. DCC admission spreads transmissions over time, lowering receiver channel occupancy while increasing queueing delay. In this one-way replay the sender's local busy-ratio measurement stays at zero. Its airtime budget and minimum off-time cause the deferrals. The receiver's busy-ratio samples represent 100 ms measurement windows. [Load setup and chart](showcases/wireless/itsg5/doc/congestion.rst)

| Per-run metric | DCC off | DCC on |
|---|---:|---:|
| Packets delivered out of 40 offered | 40 | 23 |
| Sender MAC queue expirations | 0 | 17 |
| Sender airtime | 67.840 ms | 39.008 ms |
| Peak receiver channel busy ratio | 33.920% | 6.784% |
| Mean delay of delivered packets | 1.696 ms | 390.396 ms |

*All three matched seed sets (0–2) gave the displayed values to the shown precision. Each run lasted 2.2 s. The trace shows the seed-set-0 pair.*

#### Facilities feedback under sustained load

![Per-run transmitted and received CAM counts, grouped by profile and feedback setting.](showcases/wireless/itsg5/doc/summary-figures/cam-congestion-feedback.png)

`CamCongestionFeedback` keeps the moving car and background workload fixed within each profile. The background source starts offering traffic at 5 s. When enabled, CAM feedback raises the minimum generation interval as the effective channel busy ratio rises. The figure counts first radio transmissions at the moving car and decoded CAMs at the final receiver over 25 s. Each dot is one run. The line in each group marks the mean of seed sets 0–4. [Scenario settings](showcases/wireless/itsg5/omnetpp.ini) · [CAM feedback implementation](src/inet/applications/its/CamService.cc)

With feedback enabled, mean CAM transmissions fell from 189 to 155 in profile 1 and from 176.8 to 153 in profile 2. Mean decodes at the final receiver fell from 189 to 155 and from 175.2 to 152.6 respectively. The chart shows the individual runs behind those means.

#### Measurement provenance

The performance values were checked with the checkout at `edee3a335d` using the existing INET debug build, OMNeT++ 6.5.0 and each configuration's full simulation window. The road and profile figures use one run per configuration. Load uses three matched pairs. The CAM feedback campaign uses 20 runs, five per profile and feedback combination. No warm-up window or exclusions were applied. These measurements describe the configured workloads.

The six SUMO road and intersection configurations in the showcase table also reached their scheduled time limits in Cmdenv at OMNeT++ seed set 0 and SUMO seed 42. The performance figures above use the synthetic scenarios.

```sh
# From showcases/wireless/itsg5, with the OMNeT++ Python result API available
for config in CamStationary CamMoving DenmGeoBroadcast Profile1 Profile2 Mixed MixedNgv; do
    inet --debug -u Cmdenv -c "$config" -r 0
done
inet --debug -u Cmdenv -c Load -r 0..5
inet --debug -u Cmdenv -c CamCongestionFeedback -r 0..19
python3 plot_itsg5.py
python3 doc/plot_summary_feedback.py results doc/summary-figures/cam-congestion-feedback.png
opp_charttool imageexport ItsG5Congestion.anf -f png -d results -o channel-busy-ratio
```

The profile figure uses `camReceived:count` and `denmReceived:count` at `receiver`. Load uses the sender and receiver `endpoint` scalars, the sender HCF lifetime-drop count and the maximum of the receiver's `localChannelBusyRatio:vector`. The CAM feedback figure uses `vehicle.cam.camTransmitted:count` and `receiver.cam.camReceived:count`, grouped by the recorded profile, feedback setting and seed set. [Road plotting script](showcases/wireless/itsg5/plot_itsg5.py) · [CAM feedback plotting script](showcases/wireless/itsg5/doc/plot_summary_feedback.py)

### Representative Qtenv captures

![Qtenv 2D canvas showing the four synthetic road stations from the roadside unit to the receiver.](https://raw.githubusercontent.com/mgonzalezlopezudc/media/67843ae8e5cdcd0fd52c0f4fd5a0307916a67e8b/showcases/wireless/itsg5/doc/road-topology.png)

*The synthetic road canvas at startup. The four station positions let you relate the displayed nodes to the DENM forwarding sequence.*

![Qtenv 3D view of the synthetic road with three cars and a roadside mast.](https://raw.githubusercontent.com/mgonzalezlopezudc/media/67843ae8e5cdcd0fd52c0f4fd5a0307916a67e8b/showcases/wireless/itsg5/doc/cam-moving-3d.png)

*`CamMoving-3D` presents the same synthetic stations in OpenSceneGraph. The moving CAM and DENM 3D configurations can animate radio signals.*

![Qtenv 3D view of two equipped vehicles and signal heads at a SUMO intersection.](https://raw.githubusercontent.com/mgonzalezlopezudc/media/67843ae8e5cdcd0fd52c0f4fd5a0307916a67e8b/showcases/wireless/itsg5/doc/intersection-3d.png)

*`Intersection-3D` shows SUMO's most recent controller sample on its signal heads. Inspect the vehicle's `movementPhase`, `movementTimingBound` and `movementObservationAge` vectors to see the observations received over the radio.*

These are existing Qtenv exports from the showcase media checkout. To recreate them, build with Qtenv and OpenSceneGraph, enable `ItsG5OsgShowcases` for the synthetic road and `ItsG5SumoOsgShowcases` for the SUMO scenes, and rebuild INET. Open the network inspector's 3D view. [Synthetic 3D setup](showcases/wireless/itsg5/doc/index.rst) · [SUMO 3D setup](showcases/wireless/itsg5/sumo/README.md#3d-views-in-qtenv)

```sh
# From showcases/wireless/itsg5/osg
inet --debug -u Qtenv -c CamMoving-3D -r 0

# From showcases/wireless/itsg5/sumo/osg
inet --debug -u Qtenv -f intersection.ini -c Intersection-3D -r 0
```
