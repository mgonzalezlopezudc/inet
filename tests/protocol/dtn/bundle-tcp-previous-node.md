# Previous Node duplicates over TCPCLv4

Two wire peers open separate native TCPCLv4 sessions into one relay
agent. The first peer sends a CRC-32C whole bundle with source
`dtn://sensor/`, creation time 1000 ms, one payload byte `aa`,
and Previous Node `ipn:23.0` in block 5. The relay accepts it and
returns a final XFER_ACK carrying the full transfer length.

```mermaid
sequenceDiagram
    participant A as First TCPCL peer
    participant R as Relay BPA
    participant B as Second TCPCL peer
    A->>R: Whole bundle, Previous Node 23, payload aa
    R-->>A: Final XFER_ACK
    B->>R: Same identity and payload, Previous Node 24
    R-->>B: XFER_REFUSE COMPLETED
    B->>R: Same identity, payload ab
    R-->>B: XFER_REFUSE NOT_ACCEPTABLE
```

In the changed-path case, the second peer's block 6 identifies
`ipn:24.0`. Its independent CRC-32C encoding uses a longer CBOR
integer and a different block number. The same-path control repeats
the first peer's bytes. Both cases then offer a changed payload
using a new TCPCL transfer identifier. The peer validates complete
response bytes, including each transfer identifier. At the end,
the relay has one accepted record, one duplicate, and one conflict.
Its forwarding metadata still names block 5 from the first admission.
The store unit fixture separately checks the retained original wire
and expiry.

The fixture passed both cases with the updated debug and release
libraries, using seed zero and a 1.9 s time limit. With the release
library from parent `d8d7852282`, the changed-path case reached
the second peer and failed the expected COMPLETED response because
the relay returned NOT_ACCEPTABLE. The same-path case passed. The
preserved outputs are in `/opt/workspace-opt/inet-tcp-previous.coyUW0`.

[Native fixture](BundleTcpPreviousNode.test) ·
[RFC 9174 §5.2.4](https://www.rfc-editor.org/rfc/rfc9174.html#section-5.2.4).
