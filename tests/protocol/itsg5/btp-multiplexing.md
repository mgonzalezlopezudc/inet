# Basic Transport Protocol over GeoNetworking

The scripted sender and receiver share one BTP instance per station.
Each binds ports 2001 and 2002 to separate facilities inputs.

| Variant | GeoNetworking next header | BTP octets | Delivered port |
|---|---:|---|---:|
| BTP-A | 1 | `07 d1 0f a1` | 2001 |
| BTP-B | 2 | `07 d2 12 34` | 2002 |

BTP-A carries source port 4001. BTP-B carries destination-port
information 0x1234. The test checks the four transmitted octets, the
common GeoNetworking header, and the payload and port indication at
the bound endpoint. Port 2800 and a three-byte BTP payload are dropped
without facilities delivery. The forms and dispatch follow ETSI TS
103 836-5-1 V2.1.1, §§7–8.

The socket case connects two BTP sockets to ports 2001 and 2002 and echoes
the transport PDUs through a scripted network peer. It sends BTP-A and
BTP-B from the first socket, checks their protocol identities, evaluates
field filters and inspects the printed header. The callbacks must receive
the matching socket identity and unchanged BTP port indication. A packet
for port 2800 must be dropped without a callback. The socket uses the
configured port-to-gate binding. Closing the first socket before its queued
send reaches BTP drops that send. Rebinding it permits a later exchange.

In [the close and rebind case](BtpDemultiplexing.test), the close call takes effect during the same event that queues the 40 ms send. BTP processes the queued packet afterward.

```mermaid
sequenceDiagram
    participant S as Socket on port 2001
    participant B as BTP
    participant P as Scripted network peer
    S->>B: 40 ms, queue send requesting BTP-A
    S->>B: Close binding before BTP handles send
    Note over B: Drop queued send
    S->>B: 50 ms, bind port 2001 again
    S->>B: 60 ms, send BTP-A to port 2001
    B->>P: Submit BTP-A PDU
    P-->>B: Echo PDU
    B-->>S: Deliver with current socket ID
```
