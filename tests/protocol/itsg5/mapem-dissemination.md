# MAPEM dissemination

TS 103 301 V2.3.1 §6.4 defines the lane topology and continued publication from an application trigger. The MAPEM connects ingress and egress lanes and identifies the SPATEM signal group for each movement. This single-hop profile uses BTP-B 2003 from TS 103 248.

```mermaid
sequenceDiagram
    participant A as Roadside application
    participant R as MAPEM service
    participant V as Receiving station
    A->>R: Publish topology revision 9
    R->>V: MAPEM for lane 1 to 3, signal group 1
    R->>V: Repeat the same bytes
    A->>R: Publish topology revision 10
    R->>V: MAPEM for lane 1 to 3, signal group 3
    A->>R: Terminate publications
```

`MapemDissemination.test` checks the transmitted payloads against independently encoded bytes and checks the port and SHB indication at the receiver. An oversized application update preserves the previous topology and its repeat. Termination stops submissions. The parent has no route for this message. The fixture covers the model's one-intersection, single-SDU direct broadcast profile.

The fixture also dissects the reference bytes under a BTP-B header and filters on `MapemPacket.geometryRevision`. At the receiving service it filters on the decoded intersection ID. The packet printer reports the revision and lane count. Truncated payloads and the same destination port under BTP-A do not produce a MAPEM match. Dissection marks a header-only BTP-B packet addressed to port 2003 as incorrect and preserves its bytes.
