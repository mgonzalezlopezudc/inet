# Optional digital-link omission (C4)

`FlexRayFaultLink` extends `WireJunction` as a strict 2-port `IScriptable` specialization for runtime digital-link omission without modifying generic `WireJunction`, `ScenarioManager`, or `FlexRayPhy`. Omitting only `!signal->isUpdate()` arrivals while `enabled == false` preserves `txList` mappings for admitted frames (so late shortening updates propagate cleanly) while leaving omitted frames untracked so subsequent updates are silently ignored without OMNeT++ kernel `transmissionId` errors.

| Check | Result |
|---|---|
| Direct vs enabled `FlexRayFaultLink` | Equal total delay produces identical wire starts and bits, encoding offsets/durations, sync deviations, and dynamic shortening |
| Bidirectional A/B omission | Disabling A at `2 ms` and restoring at `12 ms` restricts channel A in both directions to cycles `0` and `3` while B delivers all `4` cycles (`linkStateChanged`: `0`, `1`) |
| Shortening matrix & bounded `txList` | Disable-after-admission forwards both start and update; omission + shortening and restore-during-omission + shortening produce zero kernel errors; omitted frames leave `txList` empty |

- Protocol test: [FlexRayDigitalLinkOmission.test](FlexRayDigitalLinkOmission.test)
- Module test: [FlexRayFaultLinkConfiguration_1.test](../../module/FlexRayFaultLinkConfiguration_1.test)
