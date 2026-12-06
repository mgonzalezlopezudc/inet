# INET SUMO in 3D Qtenv

Revision 4, 2026-12-06. The implementation and validation notes below describe the SUMO 3D series built on `f57509d414a55dfca55f4f94e048015850cded7b`.

## What users should see

Open the signalized crossing in Qtenv and select the 3D view of the network. See cars and pedestrians follow the road, sidewalks, and crosswalks, with vehicle and pedestrian signals showing the current permissions. In the beacon variant, the equipped pedestrian is a single inspectable host beside the unequipped traffic. Switch back to 2D in the same run to see the existing canvas. A separate 3D road viewer opens a SUMO network XML file without starting SUMO. [Qtenv graphics model](https://doc.omnetpp.org/manual/ch-graphics) · [SUMO showcase guide](../../showcases/mobility/sumo/doc/index.rst)

The 3D view uses a planar road surface in the existing SUMO XY coordinate frame, with 3D models above it. The XML already incorporates `netOffset`. Both the road parser and the live observations store `z = 0`. Vehicle poses use the center of the front bumper. An eastbound car has SUMO heading 90° and INET yaw 0°. Use meters for sizes and placement. Elevation, stacked roads, pitch, and roll require a separate extension of the geometry and mobility contracts. Buildings can use the existing physical environment renderer. A dedicated 3D building-shadow showcase is a follow-up. [Road parser](../../src/inet/visualizer/base/sumo/SumoRoadGeometry.cc) · [SUMO observations](../../src/inet/mobility/sumo/SumoObservationReader.h) · [INET pose conventions](../../doc/project/design/sumo-model-architecture.md) · [SUMO vehicle positions](https://eclipse.dev/sumo/docs/TraCI/Vehicle_Value_Retrieval.html#command-0xa4-get-vehicle-variable) · [Physical environment renderer](../../src/inet/visualizer/osg/environment/PhysicalEnvironmentOsgVisualizer.cc)

## Design and feature boundaries

The canvas already parses the street geometry and reads completed SUMO snapshots. Add OpenSceneGraph visualizers that consume those same inputs. `SumoScenarioManager` owns the simulation clock, sampling, bindings, and control requests. It publishes the snapshot and updates bound mobility before `SumoNodeManager` handles `stepCompleted` and reconciles the dynamic hosts. At display refresh, draw unbound users from the current snapshot and draw equipped hosts through `NetworkNodeOsgVisualizer`, which reads `IMobility` and responds to module creation and deletion. This gives both views the same sample-and-hold pose between SUMO steps and keeps refresh frequency independent of the model. [SUMO event ordering](../../doc/project/design/sumo-model-architecture.md) · [Background canvas markers](../../src/inet/visualizer/canvas/sumo/traffic/SumoTrafficCanvasVisualizer.cc) · [OSG network nodes](../../src/inet/visualizer/osg/scene/NetworkNodeOsgVisualizer.cc) · [Dynamic visualization notifications](../../src/inet/visualizer/base/NetworkNodeVisualizerBase.cc)

```mermaid
flowchart LR
    Net["SUMO network XML"] --> Roads["Road geometry and signal locations"]
    Manager["SUMO scenario manager"] --> Snapshot["Published traffic snapshot"]
    Manager --> Mobility["Bound host mobility"]
    Roads --> RoadView["Road surfaces"]
    Roads --> SignalView["Signal heads"]
    Snapshot --> SignalView
    Snapshot --> TrafficView["Unbound traffic models"]
    Mobility --> NodeView["Equipped host models"]
    RoadView --> Canvas["Qtenv 3D scene"]
    SignalView --> Canvas
    TrafficView --> Canvas
    NodeView --> Canvas
```

Use the top-level network as the visualization target for all layers. Attach each SUMO group in `INITSTAGE_LAST` through `TopLevelScene::getSimulationScene()`. This runs after any `SceneOsgVisualizer` has created the root in `INITSTAGE_LOCAL`. Hold the group's reference in its renderer and detach it from its existing parent on teardown. Destruction needs no module lookup or scene creation. Keep OSG setup, SUMO XML interpretation, and snapshot reads behind the GUI and layer switches. Use the same XML file as the SUMO scenario when combining the static road and signal layers with live traffic.

The showcases use the existing scene fallback with the terrain manipulator. The offline viewer needs only the road renderer. The equipped crossing adds `NetworkNodeOsgVisualizer` directly to the network. Adding `SceneOsgVisualizer` would set a Home viewpoint from the network nodes, which can miss the road when the crossing opens with only a roadside unit. A standalone OSG 3.6.5 probe confirmed that the fallback centers Home on an off-origin scene. The Qtenv smoke run exposed its edge-on view of the road, so the road renderer supplies an elevated viewpoint based on road bounds when the canvas has no configured viewpoint. Confirm that the full road fits at startup and after Home. [Scene lookup and fallback](../../src/inet/visualizer/osg/util/OsgScene.cc) · [Node-based camera](../../src/inet/visualizer/osg/scene/SceneOsgVisualizer.cc) · [Node renderer](../../src/inet/visualizer/osg/scene/NetworkNodeOsgVisualizer.cc)

Use `VisualizationOsg` for the road renderer and `VisualizationOsgShowcases` for the offline viewer. Put the shared road parser under `VisualizationCommon`, which both renderers already require. Add one default-off feature, `SumoOsgShowcases`, in `.oppfeatures`. It requires `SumoShowcases` and `VisualizationOsg` and owns `inet.visualizer.osg.sumo.traffic` and `inet.showcases.mobility.sumo.osg`. One switch enables the live renderers with their mixed 2D/3D showcase. A temporary feature map confirmed that disabling `SumoTraCI` excludes the nested live C++ and both NED packages while leaving the OSG road package available. Disabling `VisualizationOsg` excludes OSG and leaves the existing live 2D SUMO feature enabled. The embedded backend still requires `SumoEmbedded`. [Feature definitions](../../.oppfeatures) · [Cross-build exclusions](../../_scripts/github/cross-build.sh)

## Implementation series

The six implementation commits cover shared geometry, rendering, feature wiring, and a showcase of existing wireless behavior. Use scene and model regressions for their claims. Protocol-change tests and reviewer documents apply to changes in protocol behavior. [Commit-series rule](../../doc/project/rule/pull-request.md#pr-series-plan) · [Protocol test rule](../../doc/project/rule/testing.md#tr-plan-protocol)

### C1a · `visualizer: location: move SUMO road geometry to the shared package`

**Dependencies.** None. The current parser lives under the canvas feature, even though its output is Cartesian geometry.

**Change.** Move `SumoRoadGeometry.cc` to `src/inet/visualizer/base/sumo/` with identical file contents. The moved implementation still includes the existing canvas header.

**Verification.** Check that Git records the rename with 100% similarity and resolves the original include at the new location.

### C1 · `visualizer: refactor: use the shared SUMO road geometry parser`

**Dependencies.** C1a moves the implementation into the shared package. The declaration still lives under the canvas package.

**Change.** Put the declarations in the shared package and retain a forwarding header at the original path for existing includes. Update the parser implementation, the canvas road visualizer, and `tests/unit/SumoRoadGeometry.test` to use the shared header. The parser preserves XML validation, edge selection, width defaults, and projected geometry. C4 updates the canvas traffic light renderer when it adopts the shared signal helper.

**Verification.** Run `SumoRoadGeometry.test` with `VisualizationCanvas` disabled and `VisualizationCommon` enabled to expose any hidden canvas dependency. Run the existing canvas viewer and the live follow-up checks with the canvas enabled, including the selected controller's invalid-index case. [Existing geometry test](../../tests/unit/SumoRoadGeometry.test) · [Follow-up showcase checks](../../tests/misc/sumo/check-followup-showcases.py)

### C2 · `visualizer: draw SUMO road surfaces in the Qtenv 3D scene`

**Dependencies.** C1. Its proposed parent makes the parser available to both renderers.

**Change.** Add `SumoRoadNetworkOsgVisualizer.{h,cc,ned}` under `src/inet/visualizer/osg/sumo/` with `roadNetwork` and `displayRoadNetwork`. Build the static scene from the parser's `SURFACES` selection. Join lane and sidewalk segments into ribbons using their configured widths. Drop consecutive coincident points and bevel sharp joins. Use the OSG tessellator for simple concave junction and walking-area polygons. Treat a repeated closing vertex as closure and skip zero-area geometry. Keep the mesh code in the OSG renderer. The input geometry and coordinate rules are shared with the canvas.

Draw road surfaces, paving, and painted markings as filled geometry in the `z = 0` plane. Use `osg::PolygonOffset` on the layers so the scene floor is behind the road, paving is in front of asphalt, and paint is in front of both. Keep depth testing on so vehicle and pedestrian models can occlude the road and markings. Check the ordering at both Home and a low camera angle, where small world-space height offsets can still produce overlapping depth values. [Existing OSG scene floor depth bias](../../src/inet/visualizer/osg/base/SceneOsgVisualizerBase.cc)

Add an offline `SumoRoadOsgViewer.ned` and `omnetpp.ini` under `showcases/visualizer/osg/sumoroads/`. Reuse the XML from the existing road viewer. This provides a real Qtenv target with zero traffic or network nodes. [Canvas road surfaces](../../src/inet/visualizer/canvas/sumo/SumoRoadNetworkCanvasVisualizer.cc) · [Offline road fixture](../../showcases/mobility/sumo/roads/omnetpp.ini)

**Verification.** Add `tests/misc/sumo/SumoRoadOsgVisualization.test`. Use Cmdenv fake GUI and inspect the scene produced by the module. Include a straight 3.6 m lane with signed XY coordinates, a nonzero network offset and XML height, a bend with a repeated vertex, an L-shaped junction, and a crosswalk. Assert the lane width within `1e-5 m`, the declared XY frame, finite vertices at `z = 0`, and the ordered depth bias for pavement, paving, and stripes. Verify coverage of the L-shaped polygon with no geometry in its cutout. In the existing-scene variant, declare `SceneOsgVisualizer` before its sibling `networkNodeVisualizer`, then check that the road joins the scene without replacing its root. With the module's display switch off, or ordinary Cmdenv active, supply well-formed XML with a root other than `net` and require successful initialization and no road group. Select the test in the existing Linux debug SUMO test job. In Qtenv, open the offline viewer with live SUMO features disabled. Check the full road at startup and after Home, then orbit to a shallow angle and look for flicker and gaps at the lane joins. [Linux debug test job](../../.github/workflows/build-linux.yml)

### C3 · `visualizer: display moving SUMO road users in 3D`

**Dependencies.** C2. Its proposed parent supplies the 3D road surface. Its traffic view is empty.

**Change.** Add `SumoTrafficOsgVisualizer.{h,cc,ned}` under `src/inet/visualizer/osg/sumo/traffic/`. Default `displayVehicleMarkers` to true and `displayPedestrianMarkers` to false, as on the canvas. Resolve `sumoManagerModule` only when at least one layer is visible. In `refreshDisplay()`, read the current snapshot and keep one transform per unbound sample in each enabled layer. Track vehicle and person IDs separately. Reuse transforms while samples persist, and remove their scene nodes when a sample disappears or acquires a binding. Use shared, meter-sized car and pedestrian models with a visible forward direction along local +X. Give the car a red body with sloped windows, wheels, mirrors, and front and rear lights. Put the car body behind the sampled front bumper and above the surface. Set world yaw to `90° - heading`. Reconcile on every refresh so a binding change at the same sample time also takes effect.

Add the feature and two derived networks under `showcases/mobility/sumo/osg/crossing/`, extending `SumoPedestrianCrossing` and `SumoPedestrianBeaconCrossing`. Include the existing crossing INI file and extend `PedestrianMarkers` and `PedestrianBeacon` as `PedestrianMarkers3D` and `PedestrianBeacon3D`, overriding the network type and configuring the new layers. Enable the OSG pedestrian layer in both. Point the OSG road XML parameter to the same `crossing.net.xml`. Keep the inherited 2D layers. On the beacon network, add `NetworkNodeOsgVisualizer` with `pedestrian[*]` and `roadsideUnit` in its node filter. Give the equipped pedestrian the bundled `3d/wooden_doll.ive` via `osgModel`, and load `3d/roadsideunit.osgt` for the roadside unit. The RSU model includes a base, mast, enclosure, and twin antennas. The base is 2 m below the model origin, at ground level for the configured antenna height. Both host models use their mobility poses. [Crossing configurations](../../showcases/mobility/sumo/crossing/omnetpp.ini) · [OSG model loading](../../src/inet/visualizer/osg/scene/NetworkNodeOsgVisualization.cc) · [Existing 3D node showcase](../../showcases/visualizer/osg/networknode/omnetpp.ini)

**Verification.** Add `tests/misc/sumo/SumoTrafficOsgVisualization.test` to the Linux debug SUMO selector. Use a scripted manager like the dynamic pedestrian fixture. Give a vehicle and person the same ID and require two separate transforms at their sampled XY positions. Turn the car from east to north and check its transformed +X axis and that the body is behind the front-bumper origin. Check transform reuse at a stationary sample and removal at a gap and arrival. In a second run configure both host types on `SumoNodeManager`. After host creation, require one associated OSG node per host, each at its sampled pose, with no background model for either binding. Script a pedestrian sample gap while the car remains active, then a later vehicle arrival. Check that the corresponding host model disappears at each event and that the car survives the pedestrian gap. Make assertions in a priority-zero event after the priority-`-1` manager event and its fake-GUI refresh. [Scripted host lifecycle](../../tests/misc/sumo/SumoDynamicPedestrian.test)

In real Qtenv, check `walker` just before and after the 1.1 s departure and 44.1 s arrival, in the waiting area at 20 s, and on the crossing after 26.1 s. Inspect the equipped host and switch between 2D and 3D while paused after the same traffic event. [Crossing checkpoints](inet-sumo-pedestrians.md)

Extend `tests/misc/sumo/check-followup-showcases.py` with an opt-in `--with-osg` comparison of the two new 3D configurations and their matching base configurations. Keep seed set 0, SUMO seed 42, and the 45 s limit. Under each backend, compare ordered SUMO tick, sample, and signal records, pedestrian trip and host lifecycle records by ID and time, and the beacon transmission and UDP delivery timestamps. Ignore numerical host module IDs because adding visualizers changes module allocation. Run both members of each pair with fake GUI enabled so the comparison reaches the visualizers' initialization and refresh paths. Pass the flag in the Linux debug SUMO job, which enables all features. Keep the regular invocation usable on a 2D build. C5 reruns these pairs with the signal layer active. [Current checker](../../tests/misc/sumo/check-followup-showcases.py) · [Linux feature setup](../../_scripts/github/configure-inet.sh)

### C4 · `visualizer: share SUMO signal interpretation between renderers`

**Dependencies.** C1 supplies the shared road geometry parser. The existing canvas renderer owns the signal interpretation before this change.

**Change.** Share the renderer-independent parts of `SumoTrafficLightCanvasVisualizer.{h,cc}` in `src/inet/visualizer/base/sumo/SumoTrafficLightVisualization.{h,cc}`. Share controlled movement parsing, the existing compact-head grouping and anchors, and state decoding. Keep the controller filter a predicate and give the helper XML and state strings. Keep canvas figures, colors, and display options in their current renderer. Preserve the current parser's order of checks, including skipping unrequested controllers before validating links.

**Verification.** Run the existing canvas signal checks, including matched controller state and the out-of-range link diagnostic.

### C5 · `visualizer: display SUMO traffic signal permissions in 3D`

**Dependencies.** C3 supplies the live crossing. C4 supplies shared signal interpretation. Until this change, the signal indications are visible in 2D only.

**Change.** Add `SumoTrafficLightOsgVisualizer.{h,cc,ned}` under the live OSG package. It uses `displaySignals`, `roadNetwork`, and `sumoManagerModule` with the canvas defaults. Build the display objects once. Use a raised head facing approaching vehicles when the movements on a lane share a controller and link index. For independent movements, use directional indications ending at the corresponding outgoing lanes. Show a raised walk/wait indication at the approach to a controlled crosswalk. Each indication reads the state at the connection's `linkIndex` for a configured controller. This covers the canvas's current mapping from explicit connections. Secondary indices and additional indications such as flashing lights are outside this series. Follow the canvas color roles for red, yellow, priority green (`G`), and permissive green (`g`). Show inactive while a controller has no state in the snapshot or provides a state character outside these roles. Preserve the selected-link diagnostics. Connect the layer to both derived crossing networks. [Canvas signal rules](../../src/inet/visualizer/canvas/sumo/traffic/SumoTrafficLightCanvasVisualizer.cc) · [Signal state definitions](https://eclipse.dev/sumo/docs/Simulation/Traffic_Lights.html) · [SUMO secondary indices](https://eclipse.dev/sumo/docs/Networks/PlainXML.html)

Document the feature switches, launcher commands, Qtenv checkpoints, and flat-road scope in `showcases/mobility/sumo/doc/index.rst`. Link to it from the SUMO user guide and record the showcase in `doc/whatsnew/compatible/visualizer-sumo-qtenv-3d.txt`. [SUMO user guide](../../doc/src/users-guide/ch-mobility.rst#sumo-traffic) · [Release note format](../../doc/whatsnew/README.md)

**Verification.** Add `tests/misc/sumo/SumoTrafficLightOsgVisualization.test` to the Linux debug SUMO selector. Use the existing two-index fixture with scripted states `Gr`, `gr`, `yr`, and `rg`. Assert one head for the two `westIn` movements sharing index 1 and the state transitions of both approaches, including the two green indications on the same head. In a variant, give those movements distinct indices and states and assert separate directional indications. Use the crossing fixture to check a pedestrian head cycling from WAIT to WALK. Cover inactive before publication, an out-of-range selected index with a diagnostic, and malformed metadata at an unrequested controller.

In Qtenv pause just after the traffic events at 26.0 s and 26.1 s. The recorded state changes from `ryryrrrr` to `GrGrrGrG`. The south vehicle movement at index 0 goes from red to green and its crosswalk at index 7 from WAIT to WALK. Compare 2D and 3D indications after each event and verify the heads face their approaches. [Two-index signal fixture](../../showcases/mobility/sumo/trafficlights/roads.net.xml) · [Crossing signal program](../../showcases/mobility/sumo/crossing/crossing.net.xml) · [Existing live signal checks](../../tests/misc/sumo/check-followup-showcases.py)

## Verification before completion

| Build or run | Required evidence |
| --- | --- |
| OSG disabled, live SUMO disabled | The default build and existing offline canvas viewer work without SUMO libraries. The 3D NED packages and OSG sources are excluded. |
| OSG disabled, live SUMO enabled | The existing SUMO checks and 2D crossing still work. NED loading and builds exclude the new live OSG packages. |
| OSG enabled, live SUMO disabled | Run the road scene check without `VisualizationCanvas`. Enable `VisualizationOsgShowcases` for the offline viewer, which opens without a SUMO process or libraries. This showcase feature inherits a canvas dependency. |
| OSG and live SUMO enabled | Run all three OSG scene checks and the matched crossing comparisons with each backend. Verify the live feature selects its renderers and showcase. Inspect representative frames in real Qtenv. |

Use isolated builds to verify the effective feature state, NED exclusions, and linked libraries. Check that the OSG build links through the existing make fragment and that the non-Linux cross-build exclusions also disable the new dependent feature. The active OMNeT++ toolchain at `/home/miguel/omnetpp-6.4.0aipre2` has `WITH_QTENV=yes`, `WITH_OSG=yes`, and the Qtenv OSG library. The current INET feature state has `VisualizationOsg` disabled. [Gate procedure](../../doc/project/guide/run-the-gates.md) · [INET OSG link flags](../../src/makefrag) · [SUMO test commands](../../tests/misc/sumo/README.md)

The Linux GitHub Actions toolchain enables OSG compilation and disables Qtenv. Use `cmdenv-fake-gui=true` inside the scene tests and require a refresh after each scripted traffic event. Link the generated test executable directly to OSG. A scratch `opp_test` case built and passed with `%file: makefrag` containing `LIBS += $(OSG_LIBS)`. In graph-inspection fixtures, hold the root scene in an `osg::ref_ptr` and clear the canvas reference before releasing it. Cmdenv's environment leaves the node reference callbacks empty. Use the scoped runner from the INET root after building the matching debug library. [GitHub Actions toolchain configuration](../../_scripts/github/configure-omnetpp.sh)

```sh
(cd tests/misc/sumo && opp_run_opp_tests --load ../../.. -p inet -m debug --no-build \
    -f 'Sumo(Road|Traffic|TrafficLight)OsgVisualization\.test')
python3 tests/misc/sumo/check-followup-showcases.py "$(mktemp -d)" --with-osg
```

Use real Qtenv to check camera framing, depth, resource loading, and view switching. Restart the beacon case after arrival and check that the road and traffic appear once at the same checkpoints as in a fresh run. The fake-GUI checks establish scene structure and model equivalence. Qtenv checks establish the visible result and exercise the real scene ownership path.

The existing follow-up checker passed on the current debug build with SUMO 1.25.0. Both backends matched the 430 pedestrian samples and delivered one beacon on the matching channel. Before implementation, a short Cmdenv run from a separate INI directory inherited `PedestrianBeacon`, resolved the base XML and SUMO configuration with fake GUI enabled, and delivered the beacon.

## Implementation verification

The OSG-enabled debug build passed the three scene tests, the shared road geometry test, and the 16 existing SUMO integration tests. With SUMO 1.25.0, `--with-osg` matched both 3D crossing configurations to their 2D counterparts for traffic, host lifecycle, and beacon records under TraCI and embedded SUMO.

In Qtenv, the offline map opened and reset to a view of the full road. In the beacon crossing, the vehicle and pedestrian indications changed at 26.1 s, the pedestrian model selected the INET host when clicked, and the same tick was visible in the 2D view. The pedestrian disappeared at 44.1 s. Rebuilding the network returned the inspector to the initial road view. The visual pass used an isolated X display with software OpenGL. A subsequent Qtenv run showed the red cars and the RSU at 4.1 s, and the paired 2D and 3D traces matched again on both backends.

The isolated debug builds also passed. The geometry test ran with canvas, OSG, and SUMO disabled. The OSG road test ran without canvas or SUMO. The offline OSG showcase ran with no SUMO libraries linked. The default canvas viewer ran with neither OSG nor SUMO linked, and the 2D follow-up checker passed on both SUMO backends with OSG disabled. The last three variants regenerated the feature flags and Makefiles, recompiled sources affected by the changed flags, and linked their own model libraries.
