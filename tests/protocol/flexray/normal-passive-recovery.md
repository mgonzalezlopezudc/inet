# Automatic recovery from NORMAL_PASSIVE (C2)

When `pAllowPassiveToActive > 0` (`0..31`), `NORMAL_PASSIVE` nodes follow PS10 Figure 2-18: odd `VALID` pairs reset `missingDoubleCycles` and increment `passiveRecoveryPairs` up to `pAllowPassiveToActive - 1`, any `EXCEEDS_BOUNDS` (even on an even cycle) or odd `MISSING_TERM` resets `passiveRecoveryPairs` to `0` (when halting is disabled), and recovery to `NORMAL_ACTIVE` requires at least `1` remote same-channel startup pair when `pKeySlotID != 0` or `2` distinct remote pairs otherwise. Stopping or crashing clears `passiveRecoveryPairs`.

| Case | Outcome |
|---|---|
| `disabled` (`0`), `ord1` (`1`), `ord2` (`2`) | Disabled stays passive; `ord1` and `ord2` resume TX in slot 3 at `20.084 ms` and `30.084 ms` after suppressing passive cycles |
| `insuff`, `coldstart` (`pKeySlotID=4`) | Ordinary node needs two remote startup IDs; coldstart node recovers with one remote ID at `20.010 ms` |
| `redundant`, `mismatch` | Dual-channel reception of one ID counts once; A-even/B-odd reception forms no startup pair |
| `missReset`, `evenBoundsReset`, `fatalMissing` | Odd `MISSING_TERM` and even `EXCEEDS_BOUNDS` reset `passiveRecoveryPairs` to `0`; fatal missing halts at `40.010 ms` |
| `wrap`, `startupRangeOk`/`Bad`, `syncOnly` | Cycle wrap `60..63->0..1` recovers at `30.010 ms`; `+4` ticks qualifies (`20,010.100 µs`) while `+5` ticks and `startup=false` stay passive |
| `lifecycle` | Stopping and restarting clears `passiveRecoveryPairs`, requiring two fresh pairs at `55.010 ms` |

- Protocol test: [FlexRayNormalPassiveRecovery.test](FlexRayNormalPassiveRecovery.test)
- Configuration module test: [FlexRayInvalidConfiguration_1.test](../../module/FlexRayInvalidConfiguration_1.test)

With a threshold of two, `insuff` supplies only ID 1 in cycles 2–5. The next pair supplies both IDs and restores activity at 40.010 ms. Clearing all credit whenever an identity is missing would delay recovery. In `oddBoundsReset`, an excessive offset in cycle 5 instead clears the earlier credit. After following the adjusted grid, the node must remain passive at 41 ms and be active at 51 ms.
