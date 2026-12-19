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

## Connected vehicles

The [vehicle platform](examples/automotive/platform/) follows an ITS-G5
brake warning through distributed, domain and zonal vehicle networks to
the first speed change in SUMO. Compare 50 timing and fault conditions or
use the [interactive replay](showcases/wireless/itsg5/replay/) to inspect
one command. The [automotive experiment report](examples/automotive/README.md)
also covers the gateway, traffic control, perception and diagnostic examples.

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

## INET CAN Implementation Summary

*(Also available standalone in [doc/can-implementation-summary.md](doc/can-implementation-summary.md).)*

This section provides a human-readable overview of the **Controller Area Network (CAN)** and **ISO-TP (ISO 15765-2)** implementation in INET. It covers the layered architecture, class structure, runtime interactions, ready-to-run examples, and all seven quantitative showcases—complete with Qtenv topology captures and performance charts.

> **Standards coverage:** [ISO 11898-1:2024](https://www.iso.org/standard/86384.html) (**Classical CAN** `CBFF`/`CEFF`, **CAN FD** `FBFF`/`FEFF` with Bit Rate Switch `BRS` and Error State Indicator `ESI`, and **CAN XL** with up to 2048 B payloads, `VCID`, `SDT`, and `AF`), **ISO 15765-2:2024** (ISO-TP segmentation, reassembly, and Flow Control), and **SocketCAN PCAP** (`LINKTYPE_CAN_SOCKETCAN`, DLT 227).

### 1. At a Glance

INET models a shared CAN bus at **frame-event granularity** rather than scheduling a simulation event per bit. A central `CanBus` module arbitrates simultaneous bids using exact ISO 11898-1:2024 MSB-first bit priority, detects post-arbitration collisions among tied co-winners, aggregates wired-AND acknowledgements, and enforces error/overload superposition—while `CanPhy` computes exact dynamic and fixed bit-stuffed frame durations.

| Protocol Generation | Formats | Max Payload | Arbitration / Data Bitrate (Typical) | Data-Phase Stuffing | Key Features in INET |
| :--- | :--- | :---: | :---: | :--- | :--- |
| **Classical CAN** | `CBFF` (11-bit), `CEFF` (29-bit) | 8 B | 500 kbps / 500 kbps | Dynamic (5-bit rule) | CSMA/CR arbitration, Remote Frames (`RTR`), `oneShotMode`, error confinement |
| **CAN FD** | `FBFF` (11-bit), `FEFF` (29-bit) | 64 B | 500 kbps / 2 Mbps (`BRS=1`) | Dynamic (data) + Fixed (CRC) | Dual-rate `BRS`, automatic `ESI` reflection, CRC-17 / CRC-21 |
| **CAN XL** | `XL` (11-bit Priority ID) | 2048 B | 500 kbps / 10 Mbps | Fixed only (every 10 bits) | 8-bit `VCID`, 8-bit `SDT`, 32-bit `AF`, hardware virtual-channel filtering, zero payload-dependent timing jitter |
| **ISO-TP** | Over CC, FD, or XL | 65,535 B SDU | Inherits link layer | Inherits link layer | SF / FF / CF / FC (`CTS`, `WAIT`, `OVFLW`), `BS`, `STmin`, `N_Bs`/`N_Cr` timers, Normal & Extended addressing |

#### Source Tree Map

| Subsystem | Location | Key Modules / Classes |
| :--- | :--- | :--- |
| **ECU Node** | `src/inet/node/can/` | `CanNode` |
| **Application** | `src/inet/applications/canapp/` | `CanApp` |
| **Transport (ISO-TP)** | `src/inet/transportlayer/isotp/` & `contract/isotp/` | `IsoTp`, `IsoTpHeader`, `IsoTpReq`/`IsoTpInd`, `IsoTpHeaderSerializer`, `IsoTpProtocolDissector` |
| **Link Layer & MAC** | `src/inet/linklayer/can/` | `CanInterface`, `CanMac`, `CanAcceptanceFilter`, `CanBitTiming`, `CanIdPacketComparator`, `CanLatestValueQueue`, `CanFrameHeader`, `CanReq`/`CanInd`, `CanSocketCanPcapRecorderHelper` |
| **Physical Layer & Bus** | `src/inet/physicallayer/wired/can/` | `CanPhy`, `CanBus`, `CanSignal` |
| **Examples & Showcases** | `examples/can/`, `showcases/can/` | `CanBusExample` (5 configs) and 7 showcases |
| **Verification Tests** | `tests/protocol/can/`, `tests/module/can_*.test` | ISO 11898-1:2024 protocol suites, lifecycle, and SocketCAN PCAP tests |

---

### 2. System Architecture

The CAN stack follows two strict INET design principles:

1. **No shared mutable MIB across layers.** Each component owns its state and communicates with neighbours exclusively through narrow contracts: INET `Packet` + metadata tags (`CanReq`/`CanInd`) above the MAC, the `IActivePacketSink` / `IPassivePacketSource` pull contract between `PacketQueue` and `CanMac`, and typed `CanSignal` messages across `CanMac ↔ CanPhy ↔ CanBus`.
2. **Zero-feedback observability.** All OMNeT++ `simsignal_t` notifications (`packetSentToLower`, `packetReceivedFromLower`, `canArbitrationLost`, `canTecChanged`, `canRecChanged`, `canErrorStateChanged`, etc.) are strictly observational. Attaching or removing statistics recorders or `PcapRecorder` never alters arbitration, timing, or error confinement.

#### 2.1 Node, Interface, and Shared Bus Topology

```mermaid
flowchart TD
    subgraph Node["CanNode (extends NodeBase)"]
        IFT["interfaceTable: InterfaceTable"]
        PCAP["pcapRecorder[]: PcapRecorder (optional)"]
        APP["app[]: IApp (default CanApp)"]
        AT["at: MessageDispatcher"]
        ISOTP["isotp: IProtocolLayer (optional IsoTp)"]
        LI["li: MessageDispatcher"]

        subgraph NIC["can[i]: CanInterface (extends NetworkInterface)"]
            ETC["egressTC: ITrafficConditioner (optional)"]
            ITC["ingressTC: ITrafficConditioner (optional)"]
            Q["queue: IPacketQueue (CanIdPacketComparator / CanLatestValueQueue)"]
            MAC["mac: CanMac (owns CanAcceptanceFilter)"]
            PHY["phy: CanPhy"]
        end

        APP <-->|"Packet + CanReq/CanInd or IsoTpReq/IsoTpInd"| AT
        AT <-->|"direct CAN"| LI
        AT <-->|"if isotp configured"| ISOTP
        ISOTP <-->|"Packet + CanReq/CanInd"| LI
        LI -->|"upperLayerIn"| ETC
        ETC --> Q
        LI -->|"if no egressTC"| Q
        Q -->|"pull (IActivePacketSink)"| MAC
        MAC -->|"upperLayerOut"| ITC
        ITC --> LI
        MAC -->|"if no ingressTC"| LI
        MAC <-->|"CanSignal"| PHY
    end

    BUS["CanBus (shared wired-AND medium)"]
    PEERS["Other CanNode ECUs"]

    PHY <-->|"phys <-> cang[i] <-> port[k] (CanSignal)"| BUS
    BUS <-->|"port[j] (CanSignal)"| PEERS
    MAC -.->|"packetSentToLower / packetReceivedFromLower"| PCAP
```

#### 2.2 State Ownership Boundaries

State across the stack falls into four clean categories:

| State Category | Purpose | Owner(s) |
| :--- | :--- | :--- |
| **Catalog (immutable)** | ISO 11898-1:2024 DLC tables, MSB-first arbitration bit layouts, CRC polynomials (`CRC-15`/`17`/`21`, `PCRC-13`, `FCRC-32`), stuffing rules, protocol IDs | `CanBitTiming`, `can::protocol`, `isotp::protocol` |
| **Configuration (init-time)** | Bitrates, `stuffingMode`, `acceptanceFilter`, `oneShotMode`, `controllerCapability`, `arbitrationWindow`, fault/overload schedules | `CanInterface`, `CanMac`, `CanAcceptanceFilter`, `CanPhy`, `CanBus`, `IsoTp` |
| **Control (decisions)** | Egress priority ordering, TX bidding & retry vs. one-shot drop, Bus-Off withdrawal/rejoin, fault/overload injection | `PacketQueue` + `CanIdPacketComparator`, `CanMac`, `CanPhy` |
| **Status (runtime)** | `MacTxState`, `busBusy`, `TEC`/`REC`/`errorState`, `inSuspendTransmission`, `BusPhase`, `portActive`, `pendingBids`, `activeFrame` | `CanMac`, `CanBus`, `CanPhy` |

#### 2.3 Protocol Extension Without Core Edits

CAN integrates into INET purely through registry self-registration—requiring no CAN-specific branches in core `src/inet/common/`:

- `can::protocol` and `isotp::protocol` self-register in `inet::Protocol`.
- `CanIdPacketComparator` registers `compareCanPackets` so `PacketQueue` dequeues strictly in on-wire arbitration order.
- `CanFrameHeaderSerializer` registers in `ChunkSerializerRegistry` for SocketCAN DLT 227 wire framing.
- `CanProtocolDissector` and `CanProtocolPrinter` power packet inspection in Cmdenv logs and Qtenv.
- `CanSocketCanPcapRecorderHelper` converts captured frames into standard Linux SocketCAN PCAP records (`16 B` Classical CAN, `72 B` CAN FD, `12 + L B` CAN XL) readable directly by Wireshark and `tshark`.

---

### 3. Class Diagram & Protocol Artifacts

#### 3.1 Active Modules and Helpers

```mermaid
classDiagram
    class ApplicationBase
    class MacProtocolBase
    class SimpleModule
    class PacketQueue
    class IMacProtocol {
        <<interface>>
    }
    class IActivePacketSink {
        <<interface>>
        +getProvider(gate) IPassivePacketSource
        +handleCanPullPacketChanged(gate)
    }
    class IPassivePacketSource {
        <<interface>>
        +canPullSomePacket(gate) bool
        +pullPacket(gate) Packet
    }

    class CanApp {
        -CanFrameFormat frameFormat
        -uint32_t canId
        -bool rtr
        -bool autoReplyRtr
        -bool useIsoTp
        -simtime_t deadline
        +handleMessageWhenUp(msg)
        #sendCanFrame(overrideRtr, rtrVal)
    }

    class IsoTp {
        -CanFrameFormat frameFormat
        -uint32_t txCanId
        -uint32_t rxCanId
        -int txDl
        -int blockSize
        -int stMin
        +handleMessage(msg)
    }

    class CanLatestValueQueue {
        +enqueuePacket(packet)
    }

    class CanMac {
        -MacTxState txState
        -bool busBusy
        -int tec
        -int rec
        -CanErrorState errorState
        -bool oneShotMode
        -int busOffRecessiveSeqCount
        #tryStartArbitration()
        #encapsulate(packet)
        #handleReceivedFrame(frame, rxBitrate)
        #updateErrorState()
    }

    class CanAcceptanceFilter {
        -vector~Rule~ rules
        +parseRules(spec)
        +accepts(header) bool
    }

    class CanPhy {
        -bps nominalBitrate
        -bps fdDataBitrate
        -bps xlDataBitrate
        -CanStuffingMode stuffingMode
        -double frameErrorRate
        #handleMessage(msg)
        #shouldInjectError() bool
    }

    class CanBus {
        -BusPhase phase
        -simtime_t arbitrationWindow
        -bps nominalBitrate
        -vector~bool~ portActive
        -map~int, CanSignal~ pendingBids
        -CanSignal *activeFrame
        #resolveArbitration()
        #finishDataFrame()
        #startErrorOrOverload(...)
    }

    class CanBitTiming {
        <<utility>>
        +dlcToLength(format, dlc) uint16_t
        +lengthToDlc(format, len) uint16_t
        +compareArbitrationPriority(a, b) int
        +buildFrameBitstream(header, payload, stuffing) CanFrameBitstream
        +computeFrameDuration(...) CanFrameDuration
    }

    ApplicationBase <|-- CanApp
    SimpleModule <|-- IsoTp
    PacketQueue <|-- CanLatestValueQueue
    MacProtocolBase <|-- CanMac
    IMacProtocol <|.. CanMac
    IActivePacketSink <|.. CanMac
    SimpleModule <|-- CanPhy
    SimpleModule <|-- CanBus

    CanMac *-- CanAcceptanceFilter : owns
    CanMac --> IPassivePacketSource : pulls from txQueue
    CanApp ..> CanBitTiming : uses
    CanMac ..> CanBitTiming : uses
    CanPhy ..> CanBitTiming : uses
    CanBus ..> CanBitTiming : uses
```

#### 3.2 Headers, Tags, Signals, and Packet Tooling

```mermaid
classDiagram
    class FieldsChunk
    class TagBase
    class cPacket
    class FieldsChunkSerializer
    class ProtocolDissector
    class ProtocolPrinter
    class PcapRecorderIHelper {
        <<interface>>
    }

    class CanFrameHeader {
        +CanFrameFormat frameFormat
        +uint32_t canId
        +bool rtr
        +bool ide
        +bool fdf
        +bool brs
        +bool esi
        +bool xlf
        +uint8_t sdt
        +uint8_t vcid
        +uint32_t af
        +uint16_t dlc
        +uint16_t payloadLength
    }

    class CanTag {
        +CanFrameFormat frameFormat
        +uint32_t canId
        +bool rtr
        +bool brs
        +bool esi
        +uint8_t sdt
        +uint8_t vcid
        +uint32_t af
        +uint16_t dlc
    }

    class CanReq
    class CanInd {
        +bool acked
        +bps rxBitrate
    }
    class CanErrorInd {
        +CanErrorType errorType
        +CanErrorState errorState
        +int tec
        +int rec
    }

    class CanSignal {
        +CanSignalType signalType
        +CanFrameFormat frameFormat
        +uint32_t canId
        +bps nominalBitrate
        +bps fdDataBitrate
        +bps xlDataBitrate
        +simtime_t frameDuration
        +simtime_t ifsDuration
        +bool activeErrorFlag
        +bool bitErrorInjected
        +CanErrorType errorType
    }

    class CanFrameHeaderSerializer
    class CanProtocolDissector
    class CanProtocolPrinter
    class CanSocketCanPcapRecorderHelper

    FieldsChunk <|-- CanFrameHeader
    TagBase <|-- CanTag
    CanTag <|-- CanReq
    CanTag <|-- CanInd
    TagBase <|-- CanErrorInd
    cPacket <|-- CanSignal

    FieldsChunkSerializer <|-- CanFrameHeaderSerializer
    ProtocolDissector <|-- CanProtocolDissector
    ProtocolPrinter <|-- CanProtocolPrinter
    PcapRecorderIHelper <|.. CanSocketCanPcapRecorderHelper

    CanFrameHeaderSerializer ..> CanFrameHeader : serializes
    CanProtocolDissector ..> CanFrameHeader : dissects
    CanProtocolPrinter ..> CanFrameHeader : formats
    CanSocketCanPcapRecorderHelper ..> CanFrameHeader : pads for SocketCAN
```

#### 3.3 Key Algorithmic Details

- **Cross-format MSB-first arbitration (`CanBitTiming::compareArbitrationPriority`)**: Both `CanIdPacketComparator` (in `PacketQueue`) and `CanBus::resolveArbitration` compare actual on-wire arbitration bit sequences (`0` = dominant wins over `1` = recessive) per ISO 11898-1:2024 Clauses 6.6.17.4 and 6.6.17.5. For frames sharing base ID `0x100`, wire priority is strictly:
  1. `CBFF` Data (`RTR=0, IDE=0, r0=0`)
  2. `FBFF` (`RRS=0, IDE=0, FDF=1, res=0`)
  3. `CAN XL` (`RRS=0, IDE=0, FDF=1, XLF=1`)
  4. `CBFF` Remote (`RTR=1, IDE=0, r0=0`)
  5. Extended frames (`IDE=1`) with base prefix `0x100`
- **Hardware acceptance filtering (`CanAcceptanceFilter`)**: Evaluates comma/semicolon-separated rules of the form `id/mask` (Classical/FD) or `id/mask@vcid/vcidMask:af/afMask` (CAN XL). A frame passes if *any* rule matches `(rx & mask) == (target & mask)`; an empty filter string is promiscuous.
- **Mailbox overwrite queueing (`CanLatestValueQueue`)**: Optional drop-in replacement for `PacketQueue` that overwrites any already-queued frame sharing the same arbitration key `(format, canId, rtr)` to model bounded hardware TX mailboxes.

---

### 4. Runtime Interactions & State Machines

#### 4.1 Packet Transformation Pipeline

```mermaid
flowchart LR
    A["CanApp (TX): BytesChunk + CanReq + DispatchProtocolReq + InterfaceReq"]
    Q["PacketQueue: ordered by CanIdPacketComparator"]
    M1["CanMac (TX): strips CanReq, prepends CanFrameHeader, sets PacketProtocolTag"]
    P1["CanPhy (TX): wraps Packet in CanSignal (ARB_BID + frameDuration + IFS)"]
    B["CanBus: arbitrates, checks ACK, broadcasts DATA_FRAME"]
    M2["CanMac (RX): filters, pops CanFrameHeader, attaches CanInd + InterfaceInd"]
    A2["CanApp (RX): reads BytesChunk + CanInd"]

    A --> Q --> M1 --> P1 --> B --> M2 --> A2
```

#### 4.2 Contended CSMA/CR Arbitration and Delivery

When Node A (`0x100`) and Node B (`0x200`) bid within `arbitrationWindow`, `CanBus` resolves priority deterministically without wasting bus time on collisions. Node B enters `WAITING_BUS_IDLE` and automatically retries once `CAN_SIG_BUS_IDLE` arrives after the 3-bit Intermission (IFS).

```mermaid
sequenceDiagram
    participant AppA as CanApp (Node A, 0x100)
    participant MacA as CanMac (Node A)
    participant PhyA as CanPhy (Node A)
    participant Bus as CanBus
    participant PhyB as CanPhy (Node B)
    participant MacB as CanMac (Node B, 0x200)

    AppA->>MacA: Packet + CanReq(0x100) via queue
    MacA->>PhyA: CAN_SIG_ARB_BID (encapsulated frame)
    PhyA->>Bus: CAN_SIG_ARB_BID (+ duration, IFS)
    Note over Bus: Phase: IDLE -> ARBITRATION (arm arbTimer)
    MacB->>PhyB: CAN_SIG_ARB_BID (0x200)
    PhyB->>Bus: CAN_SIG_ARB_BID (+ duration, IFS)
    Note over Bus: arbTimer fires -> resolveArbitration() (0x100 wins)
    Bus->>PhyB: CAN_SIG_ARB_LOST
    PhyB->>MacB: CAN_SIG_ARB_LOST (state -> WAITING_BUS_IDLE)
    Bus->>PhyA: CAN_SIG_ARB_WON
    PhyA->>MacA: CAN_SIG_ARB_WON (state -> TRANSMITTING, emit packetSentToLower)
    Note over Bus: Phase: DATA (frameDuration - ifsDuration - arbitrationWindow)
    Bus->>PhyB: CAN_SIG_DATA_FRAME (to active peers)
    PhyB->>MacB: CAN_SIG_DATA_FRAME (onRxSuccess, filter, sendUp + CanInd)
    Bus->>PhyA: CAN_SIG_TX_ACKED
    PhyA->>MacA: CAN_SIG_TX_ACKED (delete currentTxFrame, onTxSuccess)
    Note over Bus: Phase: IFS (3 nominal bit times)
    Bus->>PhyA: CAN_SIG_BUS_IDLE
    Bus->>PhyB: CAN_SIG_BUS_IDLE
    PhyB->>MacB: CAN_SIG_BUS_IDLE -> tryStartArbitration() retries 0x200
```

#### 4.3 Error Detection, Confinement, and Bus-Off Recovery

Each transmit error increments `TEC` by `+8` (and receiver `REC` by `+1`). Reaching `TEC >= 128` transitions the controller to `CAN_ERROR_PASSIVE` (enabling the 8-bit Suspend Transmission timer and setting `ESI=1` on CAN FD frames). Exceeding `TEC > 255` isolates the node in `CAN_BUS_OFF` until `CanBus` delivers 128 occurrences of 11 consecutive recessive bits (`CAN_SIG_RECESSIVE_SEQ`).

```mermaid
sequenceDiagram
    participant MacTx as CanMac (Transmitter)
    participant PhyTx as CanPhy (Transmitter)
    participant Bus as CanBus
    participant PhyRx as CanPhy (Receiver w/ fault schedule)
    participant MacRx as CanMac (Receiver)

    Note over Bus: resolveArbitration() enters DATA
    Bus->>PhyRx: CAN_SIG_FRAME_START
    PhyRx->>MacRx: CAN_SIG_RX_ERROR_IND (CAN_ERR_BIT)
    Note over MacRx: onRxError() (REC += 1)
    MacRx->>PhyRx: CAN_SIG_ERROR_FRAME (activeErrorFlag = true)
    PhyRx->>Bus: CAN_SIG_ERROR_FRAME
    Note over Bus: Abort DATA -> ERROR_OVERLOAD (6 dom + 8 del bits)
    Bus->>PhyTx: CAN_SIG_ERROR_FRAME (isErrorDetector = false)
    Bus->>PhyRx: CAN_SIG_ERROR_FRAME (isErrorDetector = true)
    PhyTx->>MacTx: CAN_SIG_ERROR_FRAME -> onTxError() (TEC += 8)
    PhyRx->>MacRx: CAN_SIG_ERROR_FRAME (no double REC)
    alt TEC > 255 (CAN_BUS_OFF)
        MacTx->>PhyTx: CAN_SIG_PORT_CONFIG (CAN_BUS_OFF)
        PhyTx->>Bus: CAN_SIG_PORT_CONFIG (isolate port)
        Note over MacTx: Drop currentTxFrame, wait for 128 x 11 recessive bits
        Bus->>PhyTx: CAN_SIG_RECESSIVE_SEQ (x128)
        PhyTx->>MacTx: CAN_SIG_RECESSIVE_SEQ -> TEC=0, REC=0, ERROR_ACTIVE
        MacTx->>PhyTx: CAN_SIG_PORT_CONFIG (CAN_ERROR_ACTIVE)
        PhyTx->>Bus: CAN_SIG_PORT_CONFIG (rejoin bus)
    end
```

#### 4.4 Controller and Bus State Machines

```mermaid
stateDiagram-v2
    state "CanMac TX State" as TxSM {
        [*] --> IDLE
        IDLE --> BIDDING: tryStartArbitration() sends ARB_BID
        BIDDING --> TRANSMITTING: ARB_WON
        BIDDING --> WAITING_BUS_IDLE: ARB_LOST or ARB_DEFERRED
        BIDDING --> IDLE: BUS_OFF
        TRANSMITTING --> IDLE: TX_ACKED or BUS_OFF
        TRANSMITTING --> WAITING_BUS_IDLE: ACK_ERROR or ERROR_FRAME (retry)
        TRANSMITTING --> IDLE: transmission retry limit reached
        WAITING_BUS_IDLE --> IDLE: BUS_IDLE (retry)
    }

    state "CanMac Error Confinement" as ErrSM {
        [*] --> CAN_ERROR_ACTIVE
        CAN_ERROR_ACTIVE --> CAN_ERROR_PASSIVE: TEC >= 128 or REC >= 128
        CAN_ERROR_PASSIVE --> CAN_ERROR_ACTIVE: TEC < 128 and REC < 128
        CAN_ERROR_PASSIVE --> CAN_BUS_OFF: TEC > 255 (withdraw from bus)
        CAN_BUS_OFF --> CAN_ERROR_ACTIVE: 128 x 11 recessive bits (TEC=0, REC=0)
    }

    state "CanBus Medium Phase" as BusSM {
        [*] --> BUS_IDLE
        BUS_IDLE --> ARBITRATION: first ARB_BID
        ARBITRATION --> DATA: winner selected
        ARBITRATION --> ERROR_OVERLOAD: external ERROR_FRAME
        DATA --> IFS: frameEndTimer (ACK peers > 0)
        DATA --> ERROR_OVERLOAD: ACK_ERROR / collision / active ERROR_FRAME
        ERROR_OVERLOAD --> IFS: errorEndTimer (14..20 bits)
        IFS --> ERROR_OVERLOAD: OVERLOAD_FRAME (count < 2)
        IFS --> BUS_IDLE: ifsTimer (3 bits, broadcast BUS_IDLE)
    }
```

#### 4.5 Initialization and Lifecycle

- **Multi-stage initialization:** `CanBus`, `CanPhy`, `CanMac`, and `CanApp` parse parameters at `INITSTAGE_LOCAL`; `CanInterface` registers in `InterfaceTable` at `INITSTAGE_NETWORK_INTERFACE_CONFIGURATION`; `CanMac` registers `can::protocol` and joins the bus (`CAN_SIG_REJOIN`) at `INITSTAGE_LINK_LAYER`; `CanApp` resolves its interface and arms timers at `INITSTAGE_APPLICATION_LAYER`.
- **Node lifecycle (`ILifecycle`):** `CanApp` and `CanMac` respond to `LifecycleController` start/stop/crash operations. Stopping or crashing a node causes `CanMac` to emit `CAN_SIG_WITHDRAW` so `CanBus` immediately excludes that port from ACK aggregation and aborts an in-flight frame if the sole transmitter crashed.

---

### 5. Examples (`examples/can/`)

The starter example [CanBusExample.ned](examples/can/CanBusExample.ned) connects three automotive ECUs (`powertrainEcu`, `bodyEcu`, `diagEcu`) to a shared `CanBus` (`500 kbps` nominal, `2 Mbps` CAN FD, `10 Mbps` CAN XL):

```ned
network CanBusExample
{
    submodules:
        bus: CanBus { @display("p=350,240"); }
        powertrainEcu: CanNode { @display("p=150,100"); }
        bodyEcu: CanNode       { @display("p=350,100"); }
        diagEcu: CanNode       { @display("p=550,100"); }
    connections:
        powertrainEcu.cang[0] <--> bus.port++;
        bodyEcu.cang[0]       <--> bus.port++;
        diagEcu.cang[0]       <--> bus.port++;
}
```

Five configurations in [examples/can/omnetpp.ini](examples/can/omnetpp.ini) exercise every layer of the stack:

| Configuration | Protocol / Feature Demonstrated | Highlights |
| :--- | :--- | :--- |
| `ClassicalCanArbitration` | Classical CAN (`CBFF` + `CEFF`) CSMA/CR | Three ECUs (`0x100`, `0x200`, `0x10000001`) contend simultaneously every 10 ms on a 500 kbps bus |
| `CanFdMixedRate` | CAN FD + Bit Rate Switch (`FBFF`, `BRS=1`) | 64-byte payloads at 500 kbps arbitration / 2 Mbps data phase every 5 ms |
| `CanXlHighPayload` | CAN XL high-payload backbone | 2048-byte payloads at 500 kbps / 10 Mbps with `vcid=0x2A`, `sdt=0x03`, `af=0x11223344` |
| `ErrorConfinementAndBusOff` | Clause 8.1.4 fault confinement & recovery | 32 scheduled TX errors push `powertrainEcu` through Error Passive → Bus-Off → recovery while `bodyEcu` keeps communicating |
| `IsoTpDiagnostics` | ISO 15765-2 over CAN FD + SocketCAN PCAP | 512-byte diagnostic transfer (`0x7E0`/`0x7E8`, `BS=4`, `STmin=2 ms`) recorded by `bodyEcu` to `results/isotp_diag.pcap` |

Run any example configuration in Cmdenv or interactively in Qtenv:

```bash
cd examples/can
inet -u Cmdenv -c ClassicalCanArbitration
inet -u Qtenv  -c IsoTpDiagnostics
```

---

### 6. Showcases, Qtenv Captures & Performance Results

Seven dedicated showcases under [showcases/can/](showcases/can/index.rst) demonstrate and benchmark the implementation end-to-end.

#### 6.1 Priority Arbitration & Frame Format Scaling (`showcases/can/arbitration`)

Five ECUs (`brakeEcu` `0x080`, `powertrainEcu` `0x100`, `bodyEcu` `0x200`, `telemetryEcu` `0x300`, and `monitorEcu`) share a 500 kbps nominal bus with exact ISO 11898-1:2024 bit stuffing.

![CanArbitrationShowcase Qtenv topology](showcases/can/arbitration/doc/media/topology.png)

*Qtenv capture of `CanArbitrationShowcase` showing four contending ECUs, the 120 Ω-terminated CAN bus, and the passive bus monitor.*

##### Contended CSMA/CR Arbitration (`PriorityArbitration`, 0.2 s run at 500 kbps)

| ECU | CAN ID | Period | Frames Sent | Arbitration Losses | Mean / Max Queueing Delay |
| :--- | :---: | :---: | :---: | :---: | :---: |
| `brakeEcu` | `0x080` | 2.0 ms | 100 | 0 | 0 µs / 0 µs |
| `powertrainEcu` | `0x100` | 2.0 ms | 100 | 100 | 226 µs / 226 µs |
| `bodyEcu` | `0x200` | 1.0 ms | 199 | 300 | 292 µs / 452 µs |
| `telemetryEcu` | `0x300` | 0.5 ms | 398 | 399 | 381 µs / 678 µs |

![Priority arbitration counts and queueing delays](showcases/can/arbitration/doc/media/arbitration_priority.png)

##### Payload Goodput Scaling Across CAN Generations

Keeping nominal arbitration fixed at 500 kbps while scaling payload size and data-phase bitrate delivers a **31.8×** goodput increase:

| Configuration | Format & Data Rate | Payload | Frames Received | Achieved Goodput | Speedup |
| :--- | :--- | :---: | :---: | :---: | :---: |
| `FormatClassical` | `CBFF` @ 500 kbps | 8 B | 796 | 256 kbps | 1.0× |
| `FormatCanFdNoBrs` | `FBFF` @ 500 kbps (`BRS=0`) | 64 B | 159 | 409 kbps | 1.6× |
| `FormatCanFdBrs` | `FBFF` @ 500k / 2 Mbps (`BRS=1`) | 64 B | 497 | 1.28 Mbps | 5.0× |
| `FormatCanXl` | `CAN XL` @ 500k / 10 Mbps | 2048 B | 99 | 8.15 Mbps | **31.8×** |

![Payload goodput scaling across Classical CAN, CAN FD, and CAN XL](showcases/can/arbitration/doc/media/format_throughput.png)

---

#### 6.2 Error Confinement & Bus-Off Recovery (`showcases/can/errorconfinement`)

Three ECUs (`faultyEcu`, `healthyEcu`, and `observerEcu`) validate ISO 11898-1:2024 Clause 8.1.4 TEC/REC dynamics.

![CanErrorConfinementShowcase Qtenv topology](showcases/can/errorconfinement/doc/media/topology.png)

*Qtenv capture of `CanErrorConfinementShowcase` with the faulty transmitter (`0x100`), healthy peer (`0x200`/`0x222`), and REC observer.*

- **`BusOffIsolationAndRecovery`:** 32 injected TX errors drive `faultyEcu` through Error Passive (`TEC = 128`) into Bus-Off (`TEC > 255`). While isolated, `healthyEcu` continues delivering all 15 scheduled frames uninterrupted. After observing 128 × 11 recessive bits (**3.64 ms** under active peer traffic), `faultyEcu` resets `TEC = 0`, returns to Error Active, and resumes transmitting.
- **`ErrorPassiveRecovery`:** 16 injected TX errors push a CAN FD transmitter to `TEC = 128` (`ESI = 1`) while `observerEcu`'s `REC` reaches `16`. Subsequent error-free frames decrement both counters by `-1` per frame.

![TEC and REC evolution through Error Passive and Bus-Off recovery](showcases/can/errorconfinement/doc/media/tec_error_state.png)

---

#### 6.3 Mixed-Workload Coexistence & Non-Preemptive Blocking (`showcases/can/coexistence`)

Because CAN frame transmission is **non-preemptive**, a high-priority safety loop (`ID 0x080`, 1 ms period) must wait for any lower-priority frame already on the wire to finish.

![CanCoexistenceShowcase Qtenv topology](showcases/can/coexistence/doc/media/topology.png)

*Qtenv capture of `CanCoexistenceShowcase` mixing a 1 ms safety ECU (`0x080`), ISO-TP diagnostic endpoints, a 2048 B CAN XL bulk sender, and a PCAP monitor.*

| Configuration | Background Workload | Mean Blocking on `0x080` | Max Blocking on `0x080` |
| :--- | :--- | :---: | :---: |
| `ControlAlone` | None (baseline) | 0 µs | 0 µs |
| `ControlWithIsoTpClassical` | 1024 B ISO-TP (`CBFF` 8 B @ 500 kbps) | 39 µs | 222 µs |
| `ControlWithIsoTpCanFd` | 1024 B ISO-TP (`FBFF` 64 B @ 2 Mbps) | 95 µs | 336 µs |
| `ControlWithCanXlBulk` | 2048 B CAN XL bulk (@ 10 Mbps) | 645 µs | **1783 µs** |

Mixing 2048-byte CAN XL bulk frames onto the same bus introduces up to **1.78 ms** of non-preemptive blocking—exceeding the 1 ms safety control period despite `0x080` having strictly higher arbitration priority.

![Non-preemptive blocking delay on 0x080 across background workloads](showcases/can/coexistence/doc/media/coexistence_blocking.png)

---

#### 6.4 CAN XL Virtual Channels & Hardware Acceptance Filtering (`showcases/can/filtering`)

A central `gatewayEcu` transmits 190 frames (117,920 payload bytes) across three CAN XL virtual channels (`VCID 0x10`, `0x20`, `0x30`) and one legacy Classical CAN stream (`ID 0x110`). Each domain ECU configures `can[0].mac.acceptanceFilter` to discard unrelated traffic in the MAC before upper-layer dispatch.

![CanFilteringShowcase Qtenv topology](showcases/can/filtering/doc/media/topology.png)

*Qtenv capture of `CanFilteringShowcase` showing the central gateway and four domain ECUs with VCID/AF and legacy ID filters.*

| ECU | `acceptanceFilter` Rule | MAC RX | App RX | MAC Dropped | App Payload |
| :--- | :--- | :---: | :---: | :---: | :---: |
| `adasEcu` | `0x0/0x0@0x10/0xFF:0xA1000000/0xFF000000` | 190 | 50 | 140 (73.7%) | 25.0 KiB |
| `powertrainEcu` | `0x0/0x0@0x20/0xFF:0xB2000000/0xFF000000` | 190 | 40 | 150 (78.9%) | 10.0 KiB |
| `infotainmentEcu` | `0x0/0x0@0x30/0xFF:0xC3000000/0xFF000000` | 190 | 80 | 110 (57.9%) | 80.0 KiB |
| `legacyEcu` | `0x110/0x7FF` | 190 | 20 | 170 (**89.5%**) | **160 B** (99.86% cut) |

![Per-ECU frame isolation and payload reduction from hardware acceptance filtering](showcases/can/filtering/doc/media/filtering_isolation.png)

---

#### 6.5 Bit-Stuffing Sensitivity & Worst-Case Timing (`showcases/can/bitstuffing`)

Sweeping `CanPhy.stuffingMode` (`none`, `exact` with `0xAA` vs. `0x00`, and `worst-case`) across all three protocol generations highlights why CAN XL replaces dynamic stuffing with fixed stuff bits in its data phase:

| Format | `none` | `exact` (`0xAA`) | `exact` (`0x00`) | `worst-case` |
| :--- | :---: | :---: | :---: | :---: |
| Classical CAN (8 B @ 500 kbps) | 216 µs | 220 µs (+1.9%) | 246 µs (+13.9%) | 264 µs (+22.2%) |
| CAN FD + BRS (64 B @ 500k / 2 Mbps) | 328 µs | 333 µs (+1.5%) | 383 µs (+16.8%) | 401 µs (+22.3%) |
| CAN XL (2048 B @ 500k / 10 Mbps) | 1873 µs | 1877 µs (+0.2%) | 1877 µs (+0.2%) | 1881 µs (+0.4%) |

CAN XL exhibits **0.0% payload-dependent timing variation** (`1877 µs` for both `0xAA` and `0x00`), whereas Classical CAN and CAN FD fluctuate by up to **+22.3%**.

![Bit-stuffing overhead and absolute wire durations across CAN generations](showcases/can/bitstuffing/doc/media/bitstuffing_overhead.png)

---

#### 6.6 ISO-TP (ISO 15765-2) Diagnostics (`showcases/can/isotp`)

`diagTester` (`0x7E0`) transfers a 256-byte diagnostic SDU to `engineEcu` (`0x7E8`, `BS = 4`, `STmin = 2 ms`) while `busSniffer` writes standard SocketCAN DLT 227 PCAP traces.

![CanIsoTpShowcase Qtenv topology](showcases/can/isotp/doc/media/topology.png)

*Qtenv capture of `CanIsoTpShowcase` with OBD-II diagnostic tester, engine ECU, and SocketCAN PCAP sniffer.*

| Metric (256 B SDU, `BS = 4`, `STmin = 2 ms`) | Classical CAN (`txDl = 8 B`) | CAN FD + BRS (`txDl = 64 B`) | Improvement |
| :--- | :---: | :---: | :---: |
| First Frame (FF) | 1 (6 B data) | 1 (62 B data) | — |
| Consecutive Frames (CF) | 36 | 4 | **9.0× fewer** |
| Flow Control (FC) frames | 9 | 1 | **9.0× fewer** |
| Total CAN frames on wire | 46 | 6 | **7.7× fewer** |
| Total wire transfer time | 58.09 ms | 6.22 ms | **9.3× faster** |

Standard `tshark` dissects the captured `LINKTYPE_CAN_SOCKETCAN` frames directly:

```text
1   0.000000  →  CANFD 72 ID: 2016 (0x7e0), Length: 64   # FF (62 B data)
2   0.000113  →  CANFD 72 ID: 2024 (0x7e8), Length: 8    # FC (CTS, BS=4, STmin=2ms)
3   0.000452  →  CANFD 72 ID: 2016 (0x7e0), Length: 64   # CF #1 (63 B data)
4   0.002446  →  CANFD 72 ID: 2016 (0x7e0), Length: 64   # CF #2 (63 B data)
5   0.004446  →  CANFD 72 ID: 2016 (0x7e0), Length: 64   # CF #3 (63 B data)
6   0.006220  →  CANFD 72 ID: 2016 (0x7e0), Length: 8    # CF #4 (5 B data, padded to 8 B)
```

---

#### 6.7 On-Demand RTR Polling & MAC One-Shot Mode (`showcases/can/rtroneshot`)

The showcase compares on-demand Remote Transmission Requests with periodic streaming. Its contention configurations illustrate that both controller modes re-arbitrate after losing arbitration. `oneShotMode` sets the retry limit to zero after an unsuccessful transmission. [Showcase](showcases/can/rtroneshot/doc/index.rst)

---

### 7. Verification & Current Scope Notes

- **Automated test coverage:** Protocol compliance suites live under [tests/protocol/can/](tests/protocol/can/) (Classical CAN, CAN FD DLC/ESI/BRS, CAN XL payload/VCID/priority, `CanApp` features, error confinement) alongside module tests [tests/module/can_lifecycle.test](tests/module/can_lifecycle.test) and [tests/module/can_pcap_socketcan.test](tests/module/can_pcap_socketcan.test).
- **Known bounded limitations** (documented in [doc/project/design/can-anatomy.md](doc/project/design/can-anatomy.md)):
  1. `CanErrorInd` is declared in `CanTag.msg`, while runtime error state and counters are currently exposed via `simsignal_t` (`canErrorStateChanged`, `canTecChanged`, `canRecChanged`).
  2. `CanPhy` and `CanBus` do not implement `ILifecycle` directly; bus withdrawal/rejoin is driven by `CanMac`.
  3. `CanFrameHeader.headerCrc` and `crc` remain `0` on packets (SocketCAN DLT 227 does not carry wire CRCs), while `CanBitTiming::buildFrameBitstream` computes CRCs during exact bitstream/stuffing timing.

## FlexRay in INET

FlexRay gives electronic control units (ECUs) a repeating schedule for exchanging data. In INET, each ECU runs that schedule on its own oscillator and uses received frames to align its cycle with the cluster. A control value can have a fixed slot every cycle. Less frequent traffic can use the dynamic segment, where activity on one channel can delay later slots on that channel. The model covers distributed time-triggered synchronization (TT-D), wakeup and coldstart, and digital signaling at a nominal 10 Mbit/s over passive buses and active stars. Its scope is the digital behavior of the FlexRay Consortium v3.0.1 profile. Electrical waveforms, cascaded stars, and wakeup during normal operation are outside the modeled profile. [Standards profile](doc/project/evidence/protocol/flexray/standards.md)

### Architecture

A `FlexRayNode` contains a message dispatcher, an interface table, a local oscillator-based clock, and an optional host. Its `FlexRayInterface` contains one controller and one PHY per enabled channel. In the mixed cluster below, all three ECUs attach to the same passive bus on A and the same active star on B. The shared XML configuration supplies cycle geometry, channel assignments, key slots, and transmit buffer entries. Each controller reads that configuration at initialization and runs its own schedule. [Node wiring](src/inet/node/flexray/FlexRayNode.ned) · [Interface wiring](src/inet/linklayer/flexray/FlexRayInterface.ned) · [Architecture reference](doc/project/design/flexray-model-architecture.md)

```mermaid
flowchart LR
    Config["Cluster XML schedule"]
    subgraph ECU["One FlexRayNode"]
        Host["Host"] <--> Dispatch["Message dispatcher"]
        Dispatch <--> Controller["FlexRayController"]
        Clock["Local oscillator clock"] -.-> Controller
        Clock -.-> A["PHY A"]
        Clock -.-> B["PHY B"]
        Controller <--> A
        Controller <--> B
    end
    Config -.-> Controller
    A <-->|"A"| Bus["Passive bus and WireJunction taps"]
    B <-->|"B"| Star["Active star"]
```

#### Class diagram

The controller owns the local cycle, host buffers, slot snapshots, and clock correction. The PHY owns the driver, wire activity, and in-flight receptions for one channel. It times encoded bits using the same oscillator that the controller uses to schedule MAC boundaries. The star selects ingress signals and forwards them to its other enabled branches. The diagram shows C++ relationships at those boundaries. Diamonds mark owned state, arrows mark references, and dashed lines mark message paths. [Controller header](src/inet/linklayer/flexray/FlexRayController.h) · [PHY header](src/inet/physicallayer/wired/flexray/FlexRayPhy.h) · [Star header](src/inet/physicallayer/wired/flexray/FlexRayActiveStar.h)

```mermaid
classDiagram
    direction TB
    class Slot {
        version
        frameSent
    }
    class TransmitBuffer {
        payload
        version
        valid
    }
    FlexRayController --> FlexRayClusterConfiguration : reads schedule
    FlexRayController *-- FlexRayClockCorrection
    FlexRayController *-- "2" Slot
    FlexRayController *-- "0..*" TransmitBuffer
    Slot --> "0..1" TransmitBuffer : selected buffer
    FlexRayController .. FlexRayPhy : commands and observations
    FlexRayPhy *-- FlexRayWakeupDetector
    FlexRayActiveStar *-- "0..*" FlexRayWakeupDetector : branch detectors
    FlexRayPhy .. FlexRayActiveStar : star connection
    FlexRayPhy .. WireJunction : passive connection
```

### From wakeup to a delivered payload

1. **Wake the line.** The initiating host selects a channel and requests wakeup. The controller listens and can emit a wakeup pattern. A sleeping PHY reports remote wakeup so its host can enable that driver. A sleeping active star first detects the pattern and wakes, then forwards the remaining activity. In the mixed example the host wakes B, waits for `READY`, and selects A for the second wakeup. [Wakeup control](src/inet/linklayer/flexray/FlexRayControllerWakeup.cc) · [Demo host](src/inet/applications/flexray/FlexRayDemoApp.cc)
2. **Establish the schedule.** After the host issues `RUN`, a permitted coldstarter that finds an idle channel can send a collision avoidance symbol (CAS) and start a local cycle. It sends startup/sync frames in its key slot. An integrating ECU uses an even/odd startup frame pair to initialize timing and checks the required startup identities before joining. Redundant copies of one key-slot frame count as one identity. [Startup control](src/inet/linklayer/flexray/FlexRayControllerStartup.cc)
3. **Send and receive in slots.** A host writes a payload with a `FlexRayReq` tag identifying its configured buffer. The controller snapshots the buffer at slot start and starts transmission at the action point inside that slot. It assembles a five-byte header, the payload and any padding, and a three-byte CRC trailer. The PHY encodes the frame and sends a `FlexRayWireSignal`. The receiving PHY decodes it and reports it to its controller. After slot and frame validation, the receiving controller delivers a non-null payload with `FlexRayInd` identifying the observed slot, cycle, and channel. A dual-channel frame can yield one indication per channel. [Frame path](doc/project/design/flexray-anatomy.md#follow-a-static-payload)
4. **Keep the clocks aligned.** The controller compares eligible sync-frame receive timestamps with its own expected action points after compensating for delays. At network idle start it computes offset and, in odd cycles, rate corrections. The offset is applied near the end of the odd cycle, and the new rate is used from the next even cycle. These terms move the MAC schedule. The oscillator continues to determine PHY bit timing. [Clock correction](src/inet/linklayer/flexray/FlexRayControllerSync.cc)

```mermaid
%%{init: {"sequence": {"actorMargin": 25, "width": 120, "mirrorActors": false}}}%%
sequenceDiagram
    participant H as Sending host
    participant C as Sending controller
    participant P as Sending PHY A
    participant R as Receiving PHY A
    participant D as Receiving controller
    participant E as Receiving host
    H->>C: Write slot 3 on A
    Note over C: At slot start,<br/>snapshot and pad to 16 B
    C->>P: Send at action point
    P->>R: Encoded activity on A
    R->>D: Report decoded frame
    D->>E: Deliver FlexRayInd<br/>at slot end
```

#### Reading the schedule

In the example cluster a nominal 5 ms cycle has **85 static slots × 35 µs**, then **219 dynamic minislots × 9 µs**, a **40 µs symbol window**, and **14 µs of network idle time**. Both action points are four nominal 1 µs macroticks into the slot or minislot. The example uses key slots 1 and 2 for startup and synchronization, and slot 3 for the periodic two-byte host value. The static slot can send a null frame when its buffer has no valid data. [Example schedule](examples/flexray/README.md)

The dynamic scheduler tracks slot ID and minislot position independently on A and B. An empty slot takes one minislot. Occupying slot 86 on A uses additional minislots on A, so ECU 1 reaches its A and B slot 87 buffers at different times in the same cycle. The controller also enforces a transmit cutoff so an overlong transmission can be shortened before it overruns its allowed window. [Dynamic controller](src/inet/linklayer/flexray/FlexRayControllerDynamic.cc)

### Runnable examples and showcases

The three example configurations each run a three-ECU cluster for 240 ms. Two ECUs can coldstart the cluster and the third integrates. All three examples completed in the same debug environment used for the charts below. Enable the `FlexRay` and `FlexRayExamples` build features. From `examples/flexray`, run `inet --debug -u Qtenv -c MixedDualChannel -r 0` to see the two paths together. [Example configurations](examples/flexray/README.md)

| Example | Medium and traffic |
| --- | --- |
| `PassiveBus` | Channel A connects three taps on a linear bus. The initiating ECU wakes A. |
| `ActiveStar` | Channel A uses a sleeping active star. Peer drivers wake after the star starts forwarding. |
| `MixedDualChannel` | A uses the bus and B uses the star. The host wakes B, then A. Slot 86 carries traffic on A, and slot 87 carries traffic on both channels. |

The showcases use short comparisons to isolate individual behaviors. The charts below come from fresh debug simulations of all ten configurations, run 0, seed set 0, on INET `6eb3fecf0d` and OMNeT++ `6.4.0aipre2`. Each configuration contributes one run, with no warm-up configured. The samples show the timing of the supplied clusters. [Showcase index](showcases/flexray/index.rst) · [Result selection and plotting code](showcases/flexray/analyze.py)

#### Wakeup through a passive bus or star

In the 24 ms `PassiveWakeup`, `StarWakeup`, and `SequentialWakeup` runs, the time from the sender entering wakeup send to peer detection is about **34 µs** on the bus and **154 µs** through the sleeping star. The sequential run shows that same behavior on B, then A. Host `RUN` is scheduled beyond the observation window. [Wakeup showcase](showcases/flexray/wakeup/doc/index.rst)

![Peer wakeup and sender completion relative to wakeup transmission](showcases/flexray/implementation-summary/wakeup.png)

#### Startup and late integration

In `ClusterStartup`, the leading and following coldstarters enter normal active at **52.045 ms** and **57.045 ms**, and ECU 2 joins at **62.046 ms**. Moving ECU 2's `RUN` to 100 ms in `LateIntegration` moves its normal-active transition to **132.052 ms**. With the second coldstarter held back in `SingleColdstarter`, four attempts occur and none of the ECUs reaches normal active within the **140 ms** run. [Startup showcase](showcases/flexray/startup/doc/index.rst)

![RUN commands, normal-active transitions, first slot 3 delivery, and coldstart attempts](showcases/flexray/implementation-summary/startup.png)

#### Clock alignment with oscillator drift

For each cycle count from 24 through 39, take the latest minus the earliest recorded cycle start among the three controllers. In the 240 ms `NominalClocks` run the spread is **0.025 µs**. With −100, +100, and 0 ppm oscillators in `OscillatorDrift`, it ranges from **0.136 to 0.237 µs**. Both configurations use clock correction. [Synchronization showcase](showcases/flexray/synchronization/doc/index.rst)

![Cycle-start spread for nominal and drifting oscillators](showcases/flexray/implementation-summary/synchronization.png)

#### Dynamic scheduling on A and B

In the 100 ms `EarlierSlotEmpty` and `EarlierSlotOccupied` runs, use ECU 0's cycle 8 start as the time origin. The left panel shows static slot 3 starting **74.007 µs** into the cycle in both cases. The right panel follows slot 87 from transmission start at ECU 1 to delivery at ECU 2. Occupying slot 86 delays slot 87 on A by **26.997 µs** at transmission and **27.000 µs** at delivery. Both timestamps on B stay fixed. [Scheduling showcase](showcases/flexray/scheduling/doc/index.rst)

![Static slot 3 and dynamic slot 87 timing when slot 86 on A is empty or occupied](showcases/flexray/implementation-summary/scheduling.png)

### Qtenv captures

**Mixed topology and a dynamic frame.** Run `EarlierSlotOccupied` from `showcases/flexray/scheduling` and use **Simulate → Run Until** with `76.095ms`. The blue passive bus runs below the ECUs, and the green branches converge at `starB`. The message log highlights the A copy forwarded from `tap[2]` to ECU 2. Opening `encapsulatedPacket → data → FlexRayHeader` shows frame ID **87**, cycle **8**, and **one payload word**. This view observes a wire transmission. The host delivery in the scheduling chart comes from the receiver's `receivedOnA` vector.

![Qtenv mixed-channel topology with the slot 87 frame and its header open](showcases/flexray/implementation-summary/qtenv-mixed-slot87.png)

**A joining ECU in normal operation.** Run `ClusterStartup` from `showcases/flexray/startup`, use **Run Until** with `62.152ms`, and select `node[2].flexray.controller` in the object tree. The watched values show `NORMAL_ACTIVE`, cycle 8, and static slot 4, just after the host's first slot 3 reception. The startup chart uses that host event and the recorded `controllerState` transition.

![Qtenv passive-bus cluster showing the third ECU's controller state after integration](showcases/flexray/implementation-summary/qtenv-startup-controller.png)

### Reproduce the charts

Set up the matching OMNeT++ and INET environments, then run this from the INET root. The existing analyzer reads the result vectors through `omnetpp.scave.results`, checks that each configuration contributes exactly one run with the expected run and seed, and writes four PNGs. It uses host and controller state events for wakeup and startup, controller cycle starts for synchronization, and PHY transmission starts and host deliveries for scheduling. [Analyzer](showcases/flexray/analyze.py)

```bash
result_dir=$(mktemp -d)
run_study() {
    local study=$1 config
    shift
    mkdir -p "$result_dir/$study"
    (
        cd "showcases/flexray/$study" || exit
        for config in "$@"; do
            inet --debug -u Cmdenv -c "$config" -r 0 \
                --result-dir="$result_dir/$study" --cmdenv-express-mode=true || exit
        done
    )
}

run_study wakeup PassiveWakeup StarWakeup SequentialWakeup &&
run_study startup ClusterStartup LateIntegration SingleColdstarter &&
run_study synchronization OscillatorDrift NominalClocks &&
run_study scheduling EarlierSlotEmpty EarlierSlotOccupied &&
python3 showcases/flexray/analyze.py all --results "$result_dir" --output "$result_dir/figures"
```

For implementation details, see [FlexRay anatomy](doc/project/design/flexray-anatomy.md), [model architecture](doc/project/design/flexray-model-architecture.md), and the [protocol verification record](doc/project/evidence/protocol/flexray/verification.md).
