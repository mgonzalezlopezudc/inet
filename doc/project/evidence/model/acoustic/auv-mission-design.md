# Offline underwater survey track qualification

> **Kind:** report · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [U13 plan](../../../../../plan/pending/u13-auv-mobility-missions.md), [underwater coordinates](environment-coordinates.md)

The U13 offline path translates survey waypoints to a U5 depth track. The
generator computes the Euclidean leg length and divides by the configured
speed. It accumulates leg durations and explicit dwells in decimal arithmetic
with 80 digits of precision, then rounds each absolute knot to the output
track scale with ties to even. A repeated coordinate creates a hold only
when its dwell is positive. Repeating the pattern includes a leg back to
the first point at the beginning of each repetition after the first.
The optional start offset must be an exact track tick. A moving leg must
retain distinct endpoints after conversion to playback coordinates.

The U5 preparation path validates the frame and extent, checks every point
and segment against the supplied grid, converts depth to `surfaceZ - depth`
and preflights timestamps and maximum speed against BonnMotion. The survey
generator publishes the trace atomically after validation. The companion
report on standard output declares the frame and lists each segment's
effective speed after quantization. The simulation uses the prepared times
and positions rather than the generator's nominal speed.

In [BonnMotionMobility](../../../../../src/inet/mobility/single/BonnMotionMobility.cc),
local initialization loads the file as binary64 values and computes the
maximum speed. Mobility initialization selects the first segment. At each
knot the module selects the next position and calculates the constant
velocity from the remaining displacement and the segment's tick duration.
At the final knot it sets velocity to zero and holds position. A test
observer uses the public `IMobility` position query with priority after
the mobility event at shared ticks. The survey interface reports positions
in the local frame. Directional use requires separate attitude inputs.

The synthetic reference travels from (0,0,−10) to (20,0,−10) at 2 m/s,
dwells between 10 and 13 s, reaches (20,10,−10) at 18 s, and holds there
at 25 s. A uniform 11 m deep synthetic grid provides 1 m clearance.
The [module fixture](../../../../../tests/module/UnderwaterSurveyTrack_1.test)
asserts seven positions using the same trace bytes expected by the Python
generator test. The tests also exercise a vertical leg, a nonzero surface
elevation, repeated visits, collapsed times, and a dry cell between wet
endpoints.

Dynamic mission transitions, propulsion accounting, external replay and
current-driven motion have separate U13 gates. The synthetic grid qualifies
the simulation's clearance calculation within the U5 coordinate convention.

### Runtime mission

The public position query of [MovingMobilityBase](../../../../../src/inet/mobility/base/MovingMobilityBase.cc)
calls `moveAndUpdate()`. At a segment boundary the same query can enter
`LineSegmentsMobilityBase::move()`, which selects the next target before
returning the position. Putting dwell completion or timeout in that
transition would make outcome selection depend on which module first
queries position at the boundary. The runtime control needs its own
discrete events. Position sampling should only evaluate the current leg
or return its endpoint, even at its final tick.

The dedicated [mission mobility module](../../../../../src/inet/mobility/single/UnderwaterMissionMobility.ned)
owns the approach, dwell, departure and parking events. A position read
interpolates the current leg at the absolute simulation time. At the end
of a leg it returns the endpoint even if the phase event is still pending.
Mission phases are advanced only by the phase timer or a lifecycle stop.
The module exposes one local sample request during its lifetime. A
completion carries that request ID on a direct input gate. Once the dwell
ends or the vehicle parks, further completions have no effect.

Phase timers run at priority 1, after normal-priority operation and
completion events at the same tick. Producers must deliver same-tick
commands before that phase event. A matching completion advances the
dwell timer, while a lifecycle stop immediately samples the current
position, cancels the phase timer and parks. Restart leaves the parked
position in place. The model accepts endpoints and durations for prepared
legs. It checks finite coordinates, a configured constraint box and
representable event times. Check every possible branch against the
bathymetric grid before running the mission.

For the [native fixture](../../../../../tests/module/UnderwaterMissionMobility_1.test),
the offline survey generator checked both departure branches against a
uniform 11 m tank with 1 m clearance at 10 m depth. Both traces have
waypoints at 0, 10, 13 and 18 s, with 2 m/s during each moving leg. The
runtime fixture checks the early completion, deadline completion and
timeout branches, both same-tick stop and completion orders, and the
stop at 5 s with restart at 7 s. It reads position at the approach
boundary and at the dwell deadline before the phase timer. It also checks
the number and timing of mobility state changes to detect an extra
departure or a stale timer. Fake GUI runs use the same controls with
display updates enabled. Propulsion integration and external
co-simulation are outside this mission variant.

