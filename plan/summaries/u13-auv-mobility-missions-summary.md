# U13 — AUV mobility and civilian survey missions: human-readable summary

**Revision 21 — proposed.**

**Purpose.** Add deterministic kinematic mission components for environmental survey and sensor collection, reusing INET mobility, coordinate and energy infrastructure without claiming vehicle dynamics fidelity.

**Starting point.** The historical review at `6c188f9476` identified the following infrastructure. Confirm each dependency against the accepted implementation parent. [doc/project/evidence/model/acoustic/environment-results.md](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/doc/project/evidence/model/acoustic/environment-results.md), [doc/project/evidence/model/acoustic/environment-coordinates.md](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/doc/project/evidence/model/acoustic/environment-coordinates.md), [src/inet/applications/aiscosimulation/MaritimeCoSimulationCoordinator.ned](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/src/inet/applications/aiscosimulation/MaritimeCoSimulationCoordinator.ned).

## What will change

Core: prescribed waypoint survey, dive/surface and repeated sampling tracks using existing mobility components where possible; offline prescribed kinematics. Optional electrical propulsion energy. Optional runtime civilian mission transitions on explicit sample completion; prescribed current field; external mission replay probe. No hydrodynamic controller, real vehicle actuation, covert missions, or operational navigation guidance.

## Example

A synthetic 30 m survey at 2 m/s with a 3 s dwell ends at 18 s. Position holds thereafter; the optional movement-energy accounting consumes 63 J at 18 and 25 s, with zero post-mission movement power. The optional runtime variant holds its position after stop and restart. The generator rounds accumulated time at each waypoint. In the optional drift example the vector sum of current and through-water velocity determines the endpoint. U5 applies the configured surface elevation when converting depth to z. Core playback supplies position; directional optical experiments require separately qualified attitude.

```mermaid
stateDiagram-v2
  [*] --> SurveyLeg1
  SurveyLeg1 --> Dwell: 10 s
  Dwell --> SurveyLeg2: 3 s
  SurveyLeg2 --> Hold: 5 s
  Hold --> [*]
```

Illustrative expected behavior, not an executed simulation result.

## How development will proceed

| Step | Purpose | Prerequisite |
|---|---|---|
| U13-C0 | plan: qualify existing mobility reuse for underwater missions | none |
| U13-C1 | maritime: prepare reusable civilian underwater survey tracks | C0 offline reuse approval |
| U13-C2 | mobility: add event-driven underwater survey mission transitions | C0 runtime approval; C1 |
| U13-C3 | power: model configured survey propulsion energy | C1; C2 optional |
| U13-C4 | mobility: qualify prescribed current and external mission replay | C1 |
| U13-C5 | maritime: demonstrate oceanographic sampling mission | C1 for mobility-only configuration; existing U4 acoustic networking for communication configuration; C3 for energy results; accepted U9 for DTN-only optional configuration; C2 optional |

Mobility-only showcase runs without acoustic/Power/DTN; separate communication and energy variants require their own dependencies. No implicit heading for vertical or stationary motion.

## What a successful result looks like

A reproducible offline survey follows prevalidated legs, respects clearance, pauses at the planned dwell, and holds its final position. Real packet deliveries are required only for the separate U4 communication configuration. Dynamic transition, if implemented, is driven by actual local event and maintains position continuity. No physical navigation or hydrodynamics claim.

**Dependencies:** U5 core; U4 for communication showcase; U9 optional.

**Important limits:** Offline playback core, attitude not implied, optional propulsion accounting does not change motion.

**Technical references:** Use the U5 local frame and depth convention; [GEBCO data terms](https://www.gebco.net/data-products/gridded-bathymetry/terms-of-use) for qualified grids; [MOOS-IvP](https://oceanai.mit.edu/moos-ivp/pmwiki/pmwiki.php) as potential external civilian robotics interoperability reference, not a normative INET mobility standard. No assumption of navigation-grade bathymetry or physical vertical-datum accuracy.

[Detailed implementation plan for agents](../pending/u13-auv-mobility-missions.md). This is a proposed plan, not a report of new implementation or completed experiments.
