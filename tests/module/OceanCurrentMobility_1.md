# Why the buoy and its antenna move at different speeds

[OceanCurrentMobility_1.test](OceanCurrentMobility_1.test) places an antenna
1 m forward of a buoy's centre. Both drift along +X at 0.25 m/s. A fixed
90° heading puts the forward direction along +Y and the pitch axis along
−X. This makes the test sensitive to a rotation applied in the wrong frame.

The buoy rises and falls by 0.75 m and pitches through ±30° every 8 s.
At 2 s, the centre has risen to −4.25 m. Positive pitch puts the antenna
0.50 m below the centre, so it only reaches −4.75 m.

```text
    Z ↑       Side view at 2 s
      │
−4.25 │  centre ● · · · · · · · ┐
      │          ╲ 30°          │
      │             ╲           │ 0.50 m
      │                ╲ 1 m    │
−4.75 │                   ╲     ● antenna
      └─────────┬───────────────┬────→ Y
                0             0.866 m
```

For time `t` in seconds, let `ω = π/4` radians per second and
`p = (π/6) sin(ωt)` radians. The expected antenna offset in metres is
`(0, cos p, −sin p)`. Its derivative is `(0, −sin p, −cos p) dp/dt`.
Adding this derivative to the centre velocity gives the antenna velocity.
At startup the centre rises at 0.589 m/s, while the antenna rises at
0.178 m/s. The two vertical velocities reach zero together at 2 s.

The test checks all three position and velocity components at 0, 1, 2, 4,
6 and 8 s. The 1 s sample catches errors when both pitch and pitch rate
are nonzero. A second buoy with the default zero amplitudes keeps its
original depth and its full 1 m offset along +Y. Separate startup checks
reject a zero period, either negative amplitude and automatic heading
alignment (`faceForward=true`) with nonzero pitch.

These are prescribed motions in a uniform current. The fixture checks
the geometry and timing without modelling the buoy's response to sea state.
