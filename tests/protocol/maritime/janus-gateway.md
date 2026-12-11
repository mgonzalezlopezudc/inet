# JANUS baseline observation gateway

The gateway accepts one baseline tuple from the production JANUS receive
path. It maps the receipt into a project-local observation with an allocated
gateway identity and the time of receipt at the buoy. The tuple, matching
fields, and wire vector are pinned in the
[adapter decision](../../../doc/project/evidence/model/acoustic/janus-gateway-design.md).
The adapter implements
[U6-C4](../../../plan/pending/u6-maritime-integration.md#u6-c4--maritime-map-supported-janus-application-data-to-observation-records).

```mermaid
sequenceDiagram
    participant S as Submerged JANUS sensor
    participant M as Buoy JANUS radio and MAC
    participant E as Baseline event mapper
    participant F as UDP forwarder
    participant G as Bounded UDP gateway
    participant H as Shore observation sink
    S->>M: Acoustic frame
    M->>M: Check protocol, version, packet integrity and CRC
    M->>E: Transfer validated packet
    E->>E: Match tuple, encode exact receipt time and allocate identity
    E->>F: Transfer observation through local packet gate
    F->>G: UDP loopback
    G->>H: Submit unchanged observation over Ethernet
    H->>H: Validate record and count unique identity
```

[MarineJanusGateway.test](MarineJanusGateway.test) observes the production
components at each boundary. Before the adapter existed, the standard node's
application consumed the packet and the buoy had no path from JANUS to the
observation gateway. The adapter connects a separate receiver to the UDP
application through a packet ownership transfer. Signal listeners in the
fixture are observation points.

| Run | Stimulus | Observed outcome |
|---|---|---|
| 0 | Two supported packets from the ordinary JANUS sender, with the surface service window starting at 4 s | Receipts at 3.4 s and 9.4 s produce source 77 with sequences 0 and 1. The first is submitted at 4 s and the second at 9.4 s. The sink receives both full encoded records and measures delay from the actual receipt times. |
| 1 | Ordinary sender sends class 2 with a valid CRC | The receive MAC delivers the packet and the mapper counts an unsupported event. Ingress, submission and shore delivery remain zero. |
| 2 | A real JANUS radio sends the supported tuple with CRC byte `27`, followed by an ordinary valid packet | The receive MAC reports an integrity drop at 2.3 s despite a clean PHY packet. The mapper sees only the valid packet at 9.4 s, which arrives at shore with sequence 0. |
| 3 | The ordinary sender enqueues the supported event at 500 ps | Receipt occurs at 3.4000000005 s and increments the timestamp rejection count. The mapper emits no record and neither UDP hop submits one. |
| 4 | An ordinary supported packet and a wired channel whose BER was set to 1 after initialization | The adapter submits locally, the gateway admits the record, and a real wired frame leaves the buoy. The shore sink records zero unique deliveries. |

The fixture uses seed set 0, picosecond scheduler resolution, a 150 m
vertical separation and an 11 s limit. It compares test-built full wire
bytes independently at admission, submission and delivery. It asserts the
same packet identity across the observation transport and reuses the ordinary
JANUS sender except for the deliberately malformed CRC stimulus.

The stationary variant exercises one event identity and gateway-to-shore
latency. Sender identity, original sender latency, cargo transfer and
start/stop/restart of the collocated adapter remain outside the modeled
scope. The [existing UDP gateway fixture](udp-gateway.md) covers gateway
queue ownership and UDP lifecycle separately.
