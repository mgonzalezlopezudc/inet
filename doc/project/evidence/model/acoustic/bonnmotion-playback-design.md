# BonnMotion underwater playback probe

> **Kind:** decision · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [U5 environment plan](../../../../../plan/pending/u5-environment.md)

The OMNeT++ 6.5 debug probe loaded `src/libINET_dbg.so` from checkout `f3c7037508d3de6118de629f0e7204e58796ce07`. Its instrumentation subclass invoked the production `BonnMotionMobility` initialization and movement routines. It logged protected position and velocity immediately after `LineSegmentsMobilityBase::initializePosition` returned and again after the inherited initialization stage. The probe, input traces and logs are retained at `/tmp/inet-u5-probe/`.

| Trace and resolution | Observed production result |
|---|---|
| `0 0 0 -10 5 0 0 -10 15 0 0 -30`, nanoseconds | Before the inherited WATCH expressions, the position was `(0,0,0)` and velocity was `(NaN,NaN,-inf)` with a zero-time target. The position and velocity became `(0,0,-10)` and zero later in initialization, when a watched getter advanced the zero-time transition. At 5 s velocity changed to `(0,0,-2)` m/s. At 15 s the node reached depth 30 m and reported zero terminal velocity. |
| `5 0 0 -10 15 0 0 -30`, nanoseconds | At initialization the node was at z=0 with velocity −2 m/s. It reached z=−10 m at 5 s, and z=−30 m at 15 s. It did not hold the first depth before its first timestamp. |
| `0 0 0 0 8.5 0 0 -10 9 0 0 -20`, attoseconds | The first zero-time target had nonfinite velocity. At 8.5 s the node selected the final segment. The last event at 9 s failed with `simtime_t: overflow subtracting 9 from -1`. |

`BonnMotionMobility::setInitialPosition()` assigns only x and y. The inherited segment initializer selects the first waypoint and divides by its target time minus the current time. At a final knot the inherited move path calls `setTargetPosition()`, which sets the sentinel `nextChange=-1`, then subtracts the current time from that sentinel before computing velocity.

The trace cache reads each decimal field through `std::stringstream >> double`. At nanosecond resolution, the decimal timestamps `100000000.000000000` and `100000000.000000001` both loaded as the same double and the same tick. The timestamps `1000000.000000000` and `1000000.000000001` converted to consecutive ticks, but their loaded-double subtraction was `1.0477378964424133e-9` s. For a one-metre segment, the model's double-based maximum-speed calculation gives about 954437177 m/s while the tick-based segment speed is 1000000000 m/s. At microsecond resolution, `1.000000000` and `1.000000001` both converted to tick 1000000. The proposed preflight must reject each of these conditions rather than silently round or understate the runtime speed bound.

## Bounded repair contract

The observed faults can be corrected within `BonnMotionMobility.h` and `.cc`, leaving the shared segment base unchanged. Its position initializer can invoke `MobilityBase::initializePosition()` to preserve position validation and the initial state signal, initialize the entire first waypoint, and consume a first tuple at the current simulation time before calculating any derivative. A first tuple in the future holds the full first position with zero velocity until that timestamp. A one-point trace holds its only position.

Its `move()` override can retain the existing linear interpolation and boundary checks, but after selecting a target it must check the terminal state before computing a time difference. A terminal trace sets zero velocity and leaves no pending mobility timer. Knot behavior remains right-continuous. A focused regression must sample internal state before WATCH evaluation as well as positions and velocities before and after the delayed start, at knots, during vertical motion and after the final knot. Include a 2D control and the attosecond final-knot case.

The maintainer approved the bounded BonnMotion-only repair on 2026-12-11. The source now initializes all three coordinates and prepares the first segment before emitting the initial mobility-state signal. Its local move override handles the stationary terminal state without arithmetic on the sentinel. The shared segment base remains unchanged. The module fixtures `BonnMotionInitialSegment_1.test` and `BonnMotionFinalAttosecond_1.test` exercise an initial-signal subscriber, pre-WATCH state, 3D delayed hold, a 2D track, a single point, knot samples and the 9 s attosecond endpoint. A temporary debug executable compiled the production implementation with a test-only class rename, and the fixtures passed there. The final repository fixtures link the production class directly and require the current integrated library.

