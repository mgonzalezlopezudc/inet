# SUMO model architecture

> **Kind:** design · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [SUMO anatomy](sumo-anatomy.md), [architecture rules](../rule/architecture.md)

When a packet send and a SUMO update share a simulation timestamp, the traffic event runs before an ordinary priority-zero send. Between traffic events, radios use the poses from the latest snapshot. `SumoScenarioManager` updates those poses, notifies listeners such as the optional node manager, and sends eligible traffic requests to SUMO. [Scenario manager](../../../src/inet/mobility/sumo/SumoScenarioManager.cc)

## The pose a packet sees

In the basic showcase, the 100 ms snapshot puts `lead` at `(20, 10, 0)` m and `follow` at `(10, 10, 0)` m. Its first broadcast at 150 ms uses these positions, 10 m apart. The transmission and reception both finish before the 200 ms update. [Basic configuration](../../../showcases/mobility/sumo/basic/omnetpp.ini) · [Pose and packet trace check](../../../tests/misc/sumo/check-showcase.py)

The boundary check schedules that first send at 200 ms. The timer event publishes the 200 ms snapshot before the send event runs, even though both events have the same timestamp. The transmission starts from `lead`'s updated position of `(21.5, 10, 0)` m. [Sampled-position radio check](../../../tests/misc/sumo/check-followup-showcases.py)

```mermaid
flowchart LR
    First["100 ms<br/>Snapshot puts lead at x = 20 m"]
    First -->|"Basic showcase"| Mid["150 ms<br/>Send from x = 20 m"]
    First -->|"Boundary check"| Update["200 ms<br/>Snapshot puts lead at x = 21.5 m"]
    Update -->|"Later event at the same time"| Send["200 ms<br/>Send from x = 21.5 m"]
```

SUMO reports the center of the vehicle's front bumper. The integration uses that point in the XY plane at `z = 0`. In the basic road file the lane is already at `y = 10 m` after applying the network offset, so a car on the lane also appears at `y = 10 m` in INET. SUMO measures heading clockwise from north. INET uses yaw measured from positive X, so `SumoMobility` computes `90° - heading`. In the mobility test, a heading of `90°` and a speed of `5 m/s` give yaw `0°` and velocity `(5, 0, 0) m/s`. [Basic road XML](../../../showcases/mobility/sumo/basic/road.net.xml) · [User guide](../../src/users-guide/ch-mobility.rst) · [Pose conversion](../../../src/inet/mobility/sumo/SumoMobility.cc) · [Mobility check](../../../tests/misc/sumo/SumoMobility.test)

A position from `SumoMobility` can jump when a snapshot arrives. This matters when a neighbor cache narrows the set of radios to consider. A jump can move a radio into range before the cache refreshes. If any registered radio reports discontinuous motion, `RadioMedium` checks candidate radios directly using its configured filters. [Mobility contract](../../../src/inet/mobility/sumo/SumoMobility.h) · [Radio medium](../../../src/inet/physicallayer/wireless/common/medium/RadioMedium.cc) · [Sampled-position radio check](../../../tests/misc/sumo/check-followup-showcases.py)

## State and its owners

| State | Owner and lifetime |
| --- | --- |
| Routes, vehicle motion and signal programs | SUMO calculates how traffic evolves for the lifetime of the session. [Shared sampler](../../../src/inet/mobility/sumo/SumoObservationReader.h) |
| Connection or in-process simulation | The scenario manager owns the `SumoSession` adapter. Both backends share a guard that allows one active session per OMNeT++ process. [Session guard](../../../src/inet/mobility/sumo/SumoSession.cc) |
| Latest traffic snapshot, vehicle-to-mobility bindings and queued traffic requests | The manager replaces the snapshot each step and allows one mobility binding per SUMO vehicle ID. `getSnapshot()` returns a const reference to the current snapshot. A reader can copy it to keep a historical record. [Manager state](../../../src/inet/mobility/sumo/SumoScenarioManager.h) |
| Pose, velocity and acceleration for one INET host | Its `SumoMobility` stores the values returned to the antenna and other `IMobility` callers. [Mobility queries](../../../src/inet/mobility/sumo/SumoMobility.h) |
| Dynamically created host modules | `SumoNodeManager` tracks each created host by OMNeT++ module ID, keyed by SUMO vehicle ID. The host also has an index in `vehicle[]`, which comes from the order of creation. [Node manager](../../../src/inet/node/sumo/SumoNodeManager.cc) |
| Pedestrian poses, trip events, and bindings | With observation enabled, the scenario manager publishes pedestrian samples and person departure and arrival lists in the same snapshot as vehicle and signal data. Separate binding maps allow a person and a vehicle to share an ID string. A bound `SumoPedestrianMobility` holds the pose and velocity returned to the antenna. [Manager state](../../../src/inet/mobility/sumo/SumoScenarioManager.h) · [Pedestrian mobility](../../../src/inet/mobility/sumo/SumoPedestrianMobility.cc) |

