# Native SUMO integration into INET

Draft revision 4 targets INET `413f502e0d` in the `inet-sumo` checkout. The reuse paths were reviewed against that tree. The dependency probe, maintainer approval, and implementation verification are pending.

## First milestone

Run a small vehicular network in INET with headless SUMO driving two predefined wireless hosts. Show the road and hosts in Qtenv and run the same network in Cmdenv. Reuse INET's wireless stack and mobility visualizers. The live showcase requires a matching SUMO executable and libtraci installation.

The milestone is complete when the road viewer works without a SUMO installation, an opt-in Linux build runs the pinned libtraci setup, and the two-host fixture passes the position, delivery, and repeatability checks in C4.

The first milestone covers C1–C4. C5–C11 propose follow-ups.

## Decisions for the prototype

### Dependency and process ownership

Start with Linux and libtraci. Before C2, probe a candidate SUMO release on the Linux CI image with the supported OMNeT++ toolchain. Record the SUMO release and package source, C++ headers and library, headless executable, compiler, OMNeT++ revision, and commands to build and run the probe. Verify that the client connects to its child, advances one native step, and cleans up on success and on the failures listed below. Pin the tested release for CI and the reference traces. Revisit the backend or dependency choice if it cannot meet those checks.

Use an initially disabled `SumoTraCI` project feature. Isolate its C++ and NED files in a feature-owned package. Use the include and link options established by the probe for both the Makefile build and the `opp_repl` build used by test runners. A clean default build must succeed without SUMO. An enabled build must identify missing headers or libraries, and a live run must identify a missing executable. [Feature-driven Makefile](../../Makefile) · [Test runner project configuration](../../inet.opp)

