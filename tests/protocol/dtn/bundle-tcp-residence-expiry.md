# TCPCLv4 sender behavior across a BPA residence cap

[BundleTcpResidenceExpiry.test](BundleTcpResidenceExpiry.test) verifies
production `BundleTcpCla` and `BundleProtocolAgent` interaction when
`maxDataBundleResidence` expires during an active multi-segment TCPCLv4
transfer over INET TCP. Two peers communicate over a 100 Mbps, 5 ms PPP
link with a 48-byte segment MRU. The source originates a 72-byte whole
data bundle at 1.000 s (40,000 ms wire lifetime) and initiates TCPCL at
1.010 s. The `START` segment (48 B) departs at 1.040055360 s, the
matching prefix `XFER_ACK` arrives at 1.050082320 s, `END` (24 B)
departs at 1.050082320 s when permitted, the receiver delivers the ADU
at 1.055095120 s, and the final `XFER_ACK` (72 B) arrives at
1.060106000 s.

## Requirement and change

Previously, `BundleTcpCla::initialize()` rejected any non-zero
`maxDataBundleResidence` because the active sender retained a copy of
the prepared wire in `outgoing` and continued submitting segments on
subsequent prefix ACKs after the BPA expired the store record.

The production fix pins the BPA's exclusive effective expiry
(`BundleProtocolAgent::getForwardingExpiry`) and a monotonic session
instance to the active transfer at selection, schedules a sender
deadline timer (`transferExpiryTimer`), and checks the same deadline
before every segment submission. On expiry with unsent bytes remaining,
`BundleTcpCla` stops new submissions, reports the interrupted transfer
to the BPA once (`BundleProtocolAgent::recordTcpInterrupted`), sends
`SESS_TERM` (reason 0) at the complete-message boundary, ignores
in-flight `XFER_ACK`/`XFER_REFUSE`/`KEEPALIVE` while awaiting
`SESS_TERM` reply, and closes the session. Once `END` has already been
submitted, a matched final `XFER_ACK` still records peer completion
without generating a forwarding report against the expired store record.
Socket callbacks and `XFER_ACK` matching bind to the active socket and
session instance so a delayed ACK from a closed connection cannot
advance a restarted session that reuses numeric Transfer ID 0.
[RFC 9174 §§5.2.1, 5.2.3, 5.2.4 and 6.1](https://www.rfc-editor.org/rfc/rfc9174.html#section-6.1) ·
[RFC 9171 §§4.3.1 and 5.5](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.3.1).

```mermaid
sequenceDiagram
    participant BPA as Sensor BPA
    participant CLA as Sensor TCPCL
    participant RX as Receiver TCPCL / BPA
    CLA->>RX: XFER_SEGMENT START (id=0, 48 B)
    Note over BPA,CLA: Residence cap expires at 1.045 s (unsent bytes remain)
    CLA->>BPA: recordTcpInterrupted()
    BPA-->>BPA: Single reason-10 deletion report
    CLA->>RX: SESS_TERM (reason=0)
    RX-->>CLA: In-flight prefix XFER_ACK (48 B) — ignored in ENDING
    RX->>CLA: SESS_TERM (REPLY, reason=0)
    Note over RX: Partial incoming transfer discarded (delivered=0)
```

## Cases and verified outcomes

| Case | Configuration / stimulus | Verified result |
|---|---|---|
| 0 | Uncapped control (`maxDataBundleResidence = 0ms`) | Two segments, 1 receiver delivery, 1 forwarding report, 0 deletion reports, `terminated = 1`. |
| 1 | Long cap (`250ms`, expires at `1.250 s`) | Completes before expiry (`delivered = 1`, `acknowledged = 1`, `terminated = 1`, 1 forwarding report); retained copy expires at `1.250 s` with 1 reason-10 deletion report. |
| 2 | Expiry before prefix ACK (`45ms`, expires at `1.045 s`) | `END` suppressed (`segments = 1`), `SESS_TERM(0)` sent at `1.045 s`, `SESS_TERM(REPLY, 0)` received, `interrupted = 1`, `tcpInterrupted = 1`, `failed = 1`, `terminated = 0`, 1 reason-10 deletion report, 0 forwarding reports, 0 receiver deliveries. |
| 3 | Expiry after `END` and before final ACK (`55ms`, expires at `1.055 s`) | Both segments already submitted; 1 reason-10 deletion report at `1.055 s`; receiver delivers (`delivered = 1`); final ACK arrives at `1.060106000 s` (`acknowledged = 1`, `terminated = 1`, 0 forwarding reports). |
| 4 | Exact-expiry prefix ACK first (`51ms`, ACK delayed to `1.051 s` at priority 0 < timer priority 1) | `sendSegment()` catches exact deadline; `END` suppressed, single interruption (`interrupted = 1`, `tcpInterrupted = 1`), `SESS_TERM(0)` at `1.051 s`, 1 reason-10 deletion report, 0 deliveries. |
| 5 | Exact-expiry timer first (`51ms`, ACK delayed to `1.051 s` at priority 2 > timer priority 1) | `transferExpiryTimer` fires first; single interruption (`interrupted = 1`, `tcpInterrupted = 1`), same-tick prefix ACK ignored in `ENDING` without `MSG_REJECT`, `SESS_TERM(0)` at `1.051 s`, 1 reason-10 deletion report, 0 deliveries. |
| 6 | Interrupted transfer + CLA restart + stale old-connection ACK replay + fresh offer at `2.140 s` | Session 1 interrupted at `1.045 s`; both CLAs restart at `1.100–1.110 s`; Session 1's captured prefix ACK (Transfer ID 0, old socketId) replayed after Session 2's `START` is ignored; Session 2 completes normally (`started = 2`, `interrupted = 1`, `acknowledged = 1`, `terminated = 1`, `failed = 1`, `sentSegments = 3`, `delivered = 1` for bundle created at DTN tick 3140 ms). |

## Execution evidence and limits

All 7 cases in `BundleTcpResidenceExpiry.test`, together with
`BundleTcpSession.test`, `BundleTcpHopCount.test`,
`BundleTcpPreviousNode.test`, `BundleTrafficPared.test`, and
`BundleScheduledTcpConflict.test` (6/6 test files), passed with both
fresh debug and release INET libraries at seed 0 (`sim-time-limit = 2500ms`,
`simtime-resolution = ns`).

Limitations: `BundleTcpCla` submits each `XFER_SEGMENT` as a complete
TCPCL message, so interruption always occurs at a complete-message
boundary (`SESS_TERM`). Partial-message transport aborts and TLS-wrapped
residence-cap restarts are not separately exercised by this fixture.
