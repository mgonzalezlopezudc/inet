# Maritime regression test evidence

All ten selected fixtures passed in debug and release against the implementation
at `cba896617a`. Each build exercised 88 runs, including 16 scheduled-routing
configuration errors and one gateway restart error expected by the tests.
The eight fixtures under test detected all eleven deliberate implementation
faults in release. The other two fixtures were unchanged controls.

## Faults and observed failures

Each row changes one behavior. The case numbers are zero-based OMNeT++ runs.

| Fixture and case | Deliberate change | Observed failure |
|---|---|---|
| [VdesSlotClock_1](../../tests/unit/VdesSlotClock_1.test) | Use `>=` instead of `>` for the backward slot correction | Exact boundary of slot −3242250 mapped to the wrong slot. |
| [AisReportingMotion_1](../../tests/module/AisReportingMotion_1.test) | Copy course into heading | At rest the expected heading was 90°, while course was unavailable (3600). |
| [M13716AisClassBSoCourseChange](../../tests/protocol/ais/M13716AisClassBSoCourseChange.test) 1 | Disable the course-only exception in the MAC | Unexpected reservation migration at 274.613333333333 s. |
| Same fixture, 2 | Pass false for congestion when selecting cadence | The announced migrations and retirement of old slots failed the combined check. |
| [BundleAgent_1](../../tests/module/BundleAgent_1.test) 1 | Remove the live-record capacity check | Request 2 was accepted while the sole record was occupied. |
| Same fixture, 2 | Require strictly fewer bytes than the remaining budget | Request 1 was rejected despite an exact 61-byte fit. |
| Same fixture, 3 | Remove the retained-identity capacity check | Request 2 was accepted with the sole identity occupied. |
| [BundleScheduledRouting](../../tests/protocol/dtn/BundleScheduledRouting.test) 41 | Count every retained forwarding record as attempted | The offline agent had two submission markers instead of one. |
| [JanusInterruptedWake](../../tests/protocol/janus/JanusInterruptedWake.test) 2 | Suppress marker detection from 15 s onward | The sink reported a miss at 18.4 s after power returned. |
| [SyntheticMultiAnchorFailure](../../tests/protocol/ranging/SyntheticMultiAnchorFailure.test) | Omit the pending sequence comparison | A stale reply produced observation 3 at 2.892 s, before the 2.944 s timeout. |
| [MarineAdaptiveBackhaul](../../tests/protocol/maritime/MarineAdaptiveBackhaul.test) 21 | Suppress stale satellite indication counting | The restart recorded zero stale indications instead of one. Case 12 also detected the fault. |

For each comparison the same case passed with the unmodified implementation.
The release executables loaded separately linked copies of INET with one
changed source file each. The inline slot clock required recompiling its
fixture against a modified header. The test expectations stayed unchanged.
The full fixture output was checked with `opp_test check`. The two scalar
mismatches illustrate why a successful simulation alone is insufficient.

## Repeat the unmodified selection

Run in the configured INET environment with both builds available.

```sh
for mode in debug release; do
    opp_run_unit_tests --load ./inet.opp -p inet --no-build -m "$mode" \
        -f '/VdesSlotClock_1\.test$'
    opp_run_module_tests --load ./inet.opp -p inet --no-build -m "$mode" \
        -f '/(AisReportingMotion_1|BundleAgent_1)\.test$'
    opp_run_protocol_tests --load ./inet.opp -p inet --no-build -m "$mode" \
        -f '/(M13716AisClassBSoCourseChange|BundleScheduledRouting|JanusInterruptedWake|JanusWakeExchange|MarineAdaptiveBackhaul|SyntheticMultiAnchorFailure|SyntheticMultiAnchorExchange)\.test$'
done
```

These comparisons cover selected failure modes. They do not measure the
fraction of all possible faults detected or establish standards conformance.