Debug and release builds passed. The mission test passed all twelve
scenario and display-mode combinations in both the full debug library
and an isolated debug build with only Mobility enabled. The full debug
run also passed the survey track, propulsion accounting and two
BonnMotion timing controls. The generated branch tracks, feature list
and native logs are in `/tmp/inet-underwater-mission.55imkH/`.

## Reproduce the offline tests

```sh
python3 -B -m unittest discover -s examples/mobility/maritime/scripts -p test_generate_survey_track.py -v
```

## Executed playback checks

On 2026-12-11, native `opp_test` in OMNeT++ 6.5.0 debug mode passed
`UnderwaterSurveyTrack_1.test`, `UnderwaterTrackMobility_1.test`,
`BonnMotionInitialSegment_1.test` and `BonnMotionFinalAttosecond_1.test`
against the current parent library. Both Cmdenv survey runs reported
`verifiedPositions = 7`. Running the same fixture in Qtenv with normal
animation also finished at 26 s and reported seven verified positions.
The debug test work directory was `/tmp/inet-u13-parent.kpvKK6`.

The survey fixture also passed against the previously built U5 feature-only
debug library. The isolated build enabled Mobility, the underwater mobility
example feature, IPv4, UDP and Loopback. Its older BonnMotion implementation
failed the newer 2D initial-signal test. The current-parent debug library
passed that control. The feature-only work directory was
`/tmp/inet-u13-survey.FLPEvD`.

The mobility-only `waypoint-mission.ini` showcase used the same leg and dwell durations in the bathymetry example's coordinate frame. The offline generator reproduced the checked-in trace exactly and validated its full segments against 1 m clearance. The showcase reached 26 s in both the current debug build and the U5 feature-only debug build. Artifacts are in `/tmp/tmp.g2wZvA0fBB`.

The prescribed-current generator also accepts a through-water velocity vector on each interval. Six focused tests cover the existing passive drift cases, vector addition, the zero-current control, malformed rows and atomic refusal of a motion segment crossing a dry cell.

The Power feature's opt-in survey consumer can follow a finite list of configured phase start times and powers. Enter the start times from the prepared survey and end with zero power. It registers with regular electrical storage. Native debug `UnderwaterPropulsionEnergy_1.test` checked 40 J at 10 s and 63 J at 18 and 25 s while BonnMotion followed the planned positions. A separate 1 W load verified additive accounting and an independent 20 W load for 10 s consumed 200 J. Artifacts are in `/tmp/inet-survey-energy.HbWgFO`.

### Live propulsion accounting

Set `SurveyPropulsionEnergyConsumer.missionModule` to an
`UnderwaterMissionMobility` instance and configure `movingPower` and
`dwellPower`. The consumer subscribes to the mission's initial phase and
its subsequent phase changes. Approach and departure use moving power,
sampling uses dwell power, and parking sets demand to zero at the
transition. A stop or crash parks the mission. Restart leaves it parked.
The energy storage integrates the preceding demand up to each transition.

The [live propulsion fixture](../../../../../tests/module/UnderwaterMissionPropulsion_1.test)
uses synthetic demands of 4 W while moving and 1 W while sampling. The
timeout route reproduces the prepared schedule at 40 J by 10 s and 63 J by
18 s, with no further consumption by 25 s. Completion at 12 s uses 62 J
through its departure. Stop or crash at 5 s leaves consumption at 20 J
through restart and the cancelled approach boundary. Stop at the dwell
deadline takes precedence over a simultaneous sample completion and
holds consumption at 43 J.