`SumoSession::advance()` returns the backend's `SumoObservation`. Its time is a floating-point value in seconds. The manager validates that value against the scheduled event and stores the event's `simtime_t` in the published `Snapshot`. Both structs hold vehicle samples by ID. The observation includes any vehicles starting to teleport and the snapshot adds the configured signal and detector observations. [Session data types](../../../src/inet/mobility/sumo/SumoSession.h) · [Manager data types](../../../src/inet/mobility/sumo/SumoScenarioManager.h) · [Snapshot validation](../../../src/inet/mobility/sumo/SumoScenarioManager.cc)

```mermaid
classDiagram
    direction TB
    class SumoSession {
        <<abstract>>
        +advance() SumoObservation
    }
    class SumoScenarioManager {
        +getSnapshot()
    }
    class SumoObservation {
        +double time
        +departed
        +arrived
        +teleporting
    }
    class Snapshot["SumoScenarioManager::Snapshot"] {
        +simtime_t time
        +departed
        +arrived
        +trafficLights
        +trafficLightTiming
        +laneAreaCounts
    }
    class TrafficRequest["SumoScenarioManager::TrafficRequest"] {
        +requestedAt
        +command
    }
    class SumoVehicleState {
        +position
        +heading
        +speed
        +acceleration
    }
    SumoSession ..> SumoObservation : returns
    SumoScenarioManager ..> SumoObservation : validates
    SumoScenarioManager *-- "1" Snapshot : stores latest
    SumoScenarioManager *-- "0..*" TrafficRequest : queues
    SumoObservation *-- "0..*" SumoVehicleState : vehicles
    Snapshot *-- "0..*" SumoVehicleState : vehicles
```

## One traffic step

The manager requires SUMO to start at zero and use a positive, whole-millisecond step length that OMNeT++ can represent. With a 100 ms step it schedules traffic events at 100 ms, 200 ms, and so on. The timer's priority of `-1` gives it precedence over priority `0` at the same timestamp. Each `Simulation::step(0)` call advances one native SUMO step, so the manager sees departures and arrivals even for vehicles that appear only briefly. [Clock and timer](../../../src/inet/mobility/sumo/SumoScenarioManager.cc) · [Shared sampler](../../../src/inet/mobility/sumo/SumoObservationReader.h)

```mermaid
sequenceDiagram
    participant M as SumoScenarioManager
    participant S as SUMO session
    participant P as Existing mobility modules
    participant N as SumoNodeManager
    M->>S: Advance one native step and read vehicles
    S-->>M: Timed samples and vehicle events
    M->>M: Validate the observation
    M->>S: Read configured traffic lights and detectors
    S-->>M: Signal and detector observations
    M->>M: Check bounds and store snapshot
    M->>P: Update all existing bindings
    Note over P: Changed modules emit mobilityStateChanged
    Note over M: Emit stepCompleted with the snapshot time
    opt Dynamic hosts enabled
        M->>N: Invoke stepCompleted listener
        N->>M: Read the published snapshot
        N-->>M: Return after removing and creating hosts
    end
    M->>S: Submit eligible traffic requests
    Note over M: Return to the INET event loop
```

