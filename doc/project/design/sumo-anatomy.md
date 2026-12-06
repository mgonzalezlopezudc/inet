# What the SUMO integration is made of

> **Kind:** design · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [node anatomy](node-anatomy.md), [SUMO mobility in the user guide](../../src/users-guide/ch-mobility.rst)

Eclipse SUMO simulates the road traffic. INET simulates wireless communication for the vehicles and pedestrians that the scenario equips with radios. INET reads the traffic state in snapshots, each describing a single simulation time. `SumoMobility` exposes the sampled vehicle position and orientation to the antenna. `SumoPedestrianMobility` does the same for an on-foot person. INET applications can also request vehicle speed, vehicle route, or signal phase changes. [Model architecture](sumo-model-architecture.md)

In the crossing showcase, `walker` can appear as an unbound canvas marker or as a dynamically created Wi-Fi host. The pedestrian host sends one UDP beacon to a fixed roadside receiver. SUMO still determines when `walker` stops, crosses, and arrives. [Crossing showcase](../../../showcases/mobility/sumo/doc/index.rst)

## A car passing a roadside unit

In the roadside showcase, `SumoNodeManager` creates a Wi-Fi host when a car first appears in the snapshot. Its application sends a UDP broadcast 50 ms after creation and every 500 ms thereafter. As the car moves, the distances between the antennas change. INET uses those positions to model propagation and decide which broadcasts the fixed roadside unit receives. [Roadside network](../../../showcases/mobility/sumo/roadside/SumoRoadsideTelemetry.ned) · [Roadside configuration](../../../showcases/mobility/sumo/roadside/common.ini) · [Showcase guide](../../../showcases/mobility/sumo/doc/index.rst)

```mermaid
flowchart TD
    Traffic["Eclipse SUMO road traffic"] -->|"Vehicle samples via SumoSession"| Manager["SumoScenarioManager"]
    Manager -->|"stepCompleted signal"| Nodes["SumoNodeManager"]
    Nodes -->|"Creates host"| Car
    Manager -->|"Updates pose"| Mobility
    subgraph Car["INET host for the car"]
        Mobility["SumoMobility"] -->|"Antenna pose"| Radio["Wi-Fi radio"]
        App["UDP telemetry app"] -->|"Through the packet stack"| Radio
    end
    Radio -->|"Wi-Fi through the INET radio medium"| Receiver["Fixed roadside unit"]
```

## The live components

`SumoScenarioManager` owns the selected session adapter, as shown by the filled diamond. The association with `SumoMobility` represents a lookup by vehicle ID. For example, the basic showcase binds the host `lead` to the SUMO vehicle whose ID is `lead`. The antenna reads that binding's pose through the same mobility interface it would use with other models. [Manager declaration](../../../src/inet/mobility/sumo/SumoScenarioManager.h) · [Mobility declaration](../../../src/inet/mobility/sumo/SumoMobility.h) · [Basic configuration](../../../showcases/mobility/sumo/basic/omnetpp.ini)

```mermaid
classDiagram
    direction TB
    class SumoSession {
        <<abstract>>
    }
    SumoSession <|-- SumoTraCISession
    SumoSession <|-- SumoEmbeddedSession
    SumoScenarioManager *-- "0..1" SumoSession : session
    SumoScenarioManager -- "0..*" SumoMobility : binds by vehicle ID
    SumoNodeManager --> SumoScenarioManager : subscribes to stepCompleted
    MobilityBase <|-- SumoMobility
    UdpSink <|-- SumoHazardWarningApp
    SumoHazardWarningApp --> SumoMobility : requests speed changes
```

| Part | Place in the model |
| --- | --- |
| `SumoScenarioManager` | Advances SUMO and publishes the latest traffic snapshot, including configured signal and detector data. It queues commands for submission after a traffic step. [NED](../../../src/inet/mobility/sumo/SumoScenarioManager.ned) · [Snapshot definition](../../../src/inet/mobility/sumo/SumoScenarioManager.h) |
| `SumoSession` | The C++ interface the manager uses to run SUMO, make observations, and apply commands. `SumoTraCISession` starts a headless child and connects over SUMO's Traffic Control Interface (TraCI). `SumoEmbeddedSession` runs SUMO in the INET process through `libsumo`. Both adapters share the vehicle sampling code. [Session interface](../../../src/inet/mobility/sumo/SumoSession.h) · [TraCI adapter](../../../src/inet/mobility/sumo/SumoTraCISession.cc) · [Embedded adapter](../../../src/inet/mobility/sumo/embedded/SumoEmbeddedSession.cc) · [Shared sampler](../../../src/inet/mobility/sumo/SumoObservationReader.h) |
| `SumoMobility` | Finds the manager through `sumoManagerModule` and registers under `vehicleId`. The antenna reads pose through `IMobility`. Applications can query the sampled approach and request a speed change or detour for the bound vehicle. [NED](../../../src/inet/mobility/sumo/SumoMobility.ned) · [C++](../../../src/inet/mobility/sumo/SumoMobility.cc) |
| `SumoNodeManager` | The optional module that creates and removes hosts in its parent's `vehicle[]` array. The configured `hostType` supplies each host's applications and network interfaces. [NED](../../../src/inet/node/sumo/SumoNodeManager.ned) · [C++](../../../src/inet/node/sumo/SumoNodeManager.cc) |
| `SumoHazardWarningApp` | A showcase application that receives UDP on the configured warning port. With `respondToWarning` enabled, it asks the host's `SumoMobility` to request `warningSpeed` from SUMO. [Application](../../../src/inet/applications/sumo/SumoHazardWarningApp.cc) · [Hazard-warning configuration](../../../showcases/mobility/sumo/hazardwarning/omnetpp.ini) |