The shared Linux CI setup enables all features. Provision the pinned dependency through the existing package setup and exclude the feature and its dependents from cross-builds targeting unsupported platforms. Run the focused SUMO tests with the pinned Linux build. The weekly feature sweep and the default module suite have their own selections. [Linux CI feature setup](../../_scripts/github/configure-inet.sh#L24) · [CI dependency installation](../../_scripts/github/install-packages.sh#L28) · [Feature test workflow](../../.github/workflows/feature-tests.yml) · [Cross-build exclusions](../../_scripts/github/cross-build.sh#L35)

The libtraci adapter owns one headless child and one loopback connection. Support one active session per OMNeT++ process and allow sequential runs. Launch with explicit arguments and retain the child handle for cleanup. Probe `libtraci::Simulation::init()` with a startup procedure that establishes listener ownership and bounds startup time. A free-port test alone leaves a race before the child binds. An occupied port must produce a bounded failure or a retry on a new port without stepping or closing another server. On normal finish, close and reap the child. After a launch failure or a lost connection, release client state, terminate any surviving owned child, and reap it. Verify restart in the same process after a lost connection. Upstream `Connection::close()` sends before releasing its active connection, so the pinned library needs an observed recovery path. [libtraci launcher](https://github.com/eclipse-sumo/sumo/blob/main/src/libtraci/Simulation.cpp) · [libtraci connection cleanup](https://github.com/eclipse-sumo/sumo/blob/main/src/libtraci/Connection.cpp)

Keep the integration under INET's existing licensing conventions. Document the pinned release's license and linked dependencies. Link dynamically against a separately installed SUMO release. Review its distribution terms before shipping combined binaries or containers. Generate the fixtures from authored inputs and record the generation command and SUMO version. [INET license](../../LICENSE.md) · [SUMO dependency licenses](https://sumo.dlr.de/docs/Libraries_Licenses.html)

### World coordinates

Use SUMO's Cartesian network X and Y in metres as INET world X and Y, with `z = 0`. Read road `lane` and `junction` shapes from `.net.xml`. Both TraCI positions and the network shapes are already in the network's offset coordinate system. The live scenario and its road viewer load the same `.net.xml`.

Use INET's existing canvas projection for drawing. For SUMO heading `a` in navigation degrees, use INET yaw `90° - a`, converted to radians. Place the antenna at SUMO's front-bumper reference point in the first showcase. At a known lane point `(20, 10, 0)` in a fixture with nonzero `netOffset`, a vehicle with heading 90° has forward direction `(+1, 0, 0)` and antenna position `(20, 10, 0)`. Assert these expected values directly in C4. [CanvasProjection](../../src/inet/common/geometry/common/CanvasProjection.h) · [INET mobility convention](../../src/inet/mobility/contract/IMobility.h) · [SUMO roads and offsets](https://sumo.dlr.de/docs/Networks/SUMO_Road_Networks.html#coordinates-and-alignment) · [SUMO vehicle position](https://sumo.dlr.de/docs/TraCI/Vehicle_Value_Retrieval.html)

### Time and snapshots

`SumoScenarioManager` owns the session and is the only module that advances it. Open it during initialization and require SUMO to start at zero. Read the native step length and clock with `getDeltaT()` and `getTime()`. Normalize the returned seconds to integer milliseconds, accepting only finite values within one floating-point spacing of their millisecond round trip. Require a positive step exactly representable at the configured OMNeT++ time resolution. Start with an empty snapshot at time zero. Tick `k` runs at `k × stepLength`, starting at `k = 1`. A clock mismatch reports the expected and returned times. A backend error reports the operation and current tick.

At each tick, call `step(0)` to advance by one native step, then read the current clock, vehicle IDs and their Cartesian position, heading, speed and acceleration, plus the lists of departures, arrivals and teleport starts for that step. The first profile uses on-road microscopic traffic with no parking stops. Validate the candidate snapshot before publishing it. Fail the step with the vehicle ID and tick on a teleport, a nonfinite or invalid sentinel value, or disappearance of a previously sampled vehicle without arrival. Hold the snapshot between ticks and keep stepping through empty intervals until the OMNeT++ time limit, including a coincident tick. Treat a lost connection while stepping as a run error. Ensure session teardown also runs when initialization or stepping throws and OMNeT++ skips `finish()`. [TraCI step command](https://sumo.dlr.de/docs/TraCI/Control-related_commands.html#command_0x02_simulation_step) · [SUMO lifecycle and clock values](https://sumo.dlr.de/docs/TraCI/Simulation_Value_Retrieval.html) · [SUMO off-road values](https://sumo.dlr.de/docs/TraCI/Vehicle_Value_Retrieval.html)

Schedule the SUMO tick with priority `-1` so it precedes the fixture's priority-zero network events at the same timestamp. In C4, install the complete snapshot and update all bound hosts before publishing any tick-driven mobility signal. Emit changes in vehicle-ID order so a synchronous observer can query the other host's new state. Qtenv reads the committed pose during graphical refresh.

### Predefined hosts

Reuse `MobilityBase` for initial positioning and the standard mobility signal. Register each `SumoMobility` with the manager using its configured SUMO vehicle ID. Hold sampled pose, velocity, and acceleration between ticks. Project SUMO's longitudinal speed and acceleration along the sampled heading, with zero angular rates. Return a configured upper bound from `getMaxSpeed()` because the radio medium queries it before the first live sample. Reject a bound vehicle's speed above that limit before committing the tick. [MobilityBase](../../src/inet/mobility/base/MobilityBase.cc) · [Medium speed bound](../../src/inet/physicallayer/wireless/common/medium/MediumLimitCache.cc#L132)

Each predefined host starts at a configured world position and heading with zero speed and acceleration. Use explicit coordinates and disable initialization from the display string. On normal arrival the host holds its last sampled pose with zero speed and acceleration. A vehicle that departs and arrives without a sampled pose leaves the host at its initial pose. Schedule the showcase's traffic within the independently verified interval where both vehicles are on the road.

## Commit sequence

Each entry describes the change from its proposed parent. The checks are prospective. The base revision has no SUMO integration or SUMO test fixtures.

### C1 · Draw SUMO road geometry in the Qtenv canvas

**Dependencies.** None.

**Change relative to the parent.** Add a reader for two-dimensional Cartesian shapes and a `SumoRoadNetworkCanvasVisualizer` under `src/inet/visualizer/canvas/sumo/` in `VisualizationCanvas`. Pass the XML via `xmldoc()` and draw ordinary edge lane polylines and nonempty junction outlines once, below the host figures on the target canvas. Reuse `VisualizerBase` and the target canvas's shared projection. Skip internal lanes. Require at least two finite vertices for a lane and at least three for a nonempty junction outline. Add a standalone Qtenv configuration and its geometry fixture under `showcases/mobility/sumo/roads/` in `MobilityShowcases`. Include this plan so the series can reference it. [VisualizerBase](../../src/inet/visualizer/base/VisualizerBase.ned) · [Mobility canvas projection](../../src/inet/visualizer/canvas/mobility/MobilityCanvasVisualizer.cc#L49)

**Verification.** Add `tests/unit/SumoRoadGeometry.test` with straight and curved lanes, a junction outline, an internal lane, and signed coordinates with nonzero `netOffset`. Assert the imported vertices to within `1e-6 m`, the skipped internal lane, and a diagnostic naming the element for malformed or insufficient coordinates. Build and run the fixture without SUMO installed. Inspect lane and junction alignment at two Qtenv zoom levels and confirm the viewer schedules no events.

### C2 · Add optional libtraci session support

**Dependencies.** The dependency and process probe above.

**Change relative to the parent.** Add `SumoTraCI` in `.oppfeatures`, its package under `src/inet/mobility/sumo/`, build settings for the two build paths above, dependency instructions in `doc/src/users-guide/`, and the Linux CI and cross-build changes. Keep SUMO headers in the adapter implementation. Expose one session interface for opening, reading the initial clock and native step length, stepping and returning observations, and closing. The manager uses the same interface for real and scripted inputs in C3.

**Verification.** Add `tests/misc/sumo/SumoTraCISession.test` with a two-car fixture. Assert startup and one native step with the pinned release. Start and close twice in one process, and step two concurrent processes using different fixture vehicle IDs to verify isolation. Exercise an occupied port, a child that exits on invalid configuration, and child exit during stepping. Assert bounded cleanup of each owned child and successful restart in the same process, and confirm the collision leaves the occupying server usable. Build the enabled feature through the Makefile and `opp_repl`. Check missing dependency diagnostics and confirm the disabled build has no SUMO linkage.

### C3 · Synchronize SUMO observations with INET events

**Dependencies.** C2.

**Change relative to the parent.** Add `SumoScenarioManager` under `src/inet/mobility/sumo/`. Use C2's isolated step from the scheduled tick, validate and publish one time-stamped snapshot, and retain the previous snapshot only until the replacement passes validation. Keep the scripted backend in the test fixture.

**Verification.** Add `tests/misc/sumo/SumoSynchronization.test`. With 100 ms steps, schedule priority-zero observations at 199, 200, and 201 ms during initialization. They must see the 100, 200, and 200 ms snapshots even though the 200 ms observation enters the queue before the tick. Start with an empty road, insert a vehicle at 200 ms, remove it at 300 ms, and require the tick at the 400 ms limit. Check startup rejection for a nonzero start time, a nonpositive step, and an unrepresentable step. Check tick rejection for a wrong clock, a teleport, an invalid value, and disappearance without arrival. With the pinned backend, run C2's fixture twice and assert the expected step count and vehicle presence intervals from the fixture, plus identical ordered clock, ID, and lifecycle records across runs.

### C4 · Drive two predefined INET hosts from SUMO

**Dependencies.** C3 for live mobility and C1 for the road overlay.

**Change relative to the parent.** Add `SumoMobility` under `src/inet/mobility/sumo/` and add `Mobility` to the runtime feature's dependencies. Register the mobility bindings during initialization. In `showcases/mobility/sumo/basic/`, place two predefined `AdhocHost` nodes on one IPv4 subnet configured by `Ipv4NetworkConfigurator`. Enable `ipv4.ip.limitedBroadcast` on the sender for `255.255.255.255` and enable broadcast reception on the UDP sink. Use `Ieee80211ScalarRadioMedium` with the vector communication cache, no neighbor cache, free-space path loss, and fixed background noise. Configure the antennas to use the host mobility without an offset. Put the live NED/INI and SUMO inputs under an initially disabled `SumoShowcases` feature requiring `SumoTraCI` and `MobilityShowcases`. Assign only the live package to that feature so the road demo remains discoverable in the default build. [Ad hoc host](../../src/inet/node/inet/AdhocHost.ned) · [IPv4 broadcast routing](../../src/inet/networklayer/ipv4/Ipv4.cc#L687) · [INET project features](../../.oppfeatures#L835)

**Verification.** Add `tests/misc/sumo/SumoMobility.test`. Check the known antenna position, the four cardinal headings, the projected velocity and acceleration, and the held sample between ticks. Check the initial and arrived states, including departure and arrival without a live sample, and rejection of a speed above the configured bound. From the first host's tick-driven mobility callback, assert that the other host exposes its new sample.

In the pinned showcase, compare each vehicle's position and heading with standalone SUMO floating car data (FCD) from the same scenario and seed. Establish the FCD-to-tick mapping from the first observed departure. Compare Cartesian positions to `1 cm` and headings to `0.1°` after accounting for the yaw convention and angle wrap. Check vehicle presence against the direct TraCI trace. Send two identifiable UDP broadcasts while both vehicles are on the road and verify that each transmission and its propagation fit within the intended traffic step. Use the reference trace and link budget to choose send positions at least `10 dB` above and below receiver sensitivity, with the first frame also at least `10 dB` above the SNIR threshold. Assert both transmissions and delivery of only the first identified packet. Compare ordered vehicle and packet records across two Cmdenv runs and Qtenv with overlays enabled and disabled using identical seeds. Inspect road and host alignment in Qtenv. Verify NED loading and automated discovery with the live feature disabled and enabled. [SUMO FCD output](https://sumo.dlr.de/docs/Simulation/Output/FCDOutput.html)

## Follow-up sequence

The commits reuse the existing networking protocols. Their checks exercise integration behavior through unit tests, module tests, and simulation traces. A discovered protocol repair would require a separate plan entry with its protocol tests and reviewer document.

### C5 · Create equipped hosts from SUMO vehicles

**Dependencies.** C4.

**Change relative to the parent.** Add `SumoNodeManager` under `src/inet/node/sumo/`, gated by `SumoTraCI`, and a dynamic configuration under the live showcase feature. Use the same `AdhocHost` and scalar medium as C4. The node manager owns a vehicle ID to host module ID map to find hosts on later ticks. Equip every vehicle with an on-road sample.

Publish a step-completed signal after the traffic manager commits the snapshot and updates existing mobility bindings. The node manager subscribes to that manager and reconciles synchronously before ordinary network events. Remove hosts for arrivals and create hosts for newly present vehicle IDs in stable order. A vehicle needs a live sample to create a host. Set the binding before parameter finalization, initialize the new mobility with its first sample before radio initialization, and record the module ID after initialization. Follow `ScenarioManager`'s construction and model-change notification sequence. Initializing a new host can emit mobility signals during reconciliation. [Behavior-driving signals](../../doc/project/rule/architecture.md#ar-com-notify) · [ScenarioManager module creation](../../src/inet/common/scenario/ScenarioManager.cc#L331)

Use the existing per-host `HostAutoConfigurator` in the IPv4 configurator slot in place of C4's global topology-based configuration. Configure `wlan0`, automatic MAC allocation, and a private subnet with enough usable addresses for every host created over the run. Schedule application sends relative to the host's creation so they run after initialization. [Dynamic host example](../../examples/wireless/dynamic/omnetpp.ini) · [HostAutoConfigurator](../../src/inet/networklayer/configurator/ipv4/HostAutoConfigurator.cc)

On arrival, unregister the mobility binding before finishing and deleting the host. The radio destructor removes the radio from the medium and cancels its timers. The medium retains transmission records, whose transmitter lookup can return null after deletion. Before implementing C5, use the existing `ScenarioManager` to probe sender and receiver removal during reception with C4's radio configuration. The surviving receiver should finish receiving a frame already emitted by the sender. Removing the receiver should cancel its reception. A failed probe identifies a prerequisite to resolve before adding dynamic removal. [Radio destructor](../../src/inet/physicallayer/wireless/common/radio/packetlevel/Radio.cc#L29) · [Transmitter lookup](../../src/inet/physicallayer/wireless/common/base/packetlevel/TransmissionBase.cc#L66) · [Medium deregistration](../../src/inet/physicallayer/wireless/common/medium/RadioMedium.cc#L470)

**Verification.** Add `tests/misc/sumo/SumoDynamicHost.test`. Check that the host's address and first sample are ready before its first send, and that its binding and module ID are gone after arrival. Compare a strong-link broadcast that delivers one identified packet with cases that remove the sender or receiver strictly between reception start and completion. The surviving receiver must deliver the packet after sender removal. Receiver removal must produce no delivery or callback to the deleted host. Run the same creation and removal cases under address and undefined-behavior sanitizers.

### C6 · Queue SUMO speed requests at traffic step boundaries

**Dependencies.** C4.

**Change relative to the parent.** Extend the manager and adapter under `src/inet/mobility/sumo/` to accept a finite, nonnegative target speed in metres per second or release speed control. The application uses its existing binding and can request a change while the vehicle has a live sample. Queue requests through the first boundary strictly later than the request time. Advance and commit that boundary's sample before sending eligible commands in submission order. This avoids applying a mid-step request to a traffic interval already in progress. Discard a pending request if its vehicle has arrived by that boundary. Keep SUMO's default speed mode. [SUMO speed and release semantics](https://sumo.dlr.de/docs/TraCI/Change_Vehicle_State.html)

```mermaid
sequenceDiagram
    participant App as INET application
    participant Manager as Scenario manager
    participant SUMO
    App->>Manager: 135 ms • request a speed change
    Manager->>SUMO: 200 ms • advance one native step
    SUMO-->>Manager: 200 ms • pre-command traffic sample
    Manager->>SUMO: 200 ms • submit the speed request
    Manager->>SUMO: 300 ms • advance one native step
    SUMO-->>Manager: 300 ms • first sample the request can affect
```

**Verification.** Add `tests/misc/sumo/SumoSpeedControl.test` with a test application on a predefined host. At native step length 100 ms, request a reachable lower speed at 135 ms in a free-flow fixture. Compare to the no-command run. Require identical samples through 200 ms, submission after that step, and a lower measured speed in the 300 ms sample. A request at exactly 200 ms is submitted after the 300 ms step. Assert the submission order of a set followed by release and the discard outcome when a vehicle arrives before submission. Check rejection of an invalid speed or a request before the first active sample.

### C7 · Draw traffic vehicles alongside predefined hosts

**Dependencies.** C4.

**Change relative to the parent.** Add `src/inet/visualizer/canvas/sumo/traffic/` to `SumoShowcases` so the live visualizer can use both the runtime and canvas packages. During Qtenv refresh, draw a marker from each live snapshot entry without a predefined host binding. Use the existing mobility bindings to avoid duplicate markers. Enable this layer in the predefined-host showcase configuration.

**Verification.** In `showcases/mobility/sumo/basic/`, add a configuration with one unbound vehicle that enters and leaves while the two bound hosts are active. In Qtenv, require three visible vehicles during the overlap, exactly one representation of each bound vehicle, and removal of the extra marker at arrival. Compare vehicle and packet traces with the marker layer enabled and disabled.

### C8 · Import Cartesian building polygons for visualization and propagation

**Dependencies.** None.

**Change relative to the parent.** Add an offline converter and example under `showcases/wireless/sumobuildings/` in `WirelessShowcases`. The caller selects the footprint IDs and supplies a positive height and INET material. The converter accepts axis-aligned rectangles in SUMO network coordinates. Reject geographic inputs and invalid footprints. For files without a coordinate marker, the caller declares that the input uses the SUMO network's Cartesian coordinates. Emit INET cuboid XML with the base at `z = 0`. Load it through `PhysicalEnvironment.config` and draw it with the existing environment visualizer. [PhysicalEnvironment configuration](../../src/inet/environment/common/PhysicalEnvironment.ned) · [Environment canvas visualizer](../../src/inet/visualizer/canvas/environment/PhysicalEnvironmentCanvasVisualizer.ned)

**Verification.** Convert a selected rectangle with known corners and check the generated XML dimensions, position, and material. Check rejection of a geographic or nonrectangular footprint. With `IdealObstacleLoss` and the overlay off, send the same broadcast between fixed stations with and without the cuboid. Observe transmission in both cases and delivery only when the path is unobstructed. Inspect the footprint in a separate Qtenv run. [IdealObstacleLoss behavior](../../src/inet/physicallayer/wireless/common/obstacleloss/IdealObstacleLoss.cc#L50)

### C9 · Support embedded SUMO execution

**Dependencies.** C6 for a comparison that covers mobility and control.

**Change relative to the parent.** Add an initially disabled embedded feature in `.oppfeatures` with its own adapter subpackage under `src/inet/mobility/sumo/`. The feature requires `SumoTraCI` and adds libsumo through the same build and Linux CI paths as C2. Check that the pinned release can link both libraries into the same process before implementing the adapter. Select the backend in the scenario configuration, with TraCI as the default. Keep one active SUMO session per process across both backends. [libsumo limitations](https://sumo.dlr.de/docs/Libsumo.html#limitations)

**Verification.** Build with libtraci alone and with both libraries. In the combined build, run the C4 and C6 fixtures with each backend at the same SUMO release, seeds, and run length. Verify that embedded mode creates no SUMO child and that a second embedded run in the same process starts with fresh traffic state. Compare lifecycle records, command submission ticks, and packet delivery outcomes exactly. Compare positions within `1 cm` and speeds within `0.01 m/s`.

### C10 · Demonstrate closed-loop vehicular communication

**Dependencies.** C6.

**Change relative to the parent.** Add a two-host example under `showcases/mobility/sumo/hazardwarning/`, gated by `SumoShowcases`. A sender broadcasts one UDP hazard warning during a strong-link interval. The receiver requests a lower speed through its existing binding when the warning arrives.

**Verification.** Use a free-flow fixture and a reachable lower speed. Run with the receiver's response enabled and disabled. Both runs must receive the same warning. Require identical samples through the first boundary after reception, a speed request submitted at that boundary in the enabled run, and a lower recipient speed at the following tick. Record reception, submission, and response times.

### C11 · Show traffic-light states by controlled movement

**Dependencies.** C7 for the runtime canvas package and C9 for the two adapters used by this series.

**Change relative to the parent.** Add a canvas layer under the live traffic canvas package. For each controller requested by the scenario, read its signal state string into the tick snapshot through the active adapter. Match the controller ID and each `.net.xml` connection's `linkIndex` to a character in the string. One index can control multiple movements. Distinguish red, yellow, permissive green, and priority green, with a neutral marker for other values. Report an out-of-range index with the controller ID and the connection's incoming and outgoing lanes. [SUMO controlled links](https://sumo.dlr.de/docs/TraCI/Traffic_Lights_Value_Retrieval.html)

**Verification.** In `showcases/mobility/sumo/trafficlights/`, gated by `SumoShowcases`, use two state indices with phases `Gr`, `yr`, and `rg`. Give one index two connections. Check the displayed signal on each movement against its expected state in each phase. Exercise an invalid index with a mismatched overlay file. Compare state records across both adapters. With the same backend and seeds, compare vehicle traces with traffic-light collection and rendering enabled and disabled together.

## Verification and delivery

Use the checkout's contribution procedure and gate guide. Run the proposed C1 geometry case from the checkout root with `opp_run_unit_tests --load . -p inet -m debug -f 'SumoRoadGeometry\.test'`. Run each proposed runtime case from `tests/misc/sumo/` with its exact file selector, for example `opp_run_opp_tests --load ../../.. -p inet -m debug -f 'SumoSynchronization\.test'`. The default INET module suite selects `tests/module/`. Verify the dependency-free default build, the pinned Linux build with all features enabled, and builds of each new feature with only its declared prerequisites. Record build mode, feature set, revisions, exact commands, seeds, and observed outcomes. [Contribution procedure](../../doc/project/guide/contribute-a-change.md) · [Gate guide](../../doc/project/guide/run-the-gates.md) · [Test suite directories](../../inet.opp#L64) · [Feature isolation requirement](../../doc/project/rule/testing.md#tr-ci-feature-matrix)

Use change-based test selection for existing fingerprints and any affected chart or statistical tests. Record which cases were selected and run. Keep new real-SUMO trace expectations pinned to the dependency version. Compare Qtenv and Cmdenv using model observations and retain the actual trace or packet records with the evidence. Report unavailable runs and empty selections explicitly. The prototype has no planned change to existing baselines. [Test requirements](../../doc/project/rule/testing.md) · [Commit series rule](../../doc/project/rule/pull-request.md#pr-series-plan)
