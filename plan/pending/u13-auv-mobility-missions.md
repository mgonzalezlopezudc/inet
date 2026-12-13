# U13 — AUV mobility and civilian survey missions

> **Kind:** plan · **Status:** proposed · **Seal:** none · **Owns:** — · **Stands on:** [reviewed repository](https://github.com/mgonzalezlopezudc/inet/tree/6c188f9476b2d5c58122224dd3d6d5d175d6ba30) and existing U1–U6 programme

**Revision:** 21 · 2026-12-11. **Approval:** The maintainer requested implementation of Revision 21. See the [implementation progress](maritime-u7-u16.md#implementation-progress) for qualification and verification status. **Audience:** implementation agents and maintainers. **Human summary:** [summary](../summaries/u13-auv-mobility-missions-summary.md).

## 1. Objective and current behavior

Add deterministic kinematic mission components for environmental survey and sensor collection, reusing INET mobility, coordinate and energy infrastructure without claiming vehicle dynamics fidelity.

**Observed repository anchors** (reviewed remote tree and evidence, not newly run tests):

- [doc/project/evidence/model/acoustic/environment-results.md](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/doc/project/evidence/model/acoustic/environment-results.md)
- [doc/project/evidence/model/acoustic/environment-coordinates.md](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/doc/project/evidence/model/acoustic/environment-coordinates.md)
- [src/inet/applications/aiscosimulation/MaritimeCoSimulationCoordinator.ned](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/src/inet/applications/aiscosimulation/MaritimeCoSimulationCoordinator.ned)
- [examples/mobility/maritime/README.md](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/examples/mobility/maritime/README.md)

**Dependencies:** U5 core; U4 for communication showcase; U9 optional.

**Scope and non-goals:** Core: prescribed waypoint survey, dive/surface and repeated sampling tracks using existing mobility components where possible; offline prescribed kinematics. Optional electrical propulsion energy. Optional runtime civilian mission transitions on explicit sample completion; prescribed current field; external mission replay probe. No hydrodynamic controller, real vehicle actuation, covert missions, or operational navigation guidance.

## 2. Source and compliance contract

Use the U5 local frame and depth convention; [GEBCO data terms](https://www.gebco.net/data-products/gridded-bathymetry/terms-of-use) for qualified grids; [MOOS-IvP](https://oceanai.mit.edu/moos-ivp/pmwiki/pmwiki.php) as potential external civilian robotics interoperability reference, not a normative INET mobility standard. No assumption of navigation-grade bathymetry or physical vertical-datum accuracy.

Normative obligations and research-policy choices must be identified separately in the C0 report. Where an original source, exact variant, external reference data, wire grammar, or actual component integration remains unqualified, the dependent production step is blocked; do not fill gaps by guessing. Source links are starting points, not proof of conformance.

## 3. Design and ownership

- First reuse `BonnMotionMobility`, existing waypoint/line/segment mobility and U5 preparation scripts. A deterministic survey can be generated offline; do not introduce runtime module for a pattern that existing tracks express. C0 qualify existing offline playback and inspect active IMobility and moving-base APIs and event scheduling, including GUI/headless position sampling. For runtime mission only, add one concrete `UnderwaterMissionMobility` or compose an existing movable module with a mission controller via supported API. Mission owns target/phase, mobility owns position/orientation/segment timing; application owns sample collection. No network object owned by mobility.
- Local z is the configured surface elevation minus depth; supported positions satisfy U5 wet/land/nodata and clearance rules. Plan core uses normalized prevalidated legs or analytic tank geometry. For runtime transitions, initially select only prevalidated segments between known waypoints; do not claim bathymetry collision avoidance. Validate endpoints and entire segment offline. At segment start compute distance and duration from finite positive configured speed; zero-length leg becomes a dwell or skipped once (no same-time infinite loop). Exact segment interpolation; preserve continuity at phase transitions. Dwell positive or finite phase sequence. For the offline generator accumulate ideal elapsed time from the unrounded Euclidean leg durations and explicit dwells. Round each absolute knot once to the configured ticks, nearest with ties to even. Emit the resulting exact tick times to U5. Reject a positive leg or dwell that collapses onto the previous tick, and reject overflow before publication. Keep the prescribed endpoints and report effective speed from their separation and the quantized duration. Orientation from direction of motion when defined; retain prior orientation during dwell, explicitly distinguish yaw from pitch. No ground-truth shortcut to network decisions.
- For a prescribed current field, distinguish ground velocity from through-water velocity; optional constant vector on a leg, integrate analytically and validate reachable domain. If target correction or variable field requires numerical integration, separate design with step/error bound; do not silently clamp depth or position. Propulsion-energy model is a configurable electrical power demand by phase/speed, not a vehicle hydrodynamic model. Reuse INET energy consumer and storage API; movement depletion handling requires documented lifecycle coupling, otherwise record energy only. Keep communication energy independent.
- Co-simulation remains an investigation: existing maritime coordinator has fixed steps, deadlines and mobility binding; verify whether it supports 3D positions, causality and data types. Do not copy its socket protocol into a new subsystem or let wall time affect simulated decisions. Deterministic recorded peer traces are the test oracle. No real-time vehicle control.

### Core trajectory and optional motion/energy contracts

Core is offline track preparation plus existing BonnMotion playback; no new runtime mobility module needed. Use existing U5 `prepare_underwater_track.py` and `prepare_bathymetry.py` for normalized time/coordinate conversion and full segment clearance validation. Generate local positive-depth inputs and let U5 normalize once using z=surfaceZ-depth. Require `surfaceZ=0` for the reference tank fixture. For a nonzero configured surface, verify the prepared z coordinate (e.g. surfaceZ=2 m and depth=10 m gives z=-8 m). Output exact monotonic ticks and frame ID. Before replacing output, verify that each prepared timestamp round-trips through BonnMotion's binary64-to-SimTime conversion at the selected runtime scale. Reject altered and collapsed ticks, using the adjacent nanosecond knots `16777216.000000000` and `16777216.000000001` s as the collapse control. Preserve the prior output on invalid track. Reference local survey: (0,0,-10)→(20,0,-10)→(20,10,-10) at 2 m/s, dwell 3 s at first corner; times 0,10,13,18 s. Position at t=5 is (10,0,-10), t=11 at corner, t=15 (20,4,-10); all cells wet and depth >=11 m for 1 m clearance. Zero-length leg is skipped unless explicit positive dwell; last position holds; position-only playback is core; yaw/pitch are optional offline metadata calculated from nonzero segment, retain previous orientation for dwell, vertical leg has undefined yaw (retain previous); do not claim BonnMotion applies attitude. Separate qualified orientation trace or fixed attitude required by U12. Test zero-length, vertical leg, cell-boundary land, final hold and GUI/headless trace. Prescribed current offline: ground velocity = through-water vector + current, constant per segment; endpoint moves accordingly, not silent target correction. C4 accepts a duration and two constant velocity vectors per drift leg. Compute its endpoint from the vector sum and duration. Reject a simultaneous waypoint-target constraint in this mode. Keep waypoint legs in C1.

Optional runtime C2 only after benchmark needs a simulated event to change mission; e.g., local civilian sampling completion chooses between two prevalidated next legs. Mission owns phase/target, existing mobility owns continuous position, app owns observation; prove actual supported setter/event API before approving. No feedback loop from GUI. Energy C3 initial **accounting only**, use phase powers synthetic 4 W moving and 1 W dwell, energy over 18 s =63 J; stop at t=10 integrates 40 J, no double-count communication. After final waypoint movement accounting power is zero (station keeping/idle separate optional model); over [0,25] still 63 J. This is accounting only, not battery-driven motion. If energy depletion is modeled as lifecycle action, separately approve supported stop behavior and test before claiming movement constraints. Co-simulation remains investigation of existing `MaritimeCoSimulationCoordinator` step/time/3D support; no new real-time control, no wall-clock dependency in deterministic tests. Core C5 may publish offline scenario with C1 alone; optional C2/C3 do not block it.

Initial stationary or vertical segment has no velocity-derived horizontal heading in the core. Use explicitly configured fixed attitude for directional experiments or a separately qualified attitude trace; position-only playback claims no attitude. C5 mobility-only example must run with acoustic, Power and DTN disabled; communication/energy/DTN configurations live in feature-gated siblings. C4 offline current preparation only if separately approved; external co-simulation remains investigation-only.

### Intended scenario

A survey vehicle follows three sampling waypoints, pauses to collect water-quality readings, and later surfaces to report. A 5 m leg at 1 m/s takes 5 s; additional dwell time is separate. A 20 W synthetic propulsion state running for 10 s consumes 200 J independently of radio energy.

```mermaid
stateDiagram-v2
  [*] --> Transit
  Transit --> Sample: waypoint reached
  Sample --> Transit: next waypoint
  Sample --> Surface: survey finished
  Surface --> [*]: report complete
```

## Execution contract

Apply the [programme execution and integration contract](maritime-u7-u16.md#execution-and-integration-contract) to every commit, including approval, ownership, independent verification, feature isolation and repository rules. Package-specific gates below take precedence over generic examples. Proposed file paths and selectors must be confirmed at the actual checkout; no implementation approval is implied.

## 4. Commit series and verification

### U13-C0 — `plan: qualify existing mobility reuse for underwater missions`

**Depends on:** none. **Change / ownership:** Trace current BonnMotion and moving-base path, U5 prepared grid and coordinates; write `doc/project/evidence/model/acoustic/auv-mission-design.md` with exact interpolation, phase durations and validation scope.

**Verification and expected result:** Offline 3D leg 3-4-5 m at 1 m/s lasts 5 s; midpoint and endpoints exact; zero leg and dwell; GUI/headless read-only sampling.

**Review artifact and scope:** Investigation only.

### U13-C1 — `maritime: prepare reusable civilian underwater survey tracks`

**Depends on:** C0 offline reuse approval. **Change / ownership:** Add survey/dive/surface track generator under existing maritime scripts; U5 segment validation and atomic output. Include parameterized sampling and repeated patterns with bounded count.

**Verification and expected result:** Python fixtures for geometry, time, invalid depth/land crossing, zero speed and duplicate point; real BonnMotion playback module tests and legacy tracks.

**Review artifact and scope:** Mobility/data checks; no protocol change.

Use exact survey points/times 0/10/13/18 and independent positions 5/11/15, final hold at 25; compare Qtenv/Cmdenv sampled positions, not attitude. Reject wet-cell clearance violation across segment, validate atomic output. In a generator test with 1 ns ticks use two successive 2.5 m legs at 2 m/s as the exact control (ticks 0, 1250000000, 2500000000). Separately supply two exact durations of 2.5 ticks to the time quantizer and require 0, 2, 5 rather than independently rounding each leg. A first positive duration of half a tick must fail without replacing output.

### U13-C2 — `mobility: add event-driven underwater survey mission transitions`

**Depends on:** C0 runtime approval; C1. **Change / ownership:** Implement only dynamic phase transitions not representable by static playback; consume explicit local sample completion or timeout through an approved controller path. Correlate completion to the current dwell using the immutable local request identity. Process valid same-tick completion before the dwell timeout, and stop before either. The first accepted event ends the dwell, cancels any pending timeout and retires the completion identity. Duplicate, stale or post-stop completions have no effect. Preserve constant-speed movement continuity. For the first runtime variant only, a local stop samples and holds the position on the active segment at the stop time, cancels the phase timer and ends the current mission. Restart leaves the vehicle parked without restarting the ended mission. C0 must prove the selected mobility owner can hold and cancel as specified. Subsequent mission activation needs a separate contract.

**Verification and expected result:** `tests/module/UnderwaterMissionMobility_1.test`: start, dwell, sample completion, timeout, exact waypoint, stop/start, no double event; positions independently computed. In the 2 m/s first-leg fixture stop at t=5 s and restart at t=7 s, then check position (10,0,-10) m at 5, 7 and 9 s. Confirm the original t=10 transition neither fires nor reschedules. In a separate branch fixture arrive at (20,0,-10) m at 10 s and dwell until completion or the 13 s timeout. Prevalidate both 2 m/s next legs to (20,10,-10) m on completion or (20,-10,-10) m on timeout. Completion at 12 s gives (20,4,-10) m at 14 s. With no valid completion, expect (20,-4,-10) m at 15 s. Completion exactly at 13 s gives (20,4,-10) m at 15 s and one transition. Repeat with an unmatched completion during the dwell and a duplicate after a valid transition. If stop and matching completion coincide at 13 s, expect no next leg and the parked corner position at 15 s.

**Review artifact and scope:** Module test, no network protocol change.

**Executed:** `UnderwaterMissionMobility` owns the native phase transitions.
It accepts a local completion for the emitted dwell request ID and supports
stopping and restarting through the existing lifecycle controller. Phase
decisions run after normal-priority local producers at the same tick.
The [runtime mission evidence](../../doc/project/evidence/model/acoustic/auv-mission-design.md#runtime-mission)
records the tested bounds and event order.

### U13-C3 — `power: model configured survey propulsion energy`

**Depends on:** C1; C2 optional. **Change / ownership:** Reuse a power consumer or add a phase consumer. For C1 replay use its prescribed phase timeline. A C2 runtime configuration may use C3 only with the qualified live mission phase transition and termination events as its power inputs. Mission termination sets movement power to zero immediately and cancels future phase-power updates. Energy accounting does not trigger lifecycle actions.

**Verification and expected result:** `UnderwaterPropulsionEnergy_1.test`: constant 20 W for 10 s = 200 J (synthetic), dwell, additive radio power, lifecycle and storage accounting.

**Review artifact and scope:** Module/energy test.

Assert 63 J over 18 and 25 s, 40 J on [0,10], no motion after final waypoint, no change to position when energy counter enabled. For an optional C2/C3 combined case, stop the 4 W moving phase at 5 s, hold at zero movement power over restart at 7 s, and verify 20 J through the original segment boundary at 10 s.

The combined C2/C3 path uses the live mission phase signal to set movement
and dwell demand. The native fixture checks timeout, early completion,
stop, crash and restart, including stop at the sample deadline.
[Live propulsion evidence](../../doc/project/evidence/model/acoustic/auv-mission-design.md#live-propulsion-accounting).

### U13-C4 — `mobility: qualify prescribed current and external mission replay`

**Depends on:** C1. **Change / ownership:** Optional offline drift/current generator; investigate external 3D trace protocol, versioned schema and causality; propose later runtime co-simulation separately.

**Verification and expected result:** From (0,0,-10) m use through-water velocity (1,0,0) m/s and current (0,0.5,0) m/s for 4 s. Expect (2,1,-10) m at 2 s and (4,2,-10) m at 4 s. With zero current expect (4,0,-10) m. Reject a drift segment crossing a dry cell even when both endpoints are wet. Check deterministic replay and invalid coordinates. Missed-step handling belongs only to the external replay investigation.

**Review artifact and scope:** Offline/module validation only.

**Qualification outcome:** A complete recorded 3D position trace can
use the existing U5 import and BonnMotion playback path once the
producer's coordinate frame, tick scale and sample coverage are
established. Treat a fixed-step capture as incomplete if any required
step is absent. Reject it before publishing playback input. Keep live
co-simulation deferred until a 3D producer, its boundary exchange and
its failure policy can be qualified together.
[External 3D replay qualification](../../doc/project/evidence/model/acoustic/auv-mission-design.md#external-3d-replay-qualification).

### U13-C5 — `maritime: demonstrate oceanographic sampling mission`

**Depends on:** C1 for mobility-only configuration; existing U4 acoustic networking for communication configuration; C3 for energy results; accepted U9 for DTN-only optional configuration; C2 optional. **Change / ownership:** Add showcase with seabed sensors, prescribed survey, real acoustic observations; optional U9 store-carry-forward; no dependency on unimplemented modules.

**Verification and expected result:** For mobility-only, check distance traveled, dwell and final hold, Qtenv/Cmdenv sampled position equivalence and the feature-only run. Check actual collection counts and delay only in a communication configuration, and energy only in a C3-enabled variant; no orientation claim.

**Review artifact and scope:** No new protocol; user docs.

**Executed:** The opt-in live propulsion showcase plots mission phase,
power demand, and energy used. Timeout parks at 18 s and consumes 63 J.
Early completion parks at 17 s and consumes 62 J. Debug and release
agree with the integrated power and storage measurements.
[Showcase](../../showcases/underwatermobility/README.md#live-propulsion-accounting).

## 5. Acceptance and closeout

The mobility-only core closes when a reproducible 3D civilian survey follows the prevalidated legs, respects clearance, pauses at the specified dwell, and holds its final position. The separate U4 communication configuration must record real packet deliveries. Dynamic transition, if implemented, is driven by actual local event and maintains position continuity. No physical navigation or hydrodynamics claim.

**Coverage limits / blockers:** Prescribed, simulation-only civilian
missions. The prescribed current is a configured vector. External
recordings need producer-specific frame and tick evidence. Live 3D
co-simulation additionally needs a producer and a qualified boundary
and failure contract.

Before approval, review each commit against the design review map and PLR-GROUNDED/SCOPE/DESIGN/VERIFICATION. C0 results must be incorporated into this plan, not held only in chat. Mark core/optional gates completed, blocked or deferred; link actual test and source evidence. Do not declare the entire package complete merely because one scenario runs.
