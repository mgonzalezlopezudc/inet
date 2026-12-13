# Future TCPCLv4 and BPv7 acceptance

> **Kind:** plan · **Status:** draft · **Seal:** none · **Owns:** — · **Stands on:** [U9 wire mapping](standards.md)

U9-C6 proposes separately reviewable changes and evidence for the following gaps. The current UDP profile can continue to serve its configured research fixtures. A TCP byte stream by itself neither establishes a TCPCL session nor provides a destination application disposition.

The [implementation ledger](../../../../../plan/pending/u9-delay-tolerant-networking.md#u9-c6--plan-qualify-optional-tcpclv4-and-bp-compliance-completion)
records which parts of this original acceptance outline have since
passed. The subsequent investigations qualify narrower candidates for
[duplicate handling and retention](duplicate-and-retention-research.md)
and [keyless BPSec waypoint forwarding](bpsec-waypoint-policy.md).

## TCP convergence layer

| Proposed step | Owning clauses | Acceptance tests |
|---|---|---|
| Stream decoding and contact | [RFC 9174 §§4.1–4.3, 4.5–4.6](https://www.rfc-editor.org/rfc/rfc9174.html#section-4.1) | Use the active/passive TCP path and exact contact and session-init bytes. In a cleartext fixture, deliver octets one at a time, then in one chunk and at every possible two-chunk split. Produce exactly one decoded contact and one session-init per direction. Verify EOF with a partial frame, an unsupported contact version, and a session-init received before contact validation. |
| Session state and negotiation | [RFC 9174 §§3.3, 4.6–4.8, 5.1](https://www.rfc-editor.org/rfc/rfc9174.html#section-4.6) | Peer MRUs 32 B per segment and 64 B per transfer allow a 64 B transfer split into two segments. An offered 65 B transfer cannot enter that session as one bundle. Offers of 3 s and 5 s keepalive negotiate 3 s. A zero offer disables keepalive. Check unknown noncritical extension ignored and unknown critical extension closed with Contact Failure. |
| Transfer and disposition | [RFC 9174 §§3.1, 5.2.1–5.2.5](https://www.rfc-editor.org/rfc/rfc9174.html#section-5.2) | Use one transfer identifier with first and last segment flags and cumulative acknowledgement lengths 32 B and 64 B. Test concurrent opposite directions with independent identifier spaces, unexpected acknowledgement length, early refusal correlated to the correct ID and unknown refusal mapped to its specified disposition. A closed TCP connection before completion reports the appropriate incomplete transfer outcome. Keep transfer completion and end destination handoff distinct. |
| Session termination and lifecycle | [RFC 9174 §§5.1, 6.1–6.2](https://www.rfc-editor.org/rfc/rfc9174.html#section-6) | Check keepalive timers and cancellation, SESS_TERM exchange, idle termination and simultaneous shutdown. Restart with a fresh session and test that stale state cannot complete its new transfer. |
| TLS capability and authentication | [RFC 9174 §§4.2–4.4, 7.11](https://www.rfc-editor.org/rfc/rfc9174.html#section-4.4) | Qualify actual TLS support before claiming TCPCLv4. Check both peers negotiating TLS, the session proceeding only after the handshake, required TLS refused by a peer without capability, and configured identity accepted or rejected under the certificate policy. The cleartext fixture above exercises the allowed per-session configuration. |

The initial INET probe should bind to the existing `TcpSocket` active and passive state paths and queue bytes from `socketDataArrived`. The current source provides send and receive dispatch plus availability callbacks. It does not expose a TCPCL message boundary. An implementation proposal needs to identify the actual TLS API or approved external integration and the persistent identity boundary before validation. [INET TcpSocket interface](../../../../../src/inet/transportlayer/contract/tcp/TcpSocket.h#L54).

The independent cleartext fixture uses contact bytes `64746e210400` and SESS_INIT bytes `07000300000000000000200000000000000040000d64746e3a2f2f73656e736f722f00000000`. The session-init carries a 3 s offer, 32 B and 64 B MRUs, 13 UTF-8 bytes for `dtn://sensor/` and zero extension bytes. Python network-order packing reproduced both lengths and passed the 45 split positions of their 44 B concatenation, byte-at-a-time feed and coalesced feed against a fixture oracle. That check qualifies the bytes and stimulus. A TCP runtime session and interoperable transfer still require implementation.

Use NASA HDTN as a candidate external TCPCLv4 peer. Its project documents TCPCLv4 TLS 1.3 support and its main license is Apache 2.0. Pin an actual released revision and qualify its relevant wire features and build options before interoperability testing. Exchange the same bundle bytes in both directions and record session flags, negotiated limits, disposition and destination handoff. [NASA HDTN](https://github.com/nasa/HDTN) · [License](https://github.com/nasa/HDTN/blob/main/LICENSE.md).

## Bundle processing and additional wire scope

| Proposed step | Owning clauses | Acceptance tests |
|---|---|---|
| Remaining core wire forms and identifiers | [RFC 9171 §§4.1–4.3](https://www.rfc-editor.org/rfc/rfc9171.html#section-4) and [RFC 9758 §§6.2–6.4](https://www.rfc-editor.org/rfc/rfc9758.html#section-6.2) | Qualify CRC-16, canonical block CRC omission when allowed, supported indefinite items and the exact CRC field coverage. Use RFC 9758's packed and three-field `ipn` examples to verify equal decoded EIDs while retaining distinct wire encodings. Validate ordinary and null source rules separately. |
| Recognize and process extension blocks | [RFC 9171 §§4.4.1–4.4.3, 5.5–5.6](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.4) | Check Previous Node replacement, Bundle Age for unknown creation time, forwarding Hop Count and limit disposition. Test a recognized but failing processor and an unrecognized block under the remove, delete and report control flags. Check updated canonical CRCs against independent bytes. |
| BPA procedures and administrative reports | [RFC 9171 §§3.3, 5.1–5.7, 5.10–5.12 and §6](https://www.rfc-editor.org/rfc/rfc9171.html#section-5), [RFC 9713](https://www.rfc-editor.org/rfc/rfc9713.html) | Verify registration states and dispatch, retention constraints through forwarding and delivery, forwarding failures, deletion reasons, cancellation and final discard. Test default disabled status reporting and each separately enabled request with allowed EID, timestamp and reason semantics. |
| Fragmentation and reassembly | [RFC 9171 §§5.8–5.9](https://www.rfc-editor.org/rfc/rfc9171.html#section-5.8) | Compare exact offsets, total ADU length, fragment identity and the required extension replication. Test gaps, overlaps, reordered arrivals and expiry with incomplete reassembly. Verify one delivery only on complete assembly. Recheck the disposition of pending fragmentation errata when this series starts. |
| BPSec support for applicable BPA roles | [RFC 9171 §8](https://www.rfc-editor.org/rfc/rfc9171.html#section-8), [RFC 9172 §§3–5](https://www.rfc-editor.org/rfc/rfc9172.html#section-3) and [RFC 9173](https://www.rfc-editor.org/rfc/rfc9173.html) | Qualify approved cryptographic dependencies and run published BIB and BCB vectors for supported roles and contexts. Test an unprotected bundle under permissive policy, mandatory protection under restrictive policy, validation rejection and a primary CRC omitted with a valid targeting BIB. Review the dependency and scope separately. |

Before any conformance claim, reevaluate verified errata and both RFC update chains, cover mandatory clauses against the selected BPA roles, and record independent vectors and peer interoperability. This is an investigation and test outline. The existing UDP result remains evidence for its bounded research profile.
