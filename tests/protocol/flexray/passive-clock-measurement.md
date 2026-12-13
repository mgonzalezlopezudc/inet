# Passive clock measurement initialization (C1)

PS10 Figure 8-13 (`INIT_MEASUREMENT`) initializes the local zero entry only in `SYNC` states on the configured channels of the current even/odd parity, never allocates a new local entry on an odd cycle, and excludes `NORMAL_PASSIVE`, `COLDSTART_GAP`, and integration-check states (`NOSYNC`). Figure 8-14 skips writing incoming frames with `localId` so own-ID frames cannot synthesize an odd-cycle pair after an active-even → passive-odd transition, and Figures 8-17/8-18 gate missing-term checks on whether the current cycle is `SYNC`.

| Case | Scenario | Result |
|---|---|---|
| Active control | Key-slot target receives `+4` microtick sync frame in cycle 0 (`NORMAL_ACTIVE`) | Offset correction is `+2` microticks |
| Passive midpoint | Target enters `NORMAL_PASSIVE` at `10.010 ms`; receives `+4` sync frame in cycle 2 | Offset correction is `+4` microticks without local-zero bias |
| Missing remote | Target omits cycles 0–2 | Enters `NORMAL_PASSIVE` at `10.010 ms`; cycle 2 reports `MISSING_TERM` (`1`) |
| Active-even / passive-odd | Cycle 0 deviation `+8` clips to `+3` (`EXCEEDS_BOUNDS`) entering `NORMAL_PASSIVE` at `5.010 ms`; cycle 1 deviation `+2` | Odd offset `+2` and damped rate `−4` (remote diff `−6`, damping `2`, no local pair) |

- Protocol test: [FlexRayPassiveClockMeasurement.test](FlexRayPassiveClockMeasurement.test)
- Unit test: [FlexRayClockCorrection_1.test](../../unit/FlexRayClockCorrection_1.test)