The [live propulsion showcase](../../../../../showcases/underwatermobility/README.md#live-propulsion-accounting)
runs the same live accounting with a 10 s approach and two departure
branches. A local timer responds to the actual sample request after
2 s in the early-completion run. The two configurations ran through
26 s in debug and release. The phase and power vectors changed at
0, 10, 13 and 18 s for timeout and at 0, 10, 12 and 17 s for early
completion. Integrating power reproduced storage depletion of 63 J
and 62 J, respectively. Both modes generated identical plots.

The [survey collection configuration](../../../../../showcases/maritimegateway/survey-collection.ini) adds acoustic networking in the separate maritime gateway showcase. In debug run 0 the stationary sensor generated three 11 B payloads, and the moving survey application recorded three unique deliveries and 33 B. The recorded delays were 0.889399834, 0.891549205 and 0.894856181 s. An independent calculation using 0.876 s of airtime and the departure distances at 1, 6 and 11 s agreed within 1 ns. Raw scalars and vectors are in `/tmp/inet-survey-collection.hfuO79`.

## External 3D replay qualification

The AIS coordinator needs the sequential scheduler, a sea-level
anchored WGS84 scene and an `ExternalSegmentMobility` instance per
identity. Its first interval uses configured motion. At each barrier
it sends the boundary state, requires the matching step and raw tick,
prepares every next segment, then installs all segments before
publishing any mobility notification. `STATE` and `MOVE` carry
horizontal quantities and yaw. The coordinator requires initial and
endpoint elevation zero, and `ExternalSegmentMobility` independently
rejects nonzero vertical velocity. Its loopback response deadline
is monotonic wall time and aborts a failed exchange.
[Coordinator initialization and exchange](../../../../../src/inet/applications/aiscosimulation/MaritimeCoSimulationCoordinator.cc#L177) · [Segment validation](../../../../../src/inet/mobility/single/ExternalSegmentMobility.cc#L43).

`UnderwaterMissionMobility` owns its 3D endpoints and phase timer. A
local completion event can select the departure leg while the mission
is dwelling. Replacing mission motion with externally supplied
intervals would require a separate owner and a contract for the phase
and sample-completion events used by propulsion and collection.
[Mission phase transitions](../../../../../src/inet/mobility/single/UnderwaterMissionMobility.cc#L159).

### Recorded track decision

Use the existing U5 preparation and BonnMotion replay path for a
complete external position track that can be transformed into the
scenario's local frame. The producer-specific import step must declare
identity, axis convention, units, surface datum, exact tick scale,
capture origin and covered horizon. Preserve the capture and its
provenance alongside the converted trace. Convert raw ticks to exact
decimal relative seconds and convert the vertical coordinate to
positive depth exactly once before U5 preparation. The existing
preparer checks frame and surface metadata, segment clearance, tick
representability and loader round trips. It atomically publishes the
prepared trace after these checks.
[Track preparer](../../../../../examples/mobility/maritime/scripts/prepare_underwater_track.py#L46).

A future adapter for a fixed-step recording must verify one sample
for every identity at every declared boundary, including the first
and last. Reject a missing, repeated, misplaced or late step before
producing any track. BonnMotion interpolates between valid position
knots and therefore cannot diagnose a missed step. Test a valid
capture and versions with one interior step removed, one repeated
step, one shifted tick, one mismatched identity and one mismatched
frame. Each invalid control must preserve any previously published
output. Variable-rate waypoint captures need timestamps and their own
sampling contract.

Live 3D co-simulation remains gated on a specific producer, a
versioned boundary exchange in a qualified frame, and explicit
atomicity, missed-step and failure behavior. Keep the existing AIS
planar protocol for its present callers. A future live fixture must
show that prompt and delayed arrivals of the same valid reply commit
the same interval at the same simulated tick. For malformed or
missing replies, assert no partial install or notification and verify
the selected failure disposition. Require a recorded transcript to
replay with identical boundary states and effective simulator inputs.
These are proposed acceptance cases for a future interface.

### Executed controls

The existing planar process fixture passed motion, stream-boundary,
atomic refusal and record/replay controls in debug. A separate
`MotionOnly` control expanded the vertical mobility bounds to
include −20 m and set the initial elevation there. The coordinator
still refused the run with `Initial segment exceeds local geometry`
during initialization. Reproduce the four planar checks from
`examples/aiscosimulation` with the feature-enabled debug build.

```sh
INET_AIS_COSIM_INTEGRATION=1 python3 -B -m unittest -v \
  test_cosimulation.ProcessTests.test_motion_only \
  test_cosimulation.ProcessTests.test_controller_stream_boundaries \
  test_cosimulation.ProcessTests.test_rejected_batch_emits_no_mobility_notifications \
  test_cosimulation.ProcessTests.test_operational_record_replay
```

In the recorded-position control, the existing synthetic
`vertical.csv` prepared to the checked-in trace byte for byte with a
1 m clearance bound, and all five U5 preparer tests passed. The
waypoint showcase replayed that trace through 26 s in debug and
release. A temporary variant of the native playback fixture sampled
`(50,50,z)` at 0, 5, 10, 15, 20, 25 and 26 s. Both builds reported
the expected z values of −20, −30, −40, −30, −20, −20 and −20 m,
with vertical velocity switching from −2 to +2 m/s at 10 s and
holding zero from 20 s onward.

Removing the 10 s row still passed U5 preparation and produced only
the two identical −20 m endpoint positions. For a fixed 10 s producer
this would hide a missing capture and erase the entire dive. It
confirms why the producer-specific step coverage check belongs before
generic preparation. Outputs and the temporary probe are under
`/opt/workspace-opt/inet-u13-cosim.w7MQRK/`.
[Prepared input and reproduction](../../../../../examples/underwatermobility/README.md) · [Native probe template](../../../../../tests/module/UnderwaterTrackMobility_1.test).