The manager rejects a clock mismatch, an invalid sample, a teleport start, or a vehicle that disappears without a corresponding arrival. For existing bindings, the sample must also satisfy the mobility module's position limits and `maxSpeed`. All of those checks run before the manager stores the snapshot or updates the poses. For example, the mobility test gives car `b` an out-of-bounds position at 300 ms. The manager rejects the whole snapshot, so car `a` keeps its position from 200 ms. [Validation code](../../../src/inet/mobility/sumo/SumoScenarioManager.cc) · [Synchronization check](../../../tests/misc/sumo/SumoSynchronization.test) · [Mobility check](../../../tests/misc/sumo/SumoMobility.test)

All existing bindings receive the new pose and motion values before the first `mobilityStateChanged` notification. The manager then emits `stepCompleted` even in scenarios with only predefined hosts. `SumoNodeManager` creates and removes hosts inside its callback. Another listener can read the current snapshot during the signal, but which dynamic hosts exist at that point depends on listener order. By the time the timer event returns, the host set for that step is ready. [Snapshot commit and signal](../../../src/inet/mobility/sumo/SumoScenarioManager.cc) · [Node manager callback](../../../src/inet/node/sumo/SumoNodeManager.cc)

For a comparison with standalone SUMO output, match vehicles and steps as well as timestamps. The basic showcase checker aligns the first SUMO floating car data timestamp at `0.00 s` with the first INET snapshot at `0.10 s`, when `lead` is at `(20, 10, 0)` m. The checker uses that one-step offset for this fixture. [Standalone trace procedure](../../../tests/misc/sumo/README.md) · [Trace alignment](../../../tests/misc/sumo/check-showcase.py)

## Host and session lifetimes

A predefined host keeps its configured initial pose until its first sample. When the car arrives, its host remains with the last pose and zero linear velocity and acceleration. A dynamic host initializes from the snapshot that triggered its creation. The node manager removes arrived hosts and creates hosts for selected active vehicles. ID and initial type filters determine eligibility. The rate and equipment seed determine which eligible IDs get hosts, independent of order of entry. When type filtering is enabled, the scenario manager reads each type at the first active sample and retains it in the snapshot through the trip. The vehicle remains in the traffic snapshot regardless of selection. [Mobility](../../../src/inet/mobility/sumo/SumoMobility.cc) · [Node manager](../../../src/inet/node/sumo/SumoNodeManager.cc) · [Equipment check](../../../tests/misc/sumo/SumoVehicleEquipment.test) · [Dynamic host check](../../../tests/misc/sumo/SumoDynamicHost.test)

The pedestrian reader accepts walks and on-foot stops. A person waiting at a signal is still in a walk. A person waiting to board is already in a ride stage. Trip events describe the whole trip, so a person can depart without a usable pose or lose a pose without arriving. The manager validates samples and bounds before publishing the snapshot and updates existing vehicle and pedestrian poses before the first mobility notification. [Pedestrian reader](../../../src/inet/mobility/sumo/SumoObservationReader.h) · [Snapshot commit](../../../src/inet/mobility/sumo/SumoScenarioManager.cc)

The node manager uses usable samples for the lifetime of hosts in `pedestrian[]`. It keeps a host through a stationary sample, removes it on a gap, and creates a fresh host if a usable sample returns. A predefined binding takes precedence over dynamic creation and holds its last pose with zero velocity during a gap. The canvas draws an independent marker for each currently sampled unbound person. Its pedestrian layer sits above the default signal overlay so the marker stays visible while waiting and crossing. [Host lifecycle](../../../src/inet/node/sumo/SumoNodeManager.cc) · [Traffic canvas](../../../src/inet/visualizer/canvas/sumo/traffic/SumoTrafficCanvasVisualizer.cc)

Removing a host unbinds its mobility, calls its finish hooks and deletes its module tree. The radio destructor unregisters the radio from the medium. The dynamic-host test starts reception just before 200 ms and removes one host at the 200 ms step. With the sender removed, the surviving receiver can finish reception with the channel information retained by the transmission. With the receiver removed, that host delivers no packet. [Radio cleanup](../../../src/inet/physicallayer/wireless/common/radio/packetlevel/Radio.cc) · [Transmission channel snapshot](../../../src/inet/physicallayer/wireless/ieee80211/packetlevel/Ieee80211Transmission.cc) · [Dynamic host check](../../../tests/misc/sumo/SumoDynamicHost.test)

