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
