# TCPCL transfer across a local BPA residence cap

> **Kind:** report · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [U9-C6](../../../../../plan/pending/u9-delay-tolerant-networking.md#u9-c6--plan-qualify-optional-tcpclv4-and-bp-compliance-completion)

## Native observation

[BundleTcpResidenceProbe.test](BundleTcpResidenceProbe.test) runs at
seed 0 with two native TCPCL peers over INET TCP and a 5 ms point-to-point
link. The source BPA accepts one 72-byte bundle at 1 s with a 40,000 ms
wire lifetime. The negotiated segment MRU is 48 bytes. The fixture
reassembles each direction's in-order TCP payload from sender-side
TCP-to-IP and IPv4-to-TCP signals. It checks TCPCL transfer ID 0, the
START and END flags, cumulative acknowledgment lengths of 48 and 72
bytes, and the complete unmodified wire lifetime and ADU.

The fixture's active research module is generated from the native
`BundleTcpCla.cc` source. The generated copy uses a distinct class
registration and omits the cap/TCPCL compatibility check. Those are the
only source transformations. Native BPAs, TCP and the passive TCPCL
peer run from the selected INET library. The uncapped control starts
the ordinary active module. A separate run substitutes the ordinary
active module into the same short-cap case and verifies rejection at
network initialization.

Both debug and release passed four runs with identical timestamps.
The same transfer sequence was observed in each case.

| Transport observation | Simulation time (s) |
|---|---:|
| START carrying the first 48 bytes, at sender TCP-to-IP | 1.040055360 |
| Matching prefix ACK for 48 bytes, at sender IPv4-to-TCP | 1.050082320 |
| END carrying the remaining 24 bytes, at sender TCP-to-IP | 1.050082320 |
| ADU delivery, at the registered receiver application | 1.055095120 |
| Matching final ACK for 72 bytes, at sender IPv4-to-TCP | 1.060106000 |

| Case | Source cap expiry (s) | Observed result |
|---|---:|---|
| 0, ordinary active module and cap disabled | — | Two segments, one peer delivery and one forwarding report. |
| 1, long cap | 1.250 | Final ACK and forwarding report precede the cap. The retained local copy later produces one reason-10 deletion report. |
| 2, expiry before prefix ACK | 1.045 | The source reports reason 10. The next valid prefix ACK still triggers local submission of END. The peer delivers the complete bundle and the source CLA confirms the final ACK. The source BPA emits no forwarding report. |
| 3, expiry after END and before final ACK | 1.055 | Both segments were already submitted. The source reports reason 10 while END is in transit. The peer delivers and the source CLA confirms the final ACK. The source BPA emits no forwarding report. |

`startSend()` has already copied the prepared wire into TCPCL's
`outgoing` state. On a matching prefix ACK, the active session calls
`sendSegment()` using that retained copy. BPA expiry drops the store
record independently. On the final ACK, BPA's forwarding-report path
checks the store again and finds no record in cases 2 and 3.
[TCPCL source](../../../../../src/inet/applications/dtn/tcpcl/BundleTcpCla.cc) ·
[BPA source](../../../../../src/inet/applications/dtn/BundleProtocolAgent.cc).

## Proposed acceptance for a future combined configuration

Keep the cap/TCPCL compatibility check while the sender lacks an expiry
handoff. A bounded follow-up can pin the BPA's exclusive effective expiry
to the transfer identity at selection and arrange a sender deadline event.
Every new segment submission checks the same deadline, including an ACK
callback that runs at the expiry tick before the timer. The BPA owns the
single deletion outcome. TCPCL owns the active transfer and closure.

On expiry with unsent bytes remaining, stop new submissions and report
the interrupted transfer to the BPA once. A sender can end the session
with `SESS_TERM` at a complete-message boundary and then close promptly
when the transfer cannot be finished. At a partial message, close the
connection without inserting a termination message into that message.
`XFER_REFUSE` is receiver-issued. A new session must start with its own
transfer identity and discard stale work from the previous connection.
[RFC 9174 §§5.2.1, 5.2.4 and 6.1](https://www.rfc-editor.org/rfc/rfc9174.html#section-6.1).

Once all bytes have already been submitted, a matched final ACK can
establish peer completion after local expiry. It leaves local deletion
and replay suppression in effect and cannot generate a forwarding report
against the expired record. Match the session instance and current
Transfer ID, flags and cumulative length. A delayed ACK from a closed
connection cannot advance a restarted session even if the numeric ID is
reused. The original bundle lifetime remains on the wire.
[RFC 9174 §5.2.3](https://www.rfc-editor.org/rfc/rfc9174.html#section-5.2.3) ·
[RFC 9171 §§4.3.1 and 5.5](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.3.1).

A production acceptance run should preserve case 1, suppress END and
observe interrupted-transfer cleanup in case 2, and preserve the
post-expiry final ACK observation in case 3. Add both event orders for an
exact-expiry prefix ACK, an old-connection ACK at restart, and a fresh
subsequent transfer to verify session recovery. Tests should distinguish
TCPCL's local submission boundary from receiver delivery and cover the
selected close behavior before the combined configuration is enabled.

## Production resolution

The production implementation removes the initialization guard in
`BundleTcpCla` and implements the pinned-expiry handoff, sender deadline
timer, complete-message `SESS_TERM` interruption, post-`END` final-ACK
accounting, and session/socket isolation on restart. See the production
acceptance fixture and report in
[BundleTcpResidenceExpiry.test](../../../../../tests/protocol/dtn/BundleTcpResidenceExpiry.test)
and
[bundle-tcp-residence-expiry.md](../../../../../tests/protocol/dtn/bundle-tcp-residence-expiry.md).

## Reproduction (historical research probe)

Run from the checkout root with the INET and OMNeT++ environments active
and the matching INET libraries already built. The second argument is
the directory containing `libINET_dbg.so` or `libINET.so` for the
selected mode. The third argument must be a new directory.

```sh
doc/project/evidence/protocol/bpv7/run-tcpcl-residence-probe.sh debug src /tmp/tcpcl-residence-debug
doc/project/evidence/protocol/bpv7/run-tcpcl-residence-probe.sh release src /tmp/tcpcl-residence-release
```

The runner records the loaded library, the four-case simulation log,
and the separate production-guard diagnostic.
