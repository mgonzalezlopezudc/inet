# Hop Count forwarding over TCPCLv4

The static relay advances the Hop Count of a forwarded whole bundle and
preserves its limit. The limit is inclusive at the destination. The
previous wire fixture covers UDP. This fixture exercises both the inbound
and outbound production TCPCLv4 sessions, including the final transfer
acknowledgment and delivery by the destination agent.
[RFC 9171 §4.4.3](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.4.3) · [RFC 9174 §5.2.3](https://www.rfc-editor.org/rfc/rfc9174.html#section-5.2.3) · [UDP fixture](bundle-format.md#hop-count-forwarding-controls).

## Forwarding enabled

At 200 ms, a source wire peer connects to the relay's passive TCPCL
listener and offers a whole bundle with count 23 and limit 24. After
the relay acknowledges admission, the source requests termination. At
1 s the relay makes a separate active TCP connection to the destination.
The relay's outgoing TCP byte stream is observed without changing the
packet or its delivery.

```mermaid
sequenceDiagram
    participant S as Source wire peer
    participant R as Native TCPCL relay
    participant D as Native TCPCL destination
    S->>R: Open upstream session at 200 ms
    S->>R: XFER_SEGMENT with count 23, limit 24
    R-->>S: Final XFER_ACK
    R->>D: Open downstream session at 1 s
    R->>D: XFER_SEGMENT with count 24, limit 24
    Note over D: Deliver the original ADU once
    D-->>R: Final XFER_ACK
```

The observer checks the full outgoing transfer against an independent
wire vector. The CBOR count grows from one byte to two, the Hop Count
block CRC-32C changes from `ad58d739` to `15d7b343`, and the TCPCL
segment length includes the extra byte. The production destination
accepts the bundle at the limit and delivers one ADU byte `aa` from
`dtn://sensor/` with its original creation time. The native relay
records one downstream acknowledgment.

## Forwarding disabled

The same input and topology are used with `forwardHopCount=false` at
the relay.

```mermaid
sequenceDiagram
    participant S as Source wire peer
    participant R as Native TCPCL relay
    participant D as Native TCPCL destination
    S->>R: Open upstream session at 200 ms
    S->>R: XFER_SEGMENT with count 23, limit 24
    R-->>S: XFER_REFUSE, bundle not acceptable
    R->>D: Open downstream session at 1 s
    R->>D: SESS_TERM with no transfer
```

The upstream observer checks the refusal and the termination exchange.
The downstream observer checks for zero transfer messages. The native
destination records zero deliveries.

## Executed comparison

The new fixture qualifies the production behavior already present in
`9c935f193e`. Both configurations passed with native debug and release
libraries, using seed set zero in a 1.9 s simulation. The same fixture
and current NED declarations were run with the retained pre-feature
release library from `14fbfc7579`. Its enabled case failed at the
upstream admission response because the relay refused the transfer.
Its disabled case passed. The new fixture uses configured cleartext
point-to-point sessions with one unfragmented transfer and an exact
wire comparison at the relay's outgoing TCP boundary.

[Native fixture](BundleTcpHopCount.test). Generated test outputs, the
library comparison logs and the checked diagram rendering are in
`/opt/workspace-opt/inet-u9-tcpcl-hop.pE1LDw`.
