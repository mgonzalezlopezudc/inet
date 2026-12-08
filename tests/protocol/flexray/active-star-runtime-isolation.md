# Quiescent runtime active star branch isolation (C3)

`FlexRayActiveStar` implements `IScriptable` and accepts `<set-branch-state module="..." branch="..." enabled="true|false"/>` from `ScenarioManager` while awake and quiescent (`!asleep && ingress.empty()`). Because `forwardTimer` uses scheduling priority `-10` ahead of `ScenarioTimer` (`0`), exact-finish boundaries clear `ingress` before same-timestamp commands execute. Idempotent commands succeed without emitting `branchStateChanged` even during busy forwarding or sleep; state changes during sleep (`"star is asleep"`), active forwarding (`"star is busy"`), or malformed XML throw `cRuntimeError`. On an actual state change, `branchStateChanged` emits `2 * branch + (enabled ? 1 : 0)`.

| Check | Result |
|---|---|
| Protocol isolation (`FlexRayActiveStarRuntimeIsolation`) | Idempotent command at `60 µs` is a no-op during slot 2 forwarding; disabling branch `1` (`2 ms`) blocks both directions across cycles 1–2; restoring (`12 ms`) resumes bidirectional delivery in cycle 3 (`branchStateChanged`: `2`, `3`) |
| Command & error diagnostics (`FlexRayStarBranchState_1`) | Verifies sleeping, busy, disconnected-branch, idempotent, and invalid tag/attribute/index (`3`, `-1`, `1a`)/boolean (`"maybe"`) rejection behavior |

- Protocol test: [FlexRayActiveStarRuntimeIsolation.test](FlexRayActiveStarRuntimeIsolation.test)
- Module test: [FlexRayStarBranchState_1.test](../../module/FlexRayStarBranchState_1.test)
