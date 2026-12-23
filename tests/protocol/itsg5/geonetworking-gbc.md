# GeoNetworking circular broadcasts

The fixture places the source, relay, first receiver, and final receiver at
0 m, 60 m, 120 m, and 180 m east of the origin. The destination circle is
approximately 150 m east with a 37 m radius. The observer sits 55 m to the
side of the road at 155 m east. The source and relay are outside the circle.

```mermaid
flowchart LR
    First["Source, 0 m"] -->|GREEDY unicast| Relay["Relay, 60 m"]
    Relay -->|GREEDY unicast| Inside["In-area receiver, 120 m"]
    Inside -->|SIMPLE broadcast| Last["In-area receiver, 180 m"]
    Inside -.-> Observer["Outside observer"]
```

The stations learn their next hops from beacons. The tests follow the next
hop, traffic class, hop limit, and remaining lifetime on each transmission,
and count delivery at each in-area endpoint. The duplicate reaches the
final receiver's GeoNetworking router with a fresh MAC sequence number
and is dropped there. Separate runs check hop-limit
exhaustion, area limits at both source and relay, and the relay's packet rate
limit.

Runs 8 and 9 submit distinct GeoBroadcasts at 80 ms and 105 ms.
Both set the relay's rate limit to 1,000 B/s and use a hop limit of
two. Run 8 delivers a duplicate of the first frame to the relay after
5 ms with a fresh MAC sequence number. The relay must discard the
GeoNetworking duplicate and forward both distinct broadcasts. Run 9
uses the same traffic and seed without the duplicate.

```mermaid
sequenceDiagram
    Source->>Relay: GBC at 80 ms
    Note over Relay: Buffer when no neighbor advances toward the area
    alt A neighbor is learned before expiry
        Receiver->>Relay: Single-hop broadcast at 140 ms
        Relay->>Receiver: Release once with reduced lifetime and hop limit
    else The packet expires first
        Note over Relay: Remove the buffered packet
    end
```

The non-buffering case broadcasts when the relay has no advancing neighbor.
The forwarding rules follow ETSI TS 103 836-4-1 V2.2.1, §10.3.11 and
Annexes A, B and D–F.

Runs 10 and 11 give the relay a 59 B forwarding buffer that fits one PDU.
The source submits payload 1 at 80 ms, and run 11 adds payload 2 at 105 ms.
An SHB at 140 ms supplies the first advancing neighbor. Run 10 delivers
payload 1 exactly once. Run 11 delivers payload 2 exactly once because the
relay evicts the oldest PDU under ETSI TS 103 836-4-1 V2.2.1 §8.6.3. Before
the correction, run 11 delivered payload 1. Both runs use seed set 0.
[ETSI §8.6.3](https://www.etsi.org/deliver/etsi_ts/103800_103899/1038360401/02.02.01_60/ts_1038360401v020201p.pdf#page=20)

The relay checks include an ingress packet identity and a longer silence window for deferred expiry. A named drop narrows the possible cause but does not independently establish the rate estimator's arithmetic.
