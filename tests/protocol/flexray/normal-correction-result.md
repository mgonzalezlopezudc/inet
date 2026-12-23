# Normal clock correction result classification (C2a)

PS10 Figures 8-18, 2-17 (`NORMAL_ERROR_CHECK`), and 2-18 (`PASSIVE_ERROR_CHECK`) produce one combined `zSyncCalcResult` with precedence `EXCEEDS_BOUNDS > MISSING_TERM > VALID`. An `EXCEEDS_BOUNDS` result transitions directly to `HALT` or `NORMAL_PASSIVE` without modifying `missingDoubleCycles`, while odd `MISSING_TERM` cycles increment it up to the passive/fatal thresholds and saturate at `gMaxWithoutClockCorrectionFatal - 1` when halting is disabled in `NORMAL_PASSIVE`.

The bounds cases introduce a 400 ns offset. The controller limits the correction to 15 ticks of 25 ns each, so the mixed odd cases shift the next cycle boundary by 375 ns.

| Case | Scenario | Result |
|---|---|---|
| Mixed odd (`halting=false`) | Cycle 0 is omitted. Cycle 1 sends at `5,014.400 µs` (`EXCEEDS_BOUNDS` offset + `MISSING_TERM` rate) | `NORMAL_PASSIVE` at `10,010.375 µs` with `missingDoubleCycles == 0`. The counter reaches `1` after cycles 2/3 |
| Control (`halting=true`) | High offset bound; cycles 0–3 omitted | `NORMAL_PASSIVE` at `10.010 ms` (`1`); `HALT` at `20.010 ms` |
| Mixed odd (`halting=true`) | Cycle 0 is omitted. Cycle 1 exceeds offset bound | Immediate `HALT` at `10,010.375 µs` with `missingDoubleCycles == 0` |
| Even bounds (`halting=false`) | Cycle 0 sends at `14.400 µs` | `NORMAL_PASSIVE` at `5.010 ms` with `missingDoubleCycles == 0` |
| Passive saturation (`fatal=2`) | `halting=false`; cycles 0–5 omitted, then valid sync pair in cycles 6/7 | `missingDoubleCycles` saturates at `1` through cycles 2–5 and resets to `0` after cycle 7 |

- Protocol test: [FlexRayNormalCorrectionResult.test](FlexRayNormalCorrectionResult.test)
