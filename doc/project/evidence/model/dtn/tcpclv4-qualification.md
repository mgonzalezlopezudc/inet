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
| [RFC 9171 §§4.2.7, 4.4.2, 5 and 6](https://www.rfc-editor.org/rfc/rfc9171.html) | Bounded profiles cover [Bundle Age](../../protocol/bpv7/standards.md#bundle-age-profile), [fragmentation and reassembly](../../protocol/bpv7/fragment-reassembly.md), and [delivery reports](../../protocol/bpv7/delivery-status-reports.md). Wider forwarding and retention constraints and other administrative records remain open. |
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
test endpoints over localhost.

### TLS 1.3 passive peer probe

The pinned HDTN sink advertised CAN_TLS and negotiated TLS 1.3 on
loopback. The active Python probe verified the sink certificate for
`127.0.0.1`, exchanged SESS_INIT over TLS, transferred the 82 B bundle
in the same three segments, and completed SESS_TERM over TLS.
The sink did not send a TLS CertificateRequest even though the active
probe had a client certificate available. RFC 9174 §4.4.3 requires the
passive entity to request it. This peer run verifies the upgrade and
protected framing with server authentication. Mutual authentication and
certificate-to-bundle-node binding require a separate peer fixture.
[RFC 9174 §§4.4.2–4.4.4](https://www.rfc-editor.org/rfc/rfc9174.html#section-4.4.2).

To reproduce, use the passive configuration above with `tlsIsRequired`
enabled and `certificatePemFile` and `privateKeyPemFile` set to the
test server credentials. Issue the server certificate with an IP SAN
for `127.0.0.1` and use the issuer as `CA.pem` below. Supply separate
test client credentials.

```sh
python3 verify_tcpcl_framing.py --hdtn-sink PORT \
    --hdtn-sink-tls CA.pem client.pem client.key
```

## Production session and HDTN interoperation

`BundleTcpCla` runs over INET TCP with explicit bounded reads. It
binds the session to a configured peer, negotiates directional receive
limits, and uses one in-flight segment per outbound transfer. It sends
the Transfer Length extension for segmented sends and checks any
received declaration against the actual transfer. The receiver
acknowledges the final segment only after the bundle agent commits
admission. Duplicate, full and invalid admissions return distinct
refusals. The session ends through a TCPCL termination exchange or
an absolute timeout. [RFC 9174 §§4.2, 4.6–4.7, 5.2 and 6.1](https://www.rfc-editor.org/rfc/rfc9174.html).

The [native fixture](../../../../../tests/protocol/dtn/BundleTcpSession.test)
covers a single segment, a four-segment transfer, bundle store refusal,
peer ID mismatch, connection timeout, transfer MRU refusal before
submission, and bundle expiry before the contact. With keepalives
enabled, the smaller advertised interval sets the send timer and
twice that interval sets the receive idle timeout. Zero from either
peer disables both. The native fixture checks both negotiations and
idle termination on a long-delay link. The existing absolute session
timeout still bounds the session. This opt-in profile uses cleartext.
An active session sends one whole bundle by default. A configured
higher transfer limit lets it send additional retained bundles to
the same peer in order, with a new Transfer ID for each attempt.
A refused bundle uses one attempt and is skipped for the rest of the
session. The native fixture checks two acknowledgments in one
session and the case where the receiver's full tombstone store
refuses one of the two bundles.
The optional fragment profile carries one pre-existing BPv7 fragment
per TCPCL transfer and shares the agent's admission outcomes with UDP.
The final acknowledgment follows fragment admission.
[Fragment evidence](../../protocol/bpv7/fragment-reassembly.md#tcp-convergence-layer).
Automatic reconnection, general contact routing, and
bidirectional transfer scheduling remain outside the verified profile.
[RFC 9174 §§4.7, 5.1.1 and 5.2.1](https://www.rfc-editor.org/rfc/rfc9174.html#section-5).

## Native mutually authenticated TLS

Enable the optional feature with `opp_featuretool enable BundleTcpclTls`
and rebuild INET before running the native TLS driver. The feature lets
both configured peers require
TLS 1.3. The contact header advertises TLS before the upgrade. A peer
that declines TLS cannot reach SESS_INIT or transfer a bundle.
Apply `requireTls = true` together with the CA, certificate chain and
private key paths on each convergence layer. The passive role requests a
certificate and verifies it just as the active role verifies the passive
certificate. The PKIX chain and role are checked by OpenSSL. The
`id-on-bundleEID` subject alternative name must match the configured peer
node and the ensuing SESS_INIT must advertise that same node.
If EKU is present, this policy also requires `id-kp-bundleSecurity`.
The session uses INET TCP for encrypted records and leaves certificate
time validation and random generation to OpenSSL on the host. This
profile does not perform OCSP or DNS/IP certificate authentication.
[RFC 9174 §§4.3–4.4](https://www.rfc-editor.org/rfc/rfc9174.html#section-4.3).

The [verification driver](verify_tcpcl_tls.py) creates temporary credentials
and exercises the production native modules in both roles. Debug and
release each passed eight cases. The successful four-segment transfer
delivered one bundle under mutual TLS and completed SESS_TERM. The
other cases rejected a wrong server NODE-ID, wrong client NODE-ID,
untrusted issuer, unsuitable EKU, either direction of TLS downgrade,
and a SESS_INIT node that differed from the authenticated peer.

### Independent TCPCLv4 wire peer

The [external peer driver](verify_tcpcl_tls_peer.py) uses Python's TLS
socket API, an independent TCPCL encoder and decoder, and an independently
encoded BPv7 bundle carrying 32 application bytes. A [loopback bridge](tcpcl-tls-relay.test)
copies bytes between an OS TCP socket and the simulated INET TCP socket.
The bridge does not interpret contact headers, TLS records, or bundles.
The Python peer validates the CA chain during the handshake and reads the
certificate's BundleEID SAN independently from the TCPCL node ID.

The six cases passed in debug and release. In each role INET transfers one
bundle over mutual TLS 1.3, verifies cumulative acknowledgments for three segments,
and exchanges SESS_TERM and TLS closure alerts. Each role rejects a
certificate from the trusted CA for a different BP node, and separately
terminates with Contact Failure when a peer with a valid certificate
advertises a different SESS_INIT node. The driver checks the production
session counters and the actual bytes delivered to the native consumer.
[RFC 9174 §§4.4.3–4.4.4 and 6.1](https://www.rfc-editor.org/rfc/rfc9174.html#section-4.4.3).

Run the driver on a Linux host with Python `cryptography`, the OpenSSL
command-line tool, and a built INET library with `BundleTcpclTls` enabled.
It generates temporary test credentials and builds the loopback fixture
for the selected build mode.

```sh
python3 doc/project/evidence/model/dtn/verify_tcpcl_tls_peer.py --mode debug
python3 doc/project/evidence/model/dtn/verify_tcpcl_tls_peer.py --mode release
```

### Native cleartext interoperability with HDTN

The production module also exchanged bundles with the pinned HDTN
build in both roles. A byte relay connected a native INET TCP socket
to a local OS TCP socket. It forwarded the stream without parsing
TCPCL or BP. As active peer, INET sent 82 bundle bytes in 32, 32 and
18 byte segments. HDTN reported one 32-byte ADU and zero duplicates.
As passive peer, INET received HDTN's 99-byte bundle in 32, 32, 32
and 3 byte segments, validated the sender's Transfer Length
extension and delivered a single 32-byte ADU. HDTN reported one
acknowledged bundle and zero reconnects. Both INET sessions recorded
one completed termination exchange and zero failures.

The rerun after adding delivery reports retained the same active
result. HDTN's wall-clock generator emitted two bundles in the
passive run. The relay harness reconciled both application deliveries,
eight received segments, and HDTN's two acknowledged bundles.

The passive direction also exercises the CRC-32C Hop Count block in
HDTN's bundle. The local profile accepts a single validated block
within its hop limit for a configured destination service. Native
relay fixtures check rewriting over UDP and across two TCPCLv4
sessions. The TCPCLv4 case checks the full incremented wire, final
acknowledgment, and delivery at the limit.
[Static forwarding evidence](../../protocol/bpv7/standards.md#hop-count-forwarding-profile) · [TCPCL relay fixture](../../../../../tests/protocol/dtn/bundle-tcp-hop-count.md) · [RFC 9171 §4.4.3](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.4.3).

The local run directory is
`/opt/workspace-opt/inet-maritime-tcpcl.n4bXuC`. It contains the
`hdtn-relay.test` source, `run-interop.sh`, the peer logs and the
active/passive scalars. The HDTN build is the pinned peer above.