The manager closes the session at finish and releases the adapter if opening or handling a step fails. A step failure after publication, such as a failure while initializing a dynamic host, ends the run with the snapshot already published. On shutdown the TraCI adapter closes its client and reaps its child. On startup it checks that the child owns the listening socket before connecting over IPv4 loopback, with time limits for waiting on the listener and completing the handshake. The embedded adapter opens and closes the simulation inside the INET process. [Scenario manager](../../../src/inet/mobility/sumo/SumoScenarioManager.cc) · [TraCI lifecycle](../../../src/inet/mobility/sumo/SumoTraCISession.cc) · [Embedded lifecycle](../../../src/inet/mobility/sumo/embedded/SumoEmbeddedSession.cc)

## Speed feedback

In the hazard-warning showcase, `follow` broadcasts a UDP warning at 135 ms. When `lead` receives it shortly afterward, its application requests 14.7 m/s. At 200 ms the manager publishes the step's road state, then sends the queued request to SUMO. The 300 ms sample is the first to show `lead` at 14.7 m/s. With `NoResponse`, `lead` receives the same warning and remains at 15 m/s at 300 ms. [Warning configuration](../../../showcases/mobility/sumo/hazardwarning/omnetpp.ini) · [Warning trace check](../../../tests/misc/sumo/check-followup-showcases.py)

The manager queues requests in call order. A request must come from the mobility binding of an active vehicle, and a speed target must be finite and nonnegative. At the end of a traffic step, the manager sends requests made strictly before that step's timestamp. It drops a queued request if the vehicle has arrived or is absent at submission time. The speed reported to INET comes from a later SUMO sample. `releaseSpeedControl()` follows the same queue and maps to SUMO's `setSpeed(id, -1)`, which restores ordinary speed control. [Mobility API](../../../src/inet/mobility/sumo/SumoMobility.cc) · [Request queue](../../../src/inet/mobility/sumo/SumoScenarioManager.cc) · [TraCI speed command](../../../src/inet/mobility/sumo/SumoTraCISession.cc) · [Embedded speed command](../../../src/inet/mobility/sumo/embedded/SumoEmbeddedSession.cc)

The speed-control test calls the request API directly in two separate runs. A request at 200 ms waits until after the 300 ms snapshot. The strict timestamp rule gives a request made inside a `stepCompleted` listener the same submission time as a request made in an ordinary event with that timestamp. [Request queue](../../../src/inet/mobility/sumo/SumoScenarioManager.cc) · [Speed control check](../../../tests/misc/sumo/SumoSpeedControl.test)

```mermaid
flowchart LR
    R1["Request at 135 ms"] --> S1["Submit after the 200 ms snapshot"] --> O1["First slower sample at 300 ms"]
    R2["Request at 200 ms"] --> S2["Submit after the 300 ms snapshot"] --> O2["First slower sample at 400 ms"]
```

## Route and phase requests

`SumoMobility::requestRoute()` queues a replacement list of ordinary edges for the bound vehicle. It requires the observed current edge to match the first edge of the route. Submission checks the latest snapshot again and drops requests for vehicles that have since arrived or left that edge. The test queues a detour on an approach to an unsignalized fork, and the next observed branch distinguishes the detour from the original route. [Route check](../../../tests/misc/sumo/SumoRouteControl.test)

`SumoScenarioManager::requestTrafficLightPhase()` queues a target phase for a named controller and the program and phase expected at submission. The first matching request for that controller in a step is submitted. The calling controller chooses the transition, including the entry phase for any clearance intervals defined by the SUMO program. In the detector fixture, a queued vehicle triggers a request for yellow, and SUMO runs yellow and all-red before providing the opposing green. A configured signal's optional timing reports an absolute estimate of its next switch. The old phase can still appear in the snapshot at that timestamp. [Timing check](../../../tests/misc/sumo/SumoTrafficLightTiming.test) · [Phase control check](../../../tests/misc/sumo/SumoTrafficLightControl.test)
