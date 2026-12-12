# TCPCLv4 and BP extension qualification

> **Kind:** report · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [U9-C6](../../../../../plan/pending/u9-delay-tolerant-networking.md#u9-c6--plan-qualify-optional-tcpclv4-and-bp-compliance-completion)

The current [UDP convergence layer](../../../../../src/inet/applications/dtn/BundleUdpCla.cc)
submits one retained bundle per datagram and applies local contact pacing.
TCPCLv4 needs an independent session and transfer owner over INET's
`TcpSocket`. Keep bundle identity separate from the transfer ID assigned
within one session and direction. TCP delivery does not stand in for the
peer's reported processing of segment data. Keep application delivery
separate from both.

| Qualification | Scope still to implement or prove |
|---|---|
| [RFC 9174 §§4.2–4.8, 5 and 6](https://www.rfc-editor.org/rfc/rfc9174.html) | Contact and session negotiation, directional receive limits, keepalives, transfer extensions, segmentation, cumulative acknowledgments, refusals, session termination and TLS where negotiated. An early refusal stops subsequent segments after any partially written segment finishes. Exercise partial and coalesced callbacks through INET TCP before claiming a convergence-layer implementation. |
| [RFC 9171 §§4.2.7, 4.4.2, 5 and 6](https://www.rfc-editor.org/rfc/rfc9171.html) | The bounded [Bundle Age profile](../../protocol/bpv7/standards.md#bundle-age-profile) is implemented. Wider forwarding and retention constraints, fragmentation and reassembly, and report-to processing and administrative records remain open. |
| [RFC 9758 §§5 and 6](https://www.rfc-editor.org/rfc/rfc9758.html) | Native [routable IPN endpoint support](../../protocol/bpv7/standards.md#ipn-endpoint-profile) covers two wire forms and normalized addressing. |
| [RFC 9172](https://www.rfc-editor.org/rfc/rfc9172.html) and [RFC 9173](https://www.rfc-editor.org/rfc/rfc9173.html) | Treat security blocks, context processing and their interaction with bundle forwarding and CRC in a separate series. |

[NASA HDTN v3.0.0](https://github.com/nasa/HDTN/tree/v3.0.0) is an Apache-2.0
candidate peer for BPv7 and TCPCLv4 checks. The tag resolves to source
commit `7fbe90cdbe3c8c737efaacb5985f881f95fc7d2a`. Its
`bpsink_one_tcpclv4_port4557.json` provides a passive peer and
`bpgen_one_tcpclv4_port4556.json` an active peer. Both configurations
allow a cleartext session and advertise 200,000-byte receive segment
limits. Start with one transfer in each role, compare peer receipt and
terminal application delivery, then force segmentation with a receive
limit below the encoded bundle size. Exercise TLS and reverse traffic
in separate cases.

For an extension-free in-session framing control, split the existing
59-byte BP golden vector after byte 20. Use transfer ID 7, START only on
the first segment and END only on the second. The first header occupies
22 bytes including a zero extension length. The second occupies 18 bytes.
An independent reader should extract two frames from a single 99-byte
callback or from arbitrary partial callbacks. The acknowledgments carry
the corresponding flags, the same ID and cumulative lengths 20 and 59.
The [framing probe](verify_tcpcl_framing.py) matched both ACK byte vectors
and reassembled the frames at all 100 two-chunk splits, including a single
coalesced callback, and for byte-at-a-time input. This is a byte-stream
oracle for the fixed fixture. Native TCPCLv4 setup and reference-peer
interoperation remain open.

An independent message-body check passed with [NASA JPL Bespoke BPv7
0.5.0](https://github.com/nasa-jpl/bespokebpv7/tree/361a9b17dfbc6f07304601346ff202071ec791af)
at commit `361a9b17dfbc6f07304601346ff202071ec791af`. From an isolated
Python environment with that checkout installed, run
`python -B doc/project/evidence/model/dtn/verify_tcpcl_framing.py --bespoke`.
Both segment bodies and both ACK bodies round-tripped exactly. Its
stream parser expects a separate per-message magic, version and length
wrapper, and returned no frames for the native concatenated RFC message
stream. Use its body classes as an independent byte oracle and qualify an
actual session peer separately.

The optional `--loopback` control carries the fixture over a real local
TCP connection. It exchanges version-4 contact headers, then two
SESS_INIT messages with asymmetric receive limits. A peer segment
limit of 39 B and transfer limit of 59 B admit the 20 B and 39 B
segments. A zero keepalive preference makes the negotiated interval
zero. The receiver decodes the coalesced transfer write using reads of
at most seven bytes. The reverse side checks cumulative ACKs from
single-byte reads. Termination exchanges SESS_TERM and its reply,
followed by EOF in each TCP direction. This qualifies the byte vectors
and stream assumptions using local test endpoints.
[RFC 9174 §§4.2, 4.6–4.7, 5.2 and 6.1](https://www.rfc-editor.org/rfc/rfc9174.html).

## Native TCP socket controls

The [native fixture](../../../../../tests/protocol/dtn/Tcpclv4Stream.test)
exchanges the fixed contact, session initialization, 99 B transfer
write, 36 B acknowledgments and termination vectors over INET TCP.
The automatic read case receives the transfer write as one callback.
The explicit read case limits callbacks to seven bytes and reconstructs
both segments. Both cases passed in debug and release. This qualifies
socket behavior for a future convergence-layer session owner.

The native fixture uses `Tcpclv4StreamFramer` to locate contact and
message boundaries before comparing the independent wire vectors.
The framer handles incomplete and coalesced callbacks, and refuses
oversized segment and extension lengths as soon as their length
fields are available. Negotiation, cumulative transfer state, lifecycle,
and integration with the bundle agent remain session-owner work.

## Pinned HDTN peer

The cleartext active probe now connects to the pinned HDTN
`bpsink-async` over loopback. Its modified passive configuration
uses an ephemeral port and an advertised receive segment limit of
32 B. The source and sink advertise `ipn:10.0` and `ipn:11.0`.
The 82 B BPv7 bundle crosses in segments of 32, 32 and 18 B.
The peer acknowledges cumulative lengths 32, 64 and 82, replies
to session termination and reports one 32 B ADU with zero duplicates.
The session is reproducible with `verify_tcpcl_framing.py --hdtn-sink PORT`.
Build and run logs are under `/tmp/inet-hdtn-peer-build.pZ0PSN`.

The reverse probe accepts an active HDTN `bpgen-async` connection
and advertises a 32 B receive segment limit. It validates HDTN's
critical Transfer Length extension, the 99 B declared length,
the four segments of 32, 32, 32 and 3 B, and the decoded BPv7 endpoints
and 32 B payload. HDTN reports one acknowledged bundle and no
reconnects. The passive probe uses `--hdtn-source PORT` and the
isolated Python environment with `cbor2`. These exercises use
test endpoints over localhost. The production INET session owner
still needs an interoperability run.
