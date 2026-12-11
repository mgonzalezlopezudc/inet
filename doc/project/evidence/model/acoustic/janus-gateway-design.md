# JANUS baseline observation gateway handoff

> **Kind:** decision · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [U6 maritime integration plan](../../../../../plan/pending/u6-maritime-integration.md)

## Selected event and provenance

The selected event is receipt of the independently specified baseline tuple
with version 3, class/user ID 1, application type 0, application data
`0x200000000`, mobility false, schedule false, transmit/receive true and
forwarding false. Its eight serialized bytes are
`32 01 02 00 00 00 00 26`. This is a deliberately narrow simulation event
identity. The gateway must not infer the sender's identity, generation time,
sensor measurement or a deployment-specific meaning from that tuple. The
reference vector and ANEP-87 format provenance are in the
[baseline format evidence](../../../../../tests/protocol/janus/baseline-format.md).

The adapter maps only that exact tuple to a project-local
observation payload containing the event code byte `01` followed by the
eight received baseline bytes. Configure a nonzero gateway-owned source ID,
start its sequence at zero and use the exact MAC-delivery time as the record
creation time. Treat all other tuples as unsupported events. The resulting
delay starts at gateway receipt. The event byte and the nine-byte payload are
an application convention for this model, and are not an allocated JANUS
application format or a transfer of arbitrary JANUS cargo.

## Production path and ownership

`JanusNode` fixes `app: JanusApplication`; the submodule cannot be replaced
by setting a typename. Its `mac.packetOut` gate connects to `app.in`.
`JanusMac` checks the received protocol, version, packet error and CRC before
delivering the owned packet through this gate. `JanusApplication` emits
`baselineReceived` and deletes the packet. Its signal is an observation and
is not an ownership transfer.

The executable probe constructed a separate receive compound with the existing
`PacketQueue`, `JanusMac`, `JanusRadio` and one stationary mobility module.
It connected `mac.packetOut` directly to a temporary `cSimpleModule` input.
An ordinary `JanusNode` sent the selected tuple at 0 s, and the receiving
consumer checked every tuple field and the eight bytes at 3.4 s. The consumer
owned and deleted the received packet. A 150 m vertical separation and the
direct-path acoustic medium were used. This establishes that a purpose-built
consumer compound can receive the actual validated packet without subscribing
to a signal. It does not establish an integrated UDP adapter.

The selected composition uses a dedicated JANUS receive compound beside a
stationary `StandardHost`. The JANUS event consumer owns the mapping,
gateway source ID and sequence. Its `mac.packetOut` receives the owned
validated baseline packet. After matching the complete tuple, it constructs
an observation with payload `01 32 01 02 00 00 00 00 26`, source ID 77
in the fixture, sequence 0 for the first generated event, and MAC-delivery
time as creation time. It transfers the new record by `sendDirect` to an
`@directIn localIn` gate on a UDP forwarding `IApp` in the host. The
forwarder owns a UDP socket and immediately submits the received packet to
the configured local destination. The existing fixed `JanusNode.app`
remains unchanged, and the two components need the same physical position.

The forwarder's normal destination in the adapter is the local
`MarineObservationGateway` ingress UDP socket. Its existing bounded FIFO
is the one queue owner and supplies availability, age, byte capacity,
pacing, forwarding and stop accounting. The event consumer and its UDP
forwarder do not buffer records. A destination sink remains independent of
the gateway and counts unique received records.

The event consumer increments its sequence once for each successfully
constructed record and before handing that record to the local gate. A later
UDP loss or gateway overflow does not reuse an identifier. Reject a matching
event if `MarineObservationCodec::encodeTimestamp(simTime())` reports a
negative, overflowing, or nonintegral nanosecond timestamp. Such a rejection
does not consume a sequence number. Reject all unmatched tuples before
sequence allocation. Before wrapping the 64-bit sequence, stop with an
explicit error as the existing observation source does. Track
`baselineReceived`, `unsupportedEvent`, `unrepresentableTime` and
`generated` at the event consumer, UDP local submissions at the forwarder,
and gateway ingress/admission/submission and destination delivery in their
own components. A local UDP submission does not guarantee gateway admission.

## Probe and verification

The fixture `/tmp/inet-adapter-c0.mJ1dfA/janus-gate.test` ran with OMNeT++
6.5.0, the active debug library SHA-256
`e57969aaaea530475083c31b2251b43faaf7c0463f0e984284353745dc98d417`,
seed set 0, nanosecond resolution and a 5 s limit. It loaded the real radio,
medium and JANUS MAC. The generated test output under
`/tmp/inet-adapter-c0.mJ1dfA/tests/janus_gate/` contains
`JANUS_GATE_RECEIVED time=3.4 bytes=3201020000000026` and
`JANUS_GATE_VERIFIED`. Native `opp_test` reported PASS.

The additional `/tmp/inet-adapter-c0.mJ1dfA/janus-host.test` probe put the
selected event through the direct gate into a UDP app on a real
`StandardHost`, then through loopback UDP into the existing
`MarineObservationSink`. With picosecond resolution and sender start at
0 ps, it generated source 77, sequence 0 and timestamp 3400000000 ns at
3.4 s. The sink validated the exact nine-byte event payload at 3.4 s. With
sender start at 500 ps, the actual MAC-delivery time was 3.4000000005 s,
`encodeTimestamp` rejected it, and neither a record nor a UDP delivery
occurred. Both cases passed with the same debug library and direct packet
path. This probe uses the existing sink as the loopback destination to
validate record encoding. The production gateway's queue is not exercised
by this particular composition check.

## Production verification

`MaritimeJanusGateway` adds `MarineJanusReceiver`, its event mapper, and the
UDP forwarder. The forwarder resolves its local and gateway loopback IPv4
socket endpoints at application initialization. The mapper checks the
forwarder's type at setup. These modules use a fixed, always-on topology.
The existing UDP gateway retains its FIFO and its own lifecycle behavior.

The [protocol fixture and review](../../../../../tests/protocol/maritime/janus-gateway.md)
passed all five production-path runs with signal checks in OMNeT++ 6.5.0 in
both integrated debug and release builds. The release fixture compiled its
observer with `-UNDEBUG` so its assertions remained active while it loaded
the release library. The existing `JanusBaselineFormat.test`,
`JanusIdleAccess.test` (40 runs), and `MarineUdpGateway.test` (four runs)
controls passed with signal checks against the integrated debug library. The native fixture and control
results are under `/opt/workspace-opt/inet-maritime-u6janus.CSjOnf`.

The [sibling showcase](../../../../../showcases/maritimegatewayjanus/README.md)
ran `JanusObservation` through the integrated debug and release wrappers
for seed sets 0 through 4 at nanosecond resolution and an 11 s limit. Each
repetition generated, admitted and submitted two records and delivered two
unique records to shore. Each recorded a delay of
600.00693 ms for the first observation and 6.93 µs for the second. The first
event's 600 ms queue wait accounts for the difference. These repetitions use
the same stationary, uncontended geometry and service window.

An isolated feature-state check disabled `MaritimeJanusGateway` and
`MaritimeJanusGatewayShowcases` with JANUS and the UDP observation gateway
enabled. The generated make options excluded the adapter source directory
and the NED exclusions listed the adapter, receiver, and showcase packages.
With those packages excluded from NED loading, Cmdenv could no longer
resolve the showcase network and the three existing native controls passed.
This checks feature selection and NED loading with the integrated library.

The measured delay plot is in the verification directory as
`janus-observation-delay.png`. A pinned chart or statistical reference
comparison for this new configuration is still pending.
