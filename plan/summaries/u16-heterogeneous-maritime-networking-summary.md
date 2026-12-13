# U16 — Integrated heterogeneous maritime networking: human-readable summary

**Revision 21 — proposed.**

**Purpose.** Compose the existing and new research models into civilian seabed-to-shore network scenarios with explicit application service boundaries, real packet transfers and reproducible end-to-end results.

**Starting point.** The historical review at `6c188f9476` identified the following infrastructure. Confirm each dependency against the accepted implementation parent. [src/inet/applications/maritime/MarineObservationGateway.h](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/src/inet/applications/maritime/MarineObservationGateway.h), [doc/project/evidence/model/acoustic/vde-gateway-design.md](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/doc/project/evidence/model/acoustic/vde-gateway-design.md), [doc/project/evidence/model/acoustic/janus-gateway-design.md](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/doc/project/evidence/model/acoustic/janus-gateway-design.md).

## What will change

Independent core: reusable civilian observation scenarios with existing acoustic UDP and VDE-TER service, alternate surface IP bearer in independent configurations using existing buffering. Optional local selector and optical link, DTN and VDE-SAT service only after independent readiness and standards/service qualification. No single omniscient controller, invented satellite coverage/throughput or generic arbitrary payload through AIS/JANUS. No operational military scenarios.

## Example

When only VDE is available, a 195 B FIFO head blocks a following 194 B record even though the second fits the selected service. With UDP opening at 4 s and a 1 s pace they submit at 4 and 5 s. The 195 B payload fills the fixture’s 246 B IPv4 MTU after observation and transport headers. A 196 B payload exceeds both bearer limits and is refused at admission. Only the shore sink establishes delivery. The VDE base station also emits a receive signal before forwarding the record to shore. Freshness results require the U15-C2 analyzer. Existing separate U6 scenarios remain the independently releasable core.

```mermaid
flowchart TD
  A[Observation FIFO] --> B{First eligible local service}
  B -->|UDP| C[Local submission]
  B -->|VDE| D[Outstanding request]
  D --> E[Completion or failure]
  C -. network .-> F[Shore sink]
  E -. network .-> F
  F --> G[Unique observation accounting]
```

Illustrative expected behavior, not an executed simulation result.

## How development will proceed

| Step | Purpose | Prerequisite |
|---|---|---|
| U16-C0 | plan: qualify maritime service composition and selection contracts | none |
| U16-C1 | maritime: add reusable civilian multi-bearer scenario | C0 basic composition approval |
| U16-C2a | maritime: add opt-in single-owner UDP observation service | C1 and C0 queue/ownership approval |
| U16-C2 | maritime: select locally available observation forwarding service | C2a; C0 selection approval |
| U16-C3 | maritime: integrate optical observation transfer | C0 source-interface qualification, accepted U12-C2, and existing U4 acoustic UDP |
| U16-C4 | maritime: integrate delay-tolerant observation delivery | C2 and accepted U9-C2 and U9-C3 |
| U16-C5 | plan: qualify VDE satellite observation service | C0; existing VDES SAT model |
| U16-C6 | maritime: publish integrated civilian sensor-network benchmarks | C1; C2/C3/C4 and qualified SAT optional |

The VDE adapter passes an absolute expiry. A request at 2.1 s for a deadline of 4.6 s carries 4.6 s. Admission refusals are tracked separately from accepted-record losses. DTN pending admission is distinct from local storage acceptance and sink delivery. On unresolved crash count unknown, not rejection. A sub-ms deadline can be too short for conservative BP lifetime mapping. The final DTN adapter also checks the original observation deadline before delivery. BP creation and gateway submission share a simulation tick for the lifetime mapping.

## What a successful result looks like

At least two actual surface bearer alternatives carry the same civilian observation format end to end. If optional C2 is accepted, a local selector makes reproducible decisions without omniscience; queue/in-flight/delivery accounting reconciles. C1 alone closes the independent composition core. Optional modalities are enabled only with verified dependency and explicit scope.

**Dependencies:** U6 UDP and VDE-TER scenarios. U12, U9 and U15 are optional. U8 needs a separate observation adapter. U14 has no runtime consumer here.

**Important limits:** The core has independent UDP and VDE-TER runs. The opt-in selector supports UDP, TER and configured allocated SAT. Optical source selection and DTN admission have separate profiles. An uncertain handoff is terminal for the record.

**Technical references:** [ITU-R M.1371-6 AIS](https://www.itu.int/rec/R-REC-M.1371/en), [ITU-R M.2092 VDES](https://www.itu.int/rec/R-REC-M.2092/en) (pin M.2092-2 against existing VDES evidence; do not silently switch editions), RFC 768/791 carrier stack, [RFC 9171](https://www.rfc-editor.org/rfc/rfc9171) for U9 subset and explicit gaps. JANUS U1 selected edition and U6 event mapping only. AIS is situational-awareness traffic, not a general observation bearer. VDES service success does not prove end application delivery.

[Detailed implementation plan for agents](../pending/u16-heterogeneous-maritime-networking.md). This is a proposed plan, not a report of new implementation or completed experiments.
