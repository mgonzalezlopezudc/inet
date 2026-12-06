# SUMO mobility binding

A scripted session feeds the production scenario manager and three
predefined `SumoMobility` modules bound to vehicles `a`, `b`, and `c`.
An isotropic antenna uses the mobility of `a`. The probe queries motion
between traffic ticks and reads both sampled vehicles from inside a
synchronous mobility notification. [SumoMobility.test](SumoMobility.test)

## Normal run

| When | Expected observation |
| --- | --- |
| 50 ms, before the first sample | Vehicle `a`'s module is at its initial position `(1, 5, 0)` m, facing along positive Y with zero velocity and acceleration. |
| 100 to 400 ms, at each sample | SUMO headings of 90°, 0°, 270°, and 180° produce INET directions +X, +Y, −X, and −Y. Velocity is 5 m/s along the direction of travel and acceleration is 2 m/s² opposite it. The antenna reads the same pose as `a`'s mobility module. |
| 150 ms, between samples | The position is still `(20, 10, 0)` m and the motion values are still those published at 100 ms. |
| 200 ms, when `c` departs and arrives without an active sample | Its mobility module keeps its initial position `(3, 5, 0)` m. It stays stationary and emits no post-initialization mobility notification. |
| 550 ms, after the 500 ms arrival of `a` and `b` | Vehicle `a`'s module holds the last pose at `(23, 10, 0)` m facing along negative Y, with zero velocity and acceleration. |

During each active step, the notification from `a` arrives first. In that
callback the probe must already see `b`'s new position. This catches a partial
update where `a` has advanced but `b` still exposes the previous sample.

## Rejected runs

- At 100 ms, `a` reports 21 m/s against a 20 m/s bound. The manager rejects
  the step, leaves the snapshot at time zero, and leaves `a` at its initial
  pose. The probe sees no post-initialization mobility notifications.
- At 300 ms, `b` reaches `x = 13` m against a 12 m bound. The manager
  rejects the entire step. Both poses and the published snapshot stay at their
  200 ms values, and neither module emits a notification for the rejected step.

Both error cases check the diagnostic and confirm that the manager releases
the session. The antenna assertions use the production mobility interface,
with radio delivery exercised separately by the
[dynamic host test](SumoDynamicHost.md). [Run commands](README.md#running-the-checks)
