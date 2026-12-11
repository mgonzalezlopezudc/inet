# Wired observation gateway

The project-defined observation record carries a source and sequence identifier,
its creation time, and opaque payload bytes. This fixture checks the production
gateway's admission, two UDP socket bindings, forwarding queue, and destination
identity accounting over real IPv4 and Ethernet modules.

`MarineUdpGateway.test` uses the independently specified 26-byte record for
source 42, sequence 1, creation time 1 s, and payload `aa bb cc`. The sensor
sends five datagrams to the buoy between 1 s and 1.4 s. The buoy has separate
ingress and egress addresses on two /24 networks. Its forwarding availability
opens at 2 s and its service interval is 0.1 s.

```mermaid
sequenceDiagram
    participant S as Sensor 10.1.0.1:1000
    participant G as Buoy ingress 10.1.0.2:2000
    participant Q as Buoy FIFO
    participant O as Buoy egress 10.2.0.1:2001
    participant D as Shore 10.2.0.2:3000
    S->>G: Valid record, exact duplicate, conflicting payload
    G->>Q: Admit three records
    S->>G: Unsupported version, oversized payload
    Note over G: Reject both before enqueue
    Note over Q: Availability opens at 2 s
    Q->>O: Submit at 2.0, 2.1 and 2.2 s
    O->>D: Three new UDP datagrams
    Note over D: One unique, two duplicates, one conflict
```

The observer checks the byte vector and address/port tags at gateway ingress
and shore delivery. It observes all five ingress events, two malformed
classifications, and all three submission times. No invalid record reaches
accepted ingress or the shore. The source sends an exact
duplicate followed by a record with the same identity and a changed final
payload byte. The sink reports one unique identity, two duplicates, and one
conflict.

The second run replaces the scripted sender with the production observation
source. It sends one record at 1 s with source ID 42, its initial sequence
number zero, and payload `abc`. The observer independently checks the exact
wire bytes, timestamp, both hop addresses and the 2 s submission. The sink
reports one unique record and no duplicates or conflicts.

The third run drives one real UDP datagram through the sensor and buoy stacks.
When the buoy UDP module emits its production `packetSentToUpper` signal,
the observer starts a `ModuleStopOperation` on the gateway before UDP sends
the data indication. The indication and the socket-close requests traverse
the real dispatcher. The fixture verifies that the late data callback occurs
while the operation is pending, is counted once as `discardedAfterStop`, and
does not enter the queue or reach shore. The lifecycle completion callback
establishes that both socket closes completed after the late data arrived.

The fourth run checks the wired IPv4 boundary using a sensor interface with
a verified 1500-byte MTU. A 1449-byte observation payload produces a
1472-byte UDP data record, reaches the gateway and is delivered exactly once.
The sensor then offers a 1450-byte observation payload with a consistent record
length. The gateway receives the reassembled datagram, rejects it against its
1449-byte limit, and the shore still reports one unique delivery.

Before U6-C1 there is no production gateway or sink for this record. The test
therefore establishes a new application delivery path rather than correcting
an existing packet exchange. Queue deadline and stop boundary behavior have
their own module fixtures. Acoustic transport and VDE-TER service are outside
the wired fixture's coverage. The owning change is U6-C1 in the
[programme plan](../../../plan/pending/u6-maritime-integration.md#u6-c1--maritime-define-observation-records-and-bounded-forwarding-application).
