# Stationary acoustic-to-VDE-TER observation gateway

> **Kind:** report · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [approved service handoff](../../../doc/project/evidence/model/acoustic/vde-gateway-design.md)

[MarineVdeTerGateway.test](MarineVdeTerGateway.test) exercises the opt-in
stationary gateway. The terrestrial VDE (TER) application submits
acknowledged short data through a bound socket. The source and sink use
the same observation format.

```mermaid
sequenceDiagram
    participant S as Underwater sensor
    participant I as Buoy UDP ingress
    participant G as Ship TER gateway
    participant M as Ship TER MAC
    participant B as Shore TER station
    participant E as Shore UDP egress
    participant D as Shore UDP sink
    G->>M: Bind
    M-->>G: Bind success
    B-->>M: Bulletin
    S->>I: Acoustic UDP
    I->>G: sendDirect to localIn
    G->>M: Acknowledged request with original deadline
    M->>B: Message 92 on RAC
    B->>E: sendDirect to localIn
    E->>D: Wired UDP
    B-->>M: Message 13 on ASC
    M-->>G: Terminal completion for request ID
```

The IP hosts and VDES stations are separate modules. The vessel connects
its TER application to the MAC and has no UDP dispatcher. Each bridge
resolves a module path relative to the sending application at initialization
and sends directly to the target's dedicated `localIn` input.

| Sending application | Parameter | Fixture value |
|---|---|---|
| `buoy.app[0]` | `terGatewayModule` | `^.^.ship.terApp` |
| `baseStation.terApp` | `udpEgressModule` | `^.^.shoreBridge.app[0]` |

For admitted records, the observer follows the original packet from UDP
ingress to gateway admission. The shore receiver constructs a new packet
from the validated radio payload. The observer follows each such packet
to UDP egress, including repeated copies after ACK loss. On each local
path it checks packet identity, sender, receiving gate, ownership and
equal simulation times. Rejected ingress records produce no admission
signal and are checked by outcome counts.

The fixture places the sensor 150 m below the stationary buoy and the
ship's TER station 200 m from the base station. It uses picosecond
simulation resolution and seed set 0. It compares all bytes observed at
the production source, ingress, on air and destination. Radio
observations check the configured station IDs, Message 92 RAC resource,
Message 13 ASC resource and acknowledgment end time. The bulletin and
TER MAC still run through their normal paths.

| Run | Stimulus | Required outcome |
|---|---|---|
| 0 | Three 194-byte payloads, one queued-record slot and 8 s service interval | Two submissions and byte-matched deliveries. The second admitted record waits through the first completion and until the interval elapses. The third arrives while the waiting slot is full. |
| 1 | A 195-byte payload fits the acoustic link | The UDP bridge receives it. The TER gateway marks it malformed and sends no VDE request. |
| 2 | Two valid records with 9 s maximum age | The first socket request expires at 10 s, before its radio transmission. The later record proceeds through RAC, ASC and the sink. |
| 3 | TER service opens at 10 s for a record due at 9 s | The FIFO expires the record without a socket request. |
| 4 | BER of 1 on the downstream Ethernet link | The shore TER application receives the bytes and the ship reports success. The UDP sink receives no record. |
| 5 | 1 s maximum age on the 150 m ingress path | The UDP bridge receives the datagram after its deadline. The gateway rejects it before queueing. |
| 6 | Ship ACK receiver sleeps after the first observed RAC transmission | The MAC transmits four copies with one application submission. All four reach the shore sink and produce one unique record. The sender reports `VDE_NO_ACK` after the final ASC response. |

The gateway keeps byte and count limits in the TER app, good across
supported record sizes. It asserts the ingress, queue and outstanding
accounting identities in debug runs. At finish, queued and outstanding
scalars represent live state. The stationary composition covers
initialization and simulation teardown.
