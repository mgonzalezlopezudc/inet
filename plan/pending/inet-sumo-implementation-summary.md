# INET and SUMO implementation

> **Kind:** reference · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [SUMO anatomy](../../doc/project/design/sumo-anatomy.md), [SUMO model architecture](../../doc/project/design/sumo-model-architecture.md), [SUMO showcases](../../showcases/mobility/sumo/doc/index.rst)

Eclipse SUMO determines where vehicles and pedestrians move, when they enter and leave, and how traffic signals change. OMNeT++ schedules the co-simulation, and INET models the packets, antennas, and wireless links of the road users equipped with network hosts. A car can pass a roadside receiver and lose radio contact as it moves away. A packet it receives can also cause its application to request a speed change from SUMO. [SUMO mobility in the INET user guide](../../doc/src/users-guide/ch-mobility.rst)

## Architecture

A SUMO configuration and its routes define the traffic scenario. `SumoScenarioManager` opens one session, advances it one native SUMO step at a time, and publishes a snapshot with the new traffic state. The default `traci` backend launches a headless SUMO child process and uses TraCI over loopback. The optional `embedded` backend runs SUMO in the INET process through `libsumo`. Both backends feed the same manager and allow one active SUMO session per OMNeT++ process. [Session interface](../../src/inet/mobility/sumo/SumoSession.h) · [Session lifecycle](../../doc/project/design/sumo-model-architecture.md#host-and-session-lifetimes)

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

The snapshot holds vehicle poses and lifecycle events. Configured observations add pedestrian poses and trip events, traffic-light states and timing, lane-area detector counts, and vehicle approach data. The optional node manager creates hosts for selected road users. A scenario can also bind a predefined host directly by SUMO ID. An unequipped car or pedestrian still affects SUMO traffic and can appear as a Qtenv marker. [Snapshot and observation fields](../../src/inet/mobility/sumo/SumoScenarioManager.h) · [Equipment parameters](../../src/inet/node/sumo/SumoNodeManager.ned)

### Class diagram

The filled diamond shows session ownership. The mobility associations represent ID bindings. The node manager listens for step completion and manages the lifetimes of the hosts it creates. Radios read mobility through INET's usual interface. [Session and mobility classes](../../doc/project/design/sumo-anatomy.md#the-live-components) · [Node manager](../../src/inet/node/sumo/SumoNodeManager.h)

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

## What happens during one traffic step

With a 100 ms SUMO step, the manager updates traffic at 100 ms, 200 ms, and so on. The traffic event runs before an ordinary priority-zero event at the same timestamp. Between updates, the radio uses the last sampled pose. SUMO's Cartesian vehicle position is the center of the front bumper, and its heading is clockwise from north. INET uses that XY position at ground level and converts heading to yaw with `90° − heading`. [Clock, ordering and coordinates](../../doc/project/design/sumo-model-architecture.md#the-pose-a-packet-sees)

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

In the basic showcase, the 100 ms sample places `lead` at `(20, 10, 0)` m and `follow` at `(10, 10, 0)` m. The broadcast at 150 ms uses those poses. If the send is scheduled at 200 ms, the traffic update runs first, so `lead` transmits from `(21.5, 10, 0)` m. Sampled movement can jump across a neighbor-cache boundary. When a registered radio has discontinuous mobility, the radio medium checks candidate radios directly using its configured filters. [Basic configuration](../../showcases/mobility/sumo/basic/omnetpp.ini) · [Sampled-position behavior](../../doc/project/design/sumo-model-architecture.md#the-pose-a-packet-sees)

## How road users become network hosts

| Setup | What happens in INET |
| --- | --- |
| Predefined vehicle host | `lead` and `follow` already exist in NED. Each `SumoMobility` binds to the matching ID and starts following it at the first sample. The host holds its last pose with zero motion when the vehicle arrives. [Basic network](../../showcases/mobility/sumo/basic/SumoVehicles.ned) |
| Dynamic vehicle host | At the first active sample for a selected car, the node manager creates a host in `vehicle[]` and initializes it at that pose. It removes the host at arrival. Optional ID and initial-type filters narrow eligibility. A seeded equipment rate determines which eligible cars get hosts, independent of entry order. [Node manager implementation](../../src/inet/node/sumo/SumoNodeManager.cc) |
| Dynamic pedestrian host | A usable on-foot sample can create a host in `pedestrian[]`. Standing at a red signal keeps the host alive. A gap in usable samples removes it, and a later usable sample can create a fresh host. In the beacon showcase, `walker` broadcasts at 1.135 s from the pose sampled at 1.1 s. The receiver on channel 1 gets the packet. The channel-6 control changes delivery while preserving the traffic trace. [Pedestrian beacon walkthrough](../../showcases/mobility/sumo/doc/index.rst#pedestrian-markers-and-beacons) |

## How packets can change traffic

In `SignalAdvisory`, the roadside unit broadcasts a UDP advisory at 135 ms. The packet carries the sampled signal state and next-switch time. The equipped car, `northCar`, matches the advisory to its upcoming movement. If it is fresh and the car can reach the junction within the remaining green interval at the advised speed, the application asks for 8.0 m/s for one second. The manager sends the request after publishing the 200 ms snapshot. The documented run first shows the slower speed at 300 ms, at 8.0 m/s versus 8.52 m/s in both controls. `SignalAdvisoryNoResponse` still receives the advisory. `SignalAdvisoryNoDelivery` uses a different Wi-Fi channel. [Signal advisory walkthrough](../../showcases/mobility/sumo/doc/index.rst#signal-advisory) · [Receiver implementation](../../src/inet/applications/sumo/SumoSignalAdvisoryReceiver.cc)

```mermaid
flowchart LR
    A["135 ms<br/>Roadside unit sends advisory"] --> B["Car receives it and queues a speed request"]
    B --> C["200 ms<br/>Manager publishes snapshot, then submits request"]
    C --> D["300 ms<br/>Next snapshot shows the slower car"]
```

Speed requests and releases, route replacements, and requests to switch a controller to a phase in its SUMO program all use the same queue. A request made exactly at 200 ms waits until after the 300 ms snapshot. Before applying a route change, the manager checks that the car is still on the route's first edge. Before applying a phase change, it checks that the controller still matches the expected program and phase. A detector-driven test requests entry into yellow and lets the configured program run yellow and all-red before opposing traffic gets green. [Traffic request implementation](../../src/inet/mobility/sumo/SumoScenarioManager.cc) · [Route and phase examples](../../doc/project/design/sumo-model-architecture.md#route-and-phase-requests)

## Examples and showcases

The live showcases use the `SumoShowcases` feature on Linux. For in-process SUMO, enable `SumoEmbedded` and select `backend = "embedded"` or use the roadside `Embedded` configuration. For live 3D, enable `SumoOsgShowcases` in a Qtenv build with OpenSceneGraph. With the live features enabled and INET built and on your path, run these from the INET root. [Build and backend instructions](../../doc/src/users-guide/ch-mobility.rst) · [Showcase guide](../../showcases/mobility/sumo/doc/index.rst)

```sh
(cd showcases/mobility/sumo/basic && inet -u Cmdenv -c General)
(cd showcases/mobility/sumo/roadside && inet -u Qtenv -c General)
(cd showcases/mobility/sumo/crossing && inet -u Qtenv -c PedestrianBeacon)
```

| Showcase | What to look for |
| --- | --- |
| [Road viewer](../../showcases/mobility/sumo/roads/omnetpp.ini) and [OSG road viewer](../../showcases/visualizer/osg/sumoroads/omnetpp.ini) | Open the road XML as a 2D canvas or flat 3D road surface. These viewers run without a live SUMO session or SUMO libraries. |
| [Basic](../../showcases/mobility/sumo/basic/omnetpp.ini) and [dynamic](../../showcases/mobility/sumo/dynamic/omnetpp.ini) | Compare two predefined Wi-Fi hosts with hosts created as cars enter. In `BackgroundTraffic`, a third car appears as a marker. |
| [Roadside telemetry](../../showcases/mobility/sumo/roadside/omnetpp.ini) | Follow the cars' UDP broadcasts as they enter and leave reception range. The documented 14 s run delivers 22 of 40 broadcasts with either backend. |
| [Building shadow](../../showcases/mobility/sumo/shadowing/omnetpp.ini) and [building conversion](../../showcases/wireless/sumobuildings/README.md) | Compare `General` and `BuildingShadow`. The latter loads a warehouse cuboid into INET's physical environment. Obstacle loss cuts the documented delivery count from 22 to 12 with the same traffic and send schedule. |
| [Hazard warning](../../showcases/mobility/sumo/hazardwarning/omnetpp.ini) | `follow` sends a UDP warning and `lead` requests a lower speed. Compare with `NoResponse` to see the effect of acting on the packet. |
| [Traffic lights](../../showcases/mobility/sumo/trafficlights/README.md) and [crossing](../../showcases/mobility/sumo/crossing/omnetpp.ini) | The signal renderer matches each movement's XML `linkIndex` to the corresponding character in the sampled signal state. At the crossing, use `PedestrianMarkers` to watch `walker`, `PedestrianBeacon` for the Wi-Fi example, or `SignalAdvisory` for feedback to SUMO. |
| [3D crossing](../../showcases/mobility/sumo/osg/crossing/omnetpp.ini) | Open `PedestrianMarkers3D` or `PedestrianBeacon3D` in Qtenv and switch between the canvas and 3D scene while paused. Both views use the same poses and signal states. |

The showcase guide records the run settings and comparisons. The test notes explain how to reproduce the standalone SUMO trace checks and the INET integration checks for timing, host lifetimes, traffic commands, and wireless delivery. [Showcase observations](../../showcases/mobility/sumo/doc/index.rst) · [SUMO integration checks](../../tests/misc/sumo/README.md)