The [offline preparation script](../../../../../examples/mobility/maritime/scripts/prepare_underwater_track.py) quantizes timestamps, checks the selected runtime conversion and rejects a track whose model maximum speed underreports the maximum runtime segment speed. Its tests exercise the timestamp and speed counterexamples above, delayed start, depth signs, invalid rows, bathymetry crossing and preservation of an existing output after a rejected replacement.

## MobileNodes fingerprint investigation

The release `examples/janus`, `MobileNodes`, run 0, seed set 0 and 30 s
`tplx` expectation is `fc70-fefc`; the repaired model calculated
`3ac0-a47d`. A matched scratch comparison built the old BonnMotion source from
commit `6e6b1a48fc` as a separately named mobility class and loaded it as a
plugin against the same current release INET library. Only the mobile node's
mobility type was switched; all other model code and configuration were held
fixed. The old implementation restored `fc70-fefc`, while the repaired
implementation produced `3ac0-a47d`. This is a source-isolated comparison,
not an independently built historical full INET library.

| Case | `tplx` | Events | Transmissions / received baseline packets | First two propagation delays |
| --- | --- | ---: | ---: | --- |
| MobileNodes, old BonnMotion | `fc70-fefc` | 483 | 6 / 6 | 0.1 s, 0.2 s |
| MobileNodes, repaired BonnMotion | `3ac0-a47d` | 482 | 6 / 6 | 0.1 s, 0.2 s |
| PointToPoint, stationary control | `c15c-5ff5` | 182 | 6 / 6 | 0.1 s, 0.1 s |

The normalized event sequences differ by one event: the old class schedules a
`move` event at t=0 before the application's initial event, whereas the repair
consumes the initial zero-time waypoint during initialization. All six
transmission, reception-attempt and successful-reception log lines match
between the MobileNodes cases. The PointToPoint fingerprint also remains
`c15c-5ff5` when the scratch old-class plugin is loaded. These results explain
the observed fingerprint difference in this configuration; they do not prove
equivalence for other traces or configurations.

The maintainer approved the single MobileNodes run-0, 30 s `tplx` update
from `fc70-fefc` to `3ac0-a47d`. The update changed only the fingerprint
value in `tests/fingerprint/store.json`. All three stored JANUS `tplx`
checks and both `~tND` checks passed at run 0 in release mode. Scratch source, event logs and
scalar/vector results are in `/tmp/inet-bonn-ab/`. The compared release
library had SHA-256 `cb9131039f613d9b79cb1c7d336b51294a5a671f514d3de84ec06858fbca36a7`.
The prior
full-run log reported the old fingerprint passing before the repair, while
the integrated release run reported the new mismatch. Statistical results
from the initial integrated run used fallback baseline `9b2754`, so their
reported differences used a different reference. A rerun against the
resolved statistical baseline `d270d7a166bbde26a50fc5f300839da715a5da2c`
passed all three JANUS cases after making the adaptive estimate vector
explicitly opt-in in the example.

## 2D startup compatibility

The broader release run found that removing the time-zero event also
changed `BonnMotionMobility2` in `examples/mobility` from `5e8f-b884` to
`876d-0bee` for `tplx`. The 100-host trace starts 76 tracks at time zero.
The original checkout reproduced `5e8f-b884`. Retaining the startup
notification for 2D playback, after the first real segment has been
initialized, restored `5e8f-b884`. The module fixture observes both 2D
notifications at time zero with a finite initial segment velocity.
The 3D `MobileNodes` fingerprint remained `3ac0-a47d`.

The `showcases/mobility/basic` visual control calculated `f33e-b933/tyf`
on both the starting checkout and the repaired checkout against stored
`92de-cb56/tyf`. Its stored value remains in place. The matched logs are
`fingerprint-bonnmotion-base.log` and `fingerprint-bonnmotion-trial.log`
in the closeout run directory.