`SumoTraCI` enables the live integration with the TraCI backend. The optional `SumoEmbedded` feature adds the in-process backend, which a scenario can select with `backend = "embedded"`. `SumoShowcases` adds the live scenarios, their hazard application and live overlays. The road-only viewer works with the default build. [Feature definitions](../../../.oppfeatures) · [Installation and backend selection](../../src/users-guide/ch-mobility.rst)

## How a vehicle gets an INET host

| Example | How it gets a host | What appears in INET |
| --- | --- | --- |
| `lead` and `follow` in the basic showcase | NED declares the two `AdhocHost` modules. The INI configuration gives each `SumoMobility` its SUMO ID. | The hosts exist from initialization and use their configured positions until the first sample. [Basic network](../../../showcases/mobility/sumo/basic/SumoVehicles.ned) · [Configuration](../../../showcases/mobility/sumo/basic/omnetpp.ini) |
| A car in the dynamic or roadside showcase | `SumoNodeManager` creates a host from `hostType` when that car first has an active sample. | The new host starts at the sampled pose and is removed when the car arrives. The showcase host configures its own IPv4 address during initialization through `HostAutoConfigurator`. [Dynamic network](../../../showcases/mobility/sumo/dynamic/SumoDynamicVehicles.ned) · [Host type](../../../showcases/mobility/sumo/dynamic/SumoAdhocHost.ned) |
| `background` in `BackgroundTraffic` | SUMO simulates a third car without a corresponding INET host. | Qtenv can show a moving marker. The vehicle has no INET antenna or applications. [Background route](../../../showcases/mobility/sumo/basic/background.rou.xml) · [Configuration](../../../showcases/mobility/sumo/basic/omnetpp.ini) |

A dynamic `hostType` accepts the parameters `vehicleId` and `sumoManagerModule` and contains a `SumoMobility` submodule named `mobility`. The node manager supplies both parameters before building and initializing the host. [Host construction and removal](../../../src/inet/node/sumo/SumoNodeManager.cc)

## Road geometry, live overlays and buildings

The road file supplies the geometry for the canvas. Live overlay data comes from the current snapshot. Buildings affect packet reception when the scenario loads their converted footprints into the physical environment and configures an obstacle-loss model.

```mermaid
flowchart LR
    Net["SUMO network XML"] -->|"Lane and junction shapes"| Roads["Road network overlay"]
    Net -->|"Controlled movement and linkIndex"| Signals["Traffic light overlay"]
    Snapshot["Live traffic snapshot"] -->|"Controller state strings"| Signals
    Snapshot -->|"Positions of vehicles without a binding"| Vehicles["Vehicle marker overlay"]
    Footprints["SUMO building polygons"] -->|"Offline conversion"| Environment["INET physical environment"]
    Environment -->|"Building cuboids"| ObstacleLoss["Obstacle loss"]
```

- `SumoRoadNetworkCanvasVisualizer` reads the road file through `SumoRoadGeometry` and projects lane centerlines and junction outlines onto the canvas. It runs in the standalone [road viewer](../../../showcases/mobility/sumo/roads/SumoRoadViewer.ned) as well as in live scenarios. [Road visualizer](../../../src/inet/visualizer/canvas/sumo/SumoRoadNetworkCanvasVisualizer.cc) · [Geometry reader](../../../src/inet/visualizer/canvas/sumo/SumoRoadGeometry.cc)
- `SumoTrafficCanvasVisualizer` shows a marker while a vehicle has an active sample and no mobility binding. The canvas refresh removes the marker when the vehicle leaves or gets a binding. In the crossing showcase, INET draws vehicle markers and arrows for the controlled crossings. Pedestrian positions are visible in SUMO-GUI. [Vehicle visualizer](../../../src/inet/visualizer/canvas/sumo/traffic/SumoTrafficCanvasVisualizer.cc) · [Signalized crossing](../../../showcases/mobility/sumo/doc/index.rst)
- `SumoTrafficLightCanvasVisualizer` uses each movement's `linkIndex` from the road XML as a zero-based index into the latest controller state string. In the traffic-light showcase, `Gr` colors the arrow from `southIn` to `eastOut` green because it uses index `0`. The two movements from `westIn` share index `1` and both are red. The same mapping applies to controlled pedestrian movements. [Signal visualizer](../../../src/inet/visualizer/canvas/sumo/traffic/SumoTrafficLightCanvasVisualizer.cc) · [Two-index road network](../../../showcases/mobility/sumo/trafficlights/roads.net.xml)
- A building can affect the radio through `PhysicalEnvironment`. The offline converter turns selected axis-aligned Cartesian rectangles into cuboids with a specified height and material. In the building-shadow showcase, `IdealObstacleLoss` blocks the path when the line between the car's antenna and the roadside antenna intersects the warehouse cuboid. [Building converter](../../../showcases/wireless/sumobuildings/convert-buildings.py) · [Building-shadow configuration](../../../showcases/mobility/sumo/shadowing/omnetpp.ini)

**Hiding signal arrows and collecting signal states are independent settings.** The crossing showcase's `NoSignalOverlay` hides the arrows through `displaySignals = false` and continues collecting states for `crossing`. The traffic-light showcase's configuration of the same name also clears `trafficLightIds`, so the manager stops collecting the states. SUMO runs its traffic-light programs in both cases. [Crossing configuration](../../../showcases/mobility/sumo/crossing/omnetpp.ini) · [Traffic-light configuration](../../../showcases/mobility/sumo/trafficlights/omnetpp.ini)

Start with the [showcase guide](../../../showcases/mobility/sumo/doc/index.rst) for runnable examples and the [SUMO checks](../../../tests/misc/sumo/README.md) for trace comparisons.
