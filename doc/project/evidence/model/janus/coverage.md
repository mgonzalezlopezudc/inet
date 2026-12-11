# JANUS coverage

> **Kind:** ledger · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [JANUS checks](../../protocol/janus/checks.md), [Verification categories](categories.md)

| Feature | Status | Executed evidence |
| --- | --- | --- |
| JANUS-F-BASELINE | Supported for logical packets | Exact byte vector, CRC rejection, field widths and inspection |
| JANUS-F-TIMING | Abstract timing verified | 1.1 s original-band transmission with 0.2 s preamble and 0.9 s data |
| JANUS-F-ACCESS | Partial | Fixed-background observation, delayed access, guard, deterministic contention and exhaustion |
| JANUS-F-SHARED-BAND | Model guard verified | Deferred access following recent busy energy |
| JANUS-F-SCHEDULE | Receive-side occupancy and opt-in single-repeat service | Both interval tables, same-time reservation, corrupt announcement and the [production sender fixture](../../../../../tests/protocol/janus/scheduled-service.md) |
| JANUS-F-EMERGENCY | Head-of-line bypass and repeat cancellation | Ordinary access after emergency bypass, plus a visible emergency canceling a pending repeat |

The [fixed-background access scenarios](../../../../../tests/protocol/janus/access.md) cover in-band measurement and access decisions. The [opt-in estimator scenarios](../../../../../tests/protocol/janus/adaptive-access.md) exercise estimation separately. The sender scheduling fixture uses fixed background sensing.

The [2017 subset closeout](results.md#2017-subset-closeout) exercises all three paths from the example application and records the isolated JANUS build and feature discovery checks.
