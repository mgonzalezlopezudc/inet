# U15 — Underwater sensor workloads and information freshness: human-readable summary

**Revision 21 — proposed.**

**Purpose.** Extend existing timestamped marine observation applications with realistic civilian sensor traffic patterns, aggregation and freshness metrics without changing default wire behavior.

**Starting point.** The historical review at `6c188f9476` identified the following infrastructure. Confirm each dependency against the accepted implementation parent. [src/inet/applications/maritime/MarineObservationSource.ned](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/src/inet/applications/maritime/MarineObservationSource.ned), [src/inet/applications/maritime/MarineObservationSink.ned](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/src/inet/applications/maritime/MarineObservationSink.ned), [src/inet/applications/maritime/MarineObservationGateway.h](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/src/inet/applications/maritime/MarineObservationGateway.h).

## What will change

Core: periodic and event-triggered observation workloads, separate measured/sampled/generated identities, sink AoI, deadline miss ratio and reproducible analysis. Optional local batching/aggregation, priority/deadline queue, bulk sensor data. Preserve version-1 byte format and current defaults. No invented sensor accuracy model or general data platform.

## Example

The same changing sample trace `[10, 10.4, 11, 11, 10.5, 12]` feeds both periodic and threshold reporting through the opt-in numeric format. Periodic reporting sends all six readings. Threshold 1 generates at sample times 1,3,6; others suppressed. In a separate delivery trace, the AoI area is 92.5 s² over [5,20]; a warm-up window [8,20] retains prior freshness and yields 79 s². Compare reporting fraction and reconstruction error as well as PDR. A batch of five 18 B readings is 183 B, fitting the selected 194 B VDE limit. A partial final batch waits for its timer. Stop or crash discards unsent items. The receiver admits a new batch atomically and counts a repeated batch separately from repeated readings in a new batch.

```mermaid
sequenceDiagram
  participant S as Sensor
  participant R as Sink
  S->>R: gen 2 arrives 5, age 3
  S->>R: gen 7 arrives 10, age 3
  S-->>R: gen 3 arrives 12, no reset
  S->>R: gen 10 arrives 15, age 5
  Note over R: Horizon 20, age 10
```

Illustrative expected behavior, not an executed simulation result.

## How development will proceed

| Step | Purpose | Prerequisite |
|---|---|---|
| U15-C0 | plan: qualify observation workload and metric contracts | none |
| U15-C1 | maritime: add opt-in event-triggered sensor workload | C0 workload approval |
| U15-C2 | maritime: record per-source age of information and deadline metrics | C0 metric approval; C1 optional |
| U15-C3 | maritime: add bounded observation batching | C1; separately approved payload format |
| U15-C4 | maritime: qualify optional deadline-aware forwarding and bulk transfer | C2 |
| U15-C5 | maritime: compare sensor traffic and information freshness | C1, C2 and U4 acoustic networking for this comparison, C3 optional |

AoI and deadline accounting join identity-bearing source and sink records. Check both capture totals and the identity, timestamp and bytes of each first receipt against the source before reporting missed deadlines. Missing sink events also invalidate AoI and coverage. Reconstruction MAE belongs to the numeric workload comparison. The trace declares nanosecond ticks and Celsius values. Silence is evaluated at sample ticks. Restart keeps the threshold reference and record IDs, and skips rows that elapsed while the source was down. Batch outer and inner item sequence must agree.

## What a successful result looks like

Legacy periodic observations unchanged. Event workload produces expected generation sequence, freshness does not regress on stale packets, and analysis separates sample/record identity, delivery, latency, expiry and right-censored outcomes.

**Dependencies:** U6 observation applications; U4 acoustic optional; U9 and U16 later integration.

**Important limits:** Warm-up initializes AoI, and metrics use observation identity. Batching, UDP deadline ordering and bounded bulk transfer use opt-in service profiles and explicit limits.

**Technical references:** Existing version-1 observation header is project-local, not an industry standard. [RFC 768 UDP](https://www.rfc-editor.org/rfc/rfc768), [RFC 791 IPv4](https://www.rfc-editor.org/rfc/rfc791) apply to existing carrier stack. [Yates et al., Age of Information: An Introduction and Survey](https://doi.org/10.1109/JSAC.2021.3065072) is informative metric literature. No SWE/MQTT/CoAP compliance assumed; external encoding/transport standards require separate scope.

[Detailed implementation plan for agents](../pending/u15-marine-sensor-applications.md). This is a proposed plan, not a report of new implementation or completed experiments.
