# U8 — Underwater routing protocols: human-readable summary

**Revision 21 — proposed.**

**Purpose.** Enable civilian underwater sensor data collection over a shared acoustic channel using reproducible flooding and depth/geographic forwarding; do not require a separate IP stack.

**Starting point.** The historical review at `6c188f9476` identified the following infrastructure. Confirm each dependency against the accepted implementation parent. [examples/acousticnetwork/README.md](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/examples/acousticnetwork/README.md), [src/inet/linklayer/acoustic/AcousticInterface.ned](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/src/inet/linklayer/acoustic/AcousticInterface.ned), [doc/project/evidence/model/acoustic/networking-design.md](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/doc/project/evidence/model/acoustic/networking-design.md).

## What will change

Core: shared-medium forwarding baseline, duplicate suppression, DBR with an explicitly selected paper variant. Optional VBF only; HH-VBF deferred. Defer HydroCast/FBR/GUWMANET until independently justified source and experiment need; no guessed protocol fields. Use civilian environmental sensor scenarios only. No claims of IP MANET RFC compliance for opportunistic broadcast forwarding.

## Example

The one-hop UDP broadcast overlay uses U4 no-ACK ALOHA. Every send selects the acoustic interface explicitly, and the receiver checks both that interface and the limited-broadcast destination before admission. Each relay submits a fresh datagram after local UDP delivery. DBR holds for 0.6/0.8 s at depth gains 60/30 m with the selected reference parameters. A valid in-range shallower duplicate can cancel a pending transmission even when its forwarding budget is zero. A malformed or out-of-range duplicate cannot. A later eligible copy can advance the timer while the relay keeps the first pending copy’s budget. Budget 0 permits direct delivery only, 1 permits one relay per path. U10 unicast FAMA cannot carry this broadcast overlay.

```mermaid
sequenceDiagram
  participant S as Sensor
  participant A as Shallower relay
  participant B as Other relay
  S->>A: Observation
  S->>B: Same observation
  Note over A,B: Holds 0.6 and 0.8 s
  A->>B: Forwarded copy
  Note over B: Cancel if received before deadline
```

Illustrative expected behavior, not an executed simulation result.

## How development will proceed

| Step | Purpose | Prerequisite |
|---|---|---|
| U8-C0 | plan: qualify underwater forwarding composition and DBR variant | none |
| U8-C1 | underwater: add bounded broadcast flooding baseline | C0 composition approval |
| U8-C2 | underwater: implement paper-scoped depth-based forwarding | C1; C0 DBR approval |
| U8-C3 | underwater: add selected vector-based forwarding profile | C2; separate paper/geometry approval |
| U8-C4 | underwater: compare forwarding and MANET baselines | C1,C2; C3 optional |

At-most-once forwarding is limited to retained history; eviction can permit a second forwarding. The shared-medium oracle includes all serialized headers and a qualified actual airtime. It distinguishes timer submissions from MAC admission and physical departure. The bounded history evicts by insertion order, a policy distinct from the paper's least-recently-accessed replacement.

## What a successful result looks like

A shared-medium multihop sensor example works without static per-hop routes. Flooding terminates under a cyclic topology. DBR conforms to the documented selected algorithm, with independent holding-time and suppression oracles. Existing static routing and MAC baselines remain unchanged.

**Dependencies:** U4 acoustic interface and U5 depth convention. Synthetic estimate comparison investigation only; U7 calibration optional.

**Important limits:** Application overlay, not native IP routing; bounded history can affect repeats; VBF optional, HH-VBF and native routing deferred.

**Technical references:** [Yan, Shi and Cui, DBR (2008)](https://dl.ifip.org/db/conf/networking/networking2008/YanSC08.pdf); [Xie et al., Efficient Vector-Based Forwarding (2010)](https://doi.org/10.1155/2010/195910); [RFC 3561 AODV](https://www.rfc-editor.org/rfc/rfc3561) for the optional INET comparison. [RFC 3626 OLSR](https://www.rfc-editor.org/rfc/rfc3626) is background only. This checkout has no OLSR module or feature. Defer that comparison until an implementation is separately qualified. DBR/VBF are research algorithms, not interoperable wire standards. Obtain original VBF/HH-VBF, HydroCast and FBR papers before separately approving those variants.

[Detailed implementation plan for agents](../pending/u8-underwater-routing.md). This is a proposed plan, not a report of new implementation or completed experiments.
