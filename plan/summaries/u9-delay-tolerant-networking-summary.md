# U9 — Delay-tolerant networking and BPv7: human-readable summary

**Revision 21 — proposed.**

**Purpose.** Implement a reusable INET DTN feature, first as a clearly bounded BPv7 research subset, then extend only against explicit RFC requirements and external vectors.

**Starting point.** The historical review at `6c188f9476` identified the following infrastructure. Confirm each dependency against the accepted implementation parent. [src/inet/applications/maritime/MarineObservationGateway.h](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/src/inet/applications/maritime/MarineObservationGateway.h), [doc/project/evidence/model/acoustic/gateway-design.md](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/doc/project/evidence/model/acoustic/gateway-design.md), [doc/project/design/protocol-anatomy.md](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/doc/project/design/protocol-anatomy.md).

## What will change

Core: bounded store-carry-forward, nonfragmented BPv7 encoding subset, local endpoint delivery, explicitly configured opportunistic contacts, direct and configured next-hop policies. Optional policies include bounded blind replication and the dedicated-port Spray-and-Wait credit service. The agent can reassemble a bounded CRC-32C fragment profile at local services. Native TCPCLv4, fragment origination and forwarding, BPSec, and full administrative records remain open. No BPv6 custody transfer or priority flag reuse. No deployment/security guarantees.

## Example

At 5 s a bundle is submitted to the first UDP hop; at 25 s a relay submits it to the second. These are local submission windows. Each peer's windows may touch but must not overlap. Overlapping windows for different peers share the same pacing clock. Each datagram carries one bundle and disables IPv4 fragmentation. A local size refusal skips that bundle for the peer’s current window. A smaller bundle can still use the same pacing opportunity. A local accepted result means storage, not delivery. Optional blind replication considers every configured outgoing peer once per contact. A later contact can carry the same bundle again. The destination suppresses duplicates while its identity is retained. The standalone example measures freshness from the synthetic producer’s request tick to the registered consumer’s handoff and subsequent observation horizon. Age equal to lifetime is valid in the millisecond profile; expiry is at the next millisecond. The decoder distinguishes an unsupported application acknowledgement request from a prohibited reception report request on an administrative record. The Spray-and-Wait sender debits before its first submission and retries with the same offer. An exact receiver replay grants no additional credits.

```mermaid
sequenceDiagram
  participant S as Sensor
  participant V as Collector
  participant G as Shore
  S->>V: Contact at 5 s
  Note over V: Store and carry until next contact
  V->>G: Contact at 25 s
  Note over G: Unique delivery if not expired
```

Illustrative expected behavior, not an executed simulation result.

## How development will proceed

| Step | Purpose | Prerequisite |
|---|---|---|
| U9-C0 | plan: map BPv7 requirements and qualify INET CLA | none |
| U9-C1 | dtn: encode selected nonfragmented BPv7 bundles | C0 grammar approval |
| U9-C2a | dtn: add bounded volatile bundle storage and expiry | C1 |
| U9-C2 | dtn: add bounded bundle agent and local delivery | C2a |
| U9-C3 | dtn: transfer bundles over configured UDP contacts | C2; C0 CLA approval |
| U9-C4 | dtn: add bounded blind replication over observed contacts | C3 |
| U9-C5 | plan: qualify bounded-copy Spray and Wait transfer semantics | C4 optional; independently approved investigation |
| U9-C6 | Qualify bounded TCPCLv4 and BPv7 profiles, including static Previous Node forwarding, incomplete reassembly expiry reports and primary-plus-payload BPSec integrity | C3 |
| U9-C7 | dtn: demonstrate disconnected ocean sensor collection | C3; C4 and C5 optional |

Source node ID is `dtn://sensor/`, separate from local producer registration and destination `dtn://sink/app`. The corrected 59-byte fixture has primary CRC `c1dee542`. Unrecognized flags are ignored for decisions, known unsupported features refused. An inactive configured consumer can re-register and receive valid records retained while the BPA stayed up. A BPA stop or crash clears the volatile store and tombstones. Restarting the same instance retains the source allocator. Contact openings also respect the gap from the previous UDP submission.

## What a successful result looks like

A real packet traverses two disjoint contact windows through a local store. No bundle is delivered before reception, after expiration or twice within supported duplicate retention. Independent wire vectors pass; unsupported mandatory features listed prominently. RFC-compliant claim is withheld until separate full matrix closes.

**Dependencies:** Independent of maritime. Uses existing IPv4/UDP. U16-C4 provides the proposed observation integration.

**Important limits:** Restricted BPv7 encoding/processing subset, not a fully compliant BPA. UDP windows restrict submissions only; no custody or transfer confirmation.

**Technical references:** Normative: [RFC 9171 BPv7](https://www.rfc-editor.org/rfc/rfc9171), [RFC 9758 ipn update](https://www.rfc-editor.org/rfc/rfc9758), [RFC 8949 CBOR](https://www.rfc-editor.org/rfc/rfc8949), [RFC 9172 BPSec](https://www.rfc-editor.org/rfc/rfc9172), [RFC 9173 default security contexts](https://www.rfc-editor.org/rfc/rfc9173), [RFC 9174 TCPCLv4](https://www.rfc-editor.org/rfc/rfc9174). [RFC 4838](https://www.rfc-editor.org/rfc/rfc4838) informational architecture, [RFC 6693](https://www.rfc-editor.org/rfc/rfc6693) experimental PRoPHET (not automatically BPv7 compatible). Check RFC Editor updates/errata and IANA registries at C0. RFC 9171 §8 requires BPSec support for applicable BPAs even though individual bundles need not use it; do not call the initial subset a fully compliant BPA.

[Detailed implementation plan for agents](../pending/u9-delay-tolerant-networking.md). This is a proposed plan, not a report of new implementation or completed experiments.
