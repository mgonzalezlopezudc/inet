# Acoustic-to-wired observation gateway

The fixture sends an observation from a submerged sensor to a surface buoy
through IPv4, UDP, dynamic ARP, the acoustic ALOHA interface and the dimensional
acoustic medium. The buoy application submits a new UDP datagram over its
independent Ethernet interface. The shore sink validates the original record.
The [wired gateway control](udp-gateway.md) exercises the same application
without the acoustic hop.

```mermaid
sequenceDiagram
    participant S as Sensor, 150 m depth
    participant A as Acoustic medium
    participant B as Buoy IPv4 stack and gateway
    participant E as Ethernet
    participant D as Shore UDP sink
    S->>A: ARP request at 1 s
    A->>B: Request received at 1.704 s
    B->>A: ARP reply
    A->>S: Reply received at 2.408 s
    S->>A: 256 B IPv4 datagram
    A->>B: Record received at 4.936 s
    B->>E: Submit a new UDP datagram
    E->>D: Identical record at 4.936022610 s
```

The 205-byte application payload produces a 228-byte observation record and a
256-byte IPv4 datagram. The test checks the source ID, sequence, payload and
byte identity at source, buoy and shore. It checks the source and destination
addresses and ports of both UDP hops. The sensor's data transmission begins
at 2.408 s and lasts 2.428 s. The buoy's reception begins and ends 0.1 s after
the corresponding sensor events. The wired frame starts after submission and
arrives at the sink 22.610 µs later. A small earlier shore datagram establishes
wired ARP before the observation is submitted.

The acoustic-loss case raises buoy sensitivity to −50 dBm. The sensor attempts
transmission, and no observation reaches the gateway. The surface-loss case
keeps the acoustic path intact and changes the buoy-to-shore channel bit error
rate at 4.9 s. The gateway admits and submits the record, and the observation
frame leaves the buoy's Ethernet MAC. The shore receives no observation. The
buoy's only acoustic transmission is its ARP reply, so the forwarded Ethernet
record does not enter the acoustic medium.

The overflow case generates three observations three seconds apart. Forwarding
opens at 12 s and the queue holds two records. The test observes three gateway
ingress callbacks, two admissions, one overflow, submissions at 12 and 13 s,
and two unique sink deliveries. The admission and terminal counts reconcile
after draining.

The first run also injects a valid record with a 206-byte payload over wired UDP
to the gateway's acoustic-side local address. Its 257-byte IPv4 datagram fits
the wired MTU. The observer sees the record reach the buoy UDP layer, and the
gateway counts it malformed without submission. A separate initialization
control configures the production sensor source with 206 bytes and verifies
that it rejects the payload before sending. Both limits use a configured 205 B
budget and computed IPv4 and UDP checksums.

This fixture covers a deterministic, stationary, high-SNIR acoustic link and
a controlled loss on each leg. It is not a measured underwater performance
claim. The owning step is [U6-C2](../../../plan/pending/u6-maritime-integration.md#u6-c2--maritime-integrate-acoustic-to-surface-udp-gateway).
