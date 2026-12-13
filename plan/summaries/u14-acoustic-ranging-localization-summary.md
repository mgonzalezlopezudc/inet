# U14 — Acoustic ranging and underwater localization: human-readable summary

**Revision 21 — proposed.**

**Purpose.** Provide controlled simulation models for measuring and estimating the position of civilian oceanographic sensor nodes, with explicit distinction between truth and estimates.

**Starting point.** The historical review at `6c188f9476` identified the following infrastructure. Confirm each dependency against the accepted implementation parent. [doc/project/evidence/model/acoustic/environment-coordinates.md](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/doc/project/evidence/model/acoustic/environment-coordinates.md), [doc/project/evidence/model/acoustic/link-budget.md](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/doc/project/evidence/model/acoustic/link-budget.md), [doc/project/evidence/model/acoustic/imported-channel-runtime.md](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/doc/project/evidence/model/acoustic/imported-channel-runtime.md).

## What will change

Core: pre-generated synthetic static laboratory observations, replay and qualified estimate/result evaluation. Packet-based ranging is investigation only.

## Example

The initial scenario is static synthetic laboratory sensor data replay from a pre-generated trace. The estimator consumes only declared measurements; independent evaluation compares with synthetic truth. A newer unavailable range invalidates the older reading for that reference until a newer valid range arrives. When a required reading ages out, the estimate can become unavailable even if no new measurement arrives. A configured fixed depth can constrain the solver independently. Invalid, insufficient, degenerate and inconsistent inputs do not yield a current valid estimate. Packet-based ranging is investigation-only and no real-world localization accuracy is claimed.

```mermaid
flowchart LR
  A[Synthetic laboratory truth] --> B[Measurement trace]
  B --> C[Estimator]
  C --> D[Estimate or invalid status]
  A --> E[Independent evaluation]
  D --> E
```

Illustrative expected behavior, not an executed simulation result.

## How development will proceed

| Step | Purpose | Prerequisite |
|---|---|---|
| U14-C0 | plan: qualify civilian synthetic ranging measurements | none |
| U14-C1 | acoustic: expose qualified synthetic range observations | C0 approval |
| U14-C2 | sensing: estimate static sensor position from synthetic measurements | C1 |
| U14-C3 | Local arrival timestamps and static synthetic packet timing verified, including deadline and identity controls | C0 |
| U14-C3 follow-up | Reusable two-endpoint laboratory exchange with a typed range observation | C3 qualification |
| U14-C4 | sensing: demonstrate synthetic position error in a tank fixture | C2 |

Missing, stale or invalid-marked synthetic measurements are excluded; malformed input is invalid. Insufficient valid records return insufficient, not a position.

## What a successful result looks like

Local synthetic measurements produce a valid estimate only in supported geometry; invalid geometry and missing measurements are explicit. Ground truth is not accessible to consuming algorithms except in labeled ideal baseline or evaluation. No real-world positioning accuracy claim.

**Dependencies:** U5 coordinate convention. See the [closed packet timestamp investigation](../../doc/project/evidence/model/acoustic/ranging-measurement-design.md#packet-timestamp-investigation) for the scope of C3.

The solver uses a static synthetic laboratory trace. The optional
packet exchange publishes a synthetic observation from a directly
connected pair of lab radios. The native fixture checks request and
reply timing, deadline order and lifecycle. [Packet exchange evidence](../../doc/project/evidence/model/acoustic/ranging-measurement-design.md#synthetic-endpoint-contract)

**Technical references:** No universal interoperable acoustic ranging protocol is assumed. Use standard time-of-flight geometry, existing INET clock semantics and a source-qualified civilian acoustic positioning reference (e.g. [WHOI acoustic communications group](https://acomms.whoi.edu/)) at C0. JANUS ranging applications require authoritative application mapping under U1; do not invent JANUS fields or claim compatibility. All models and examples are restricted to synthetic environmental sensor networks.

[Detailed implementation plan for agents](../pending/u14-acoustic-ranging-localization.md). This is a proposed plan, not a report of new implementation or completed experiments.
