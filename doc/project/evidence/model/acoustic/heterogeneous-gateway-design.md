# Coastal observatory gateway composition

> **Kind:** measurement · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [U16 revision 21](../../../../../plan/pending/u16-heterogeneous-maritime-networking.md)

## U16-C0 production paths

Both alternatives start with `MarineObservationSource` on a stationary sensor 150 m below the acoustic recipient. Both finish at `MarineObservationSink`. Control routes and component names come from the existing acoustic-to-wired and acoustic-to-VDE-TER topologies. The new configurations use the same source identity, records, acoustic link geometry, service availability, age limit and run horizon. The VDE path adds a radio service and a base-station-to-shore UDP leg.

| Boundary | Ownership and observation |
|---|---|
| Wired UDP | `MarineObservationGateway` validates the record, owns the FIFO, expires queued entries, checks service availability and submits through its output UDP socket. A successful socket handoff increments the local submission count. |
| VDE ingress | `MarineVdeUdpIngress` passes the packet to its configured local TER gateway gate. `MarineVdeTerGateway` validates the observation before queue admission and retains the serialized bytes with their application deadline. |
| VDE submission | `MarineVdeTerGateway` waits for a bound `VdeSocket` and an empty outstanding slot, then submits acknowledged short data with the absolute deadline. An absent age limit maps to zero. `sendShortData` returns the request identity and the gateway clears that outstanding slot on matching `sendCompleted`. |
| VDE reception | `MarineVdeTerReceiver` validates the station IDs, message type and record, then hands off to the local UDP egress. This receive signal measures base-station handoff. |
| Final receipt | `MarineObservationSink` validates and deduplicates by source and sequence. Its `unique` and `uniquePayloadBytes` scalars count the final delivered records and their application bytes. |

The 217 B service allowance is specific to the tested acknowledged Message 92 Link ID 17 profile. It leaves 194 B for the application after the 23 B observation header. The existing [TER protocol fixture](../../../../../tests/protocol/maritime/MarineVdeTerGateway.test) checks raw over-the-air framing, the maximum-fit record, absolute expiry and submission, receive and completion evidence. The [RAC reviewer document](../../../../../tests/protocol/vdes/vde-ter-rac.md) supplies the parent profile context for [ITU-R M.2092-2 (02/2026)](https://www.itu.int/rec/R-REC-M.2092-2-202602-I/en).

## U16-C1 matched scenario

The [surface observatory instructions](../../../../../showcases/maritimegateway/SurfaceObservatory.md) give the configuration commands. The positive configurations offer records at 1, 6 and 11 s, use the half-open service interval [8, 32) s and stop at 36 s. With run 0 and seed set 0 the expected source IDs are (42,0), (42,1) and (42,2), with 11 application bytes per record. The existing protocol regression observers check the record bytes across every boundary. The showcase results check counts and timing for the matched workload.

| Configuration | Generated | Admitted | Submitted | TER completed | TER handoff | Shore unique | Shore application bytes | Queue remaining |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| ObservatoryUdp | 3 | 3 | 3 | — | — | 3 | 33 | 0 |
| ObservatoryVdeTer | 3 | 3 | 3 | 3 | 3 | 3 | 33 | 0 |
| ObservatoryTerOversize | 1 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| ObservatoryTerUnboundShorePort | 3 | 3 | 3 | 3 | 3 | 0 | 0 | 0 |

The gateway reports one malformed record in the oversize control. The UDP departures occur at 8, 9 and 11.976 s. Their queue waits are 4.616, 2.024 and 0 s. The respective shore delays are 7.00001871, 3.00000709 and 0.97600709 s over wired UDP and approximately 11.825852710461, 9.705841090461 and 6.305841090461 s over VDE-TER. The sensor transmission-state samples match across the two positive runs, including the initial acoustic neighbor discovery. The VDE regression identifies service frames directly at the radio medium. The delays describe these configured paths and local service policies.

### Executed verification

The four configurations ran in Cmdenv with the existing debug and release libraries in the active checkout at `1c42ceef0f`, using OMNeT++ 6.5.0. Debug and release matched the table above. Run 0 logs and result files are in `/tmp/inet-u16.HPKKd4`.

The local `opp_repl` wrapper rejected the checkout's `sim_time_limits` setting before selecting tests. Native `opp_test gen`, `opp_makemake -f --deep`, `make MODE=<mode>` and `opp_test run` compiled and ran the existing `MarineUdpGateway.test` and `MarineVdeTerGateway.test` fixtures in separate temporary debug and release work directories. Both test files passed in each mode, with four UDP and seven VDE-TER runs per mode. Native logs and generated output are under `/tmp/inet-u16.HPKKd4/probe-*`. Scope is the active feature configuration.

## Later selector work

The UDP and VDE gateways each own a FIFO and service timer. A selector composed by chaining both app modules would give the record two application-level queues. The design for C2a and C2 must provide a single owner and qualify the event order across ingress, expiry, socket completion and service. Existing terminal counters distinguish queue admission, UDP submission, VDE completion and final receipt.

### UDP admission before queueing

The UDP-only C2a increment keeps the existing queue owner. Setting `egressIpv4Mtu` enables an early eligibility check for a configured minimum IPv4 path MTU. A valid observation that exceeds the budget records one admission refusal and never enters the queue. The original size validation, expiry, pacing and DF egress path remain in the same owner.

The extended native `MarineUdpGateway.test` passed five wired runs in debug and release. Its additional run allows 1,450 B at the observation parser, uses a 1,500 B IPv4 egress budget and admits the 1,449 B application payload. The extra-byte record reaches application admission, increments `admissionRefused` and never reaches the final sink. The existing four runs include a parser-size refusal, legacy production source and stop control. Debug logs are in `/tmp/inet-u16-udp-admission.h00smz/MarineUdpGateway`. The release suite also passed the combined selector, dual-interface optical selector and legacy VDE-TER gateway tests. Release logs are in `/tmp/inet-u16-release.xcRR3h`.

### TER socket identity and replacement

The active vessel connects the TER application's `socketOut` and `socketIn` directly to the MAC's `appIn` and `appOut`. A late indication can still reach the application gate after the application replaces its socket. `SocketBase` allocates a simulation-unique ID on construction and sets `SocketReq` on outgoing messages. The TER MAC retains that ID with each request and returns it in `SocketInd` along with the request ID. `VdeSocket::processMessage()` checks `belongsToSocket()` before invoking the callback. It owns the input indication and throws if presented with a different socket's indication. The application must check socket identity on arrival and only pass matching indications to the active socket. These gates bypass the generic message dispatcher. [Vessel wiring](../../../../../src/inet/node/vdes/VdesVessel.ned#L125), [socket tags](../../../../../src/inet/common/socket/SocketBase.cc#L16), [TER request and indication](../../../../../src/inet/linklayer/vdes/ter/VdeTerShortAccess.cc#L32), [VDE socket](../../../../../src/inet/linklayer/vdes/ter/VdeSocket.cc#L67).

On graceful stop from a bound socket with the MAC running, `close()` sends a request and enters `CLOSING`. The MAC clears the service and emits interruption indications followed by a close confirmation. The closing socket can still deliver terminal request callbacks. The selector can retain the original socket until close confirmation, settle each submitted record once using that socket's ID and outstanding request ID, then create and bind a fresh socket. Request IDs start again at 1 on a fresh instance, so the request ID alone is insufficient. While `BINDING`, `close()` returns without sending a close request. Local `destroy()` changes only socket state. To recover after abrupt application-only stop while the MAC remains up, the design must retain a path to close the original binding or qualify a scoped service change. MAC stop and crash clear the service without terminal notifications. That source behavior does not establish integration ordering for a whole node restart. [MAC stop](../../../../../src/inet/linklayer/vdes/ter/VdeTerMac.cc#L185).

An isolated native probe used the actual `VdesVessel`, `VdeTerMac` and `VdeSocket` with a test application, with no shore peer. The application verified that all MAC indications arrived on its `socketIn` gate via the real `terMac.appOut`. The first request had acknowledged short data and a 4 s absolute deadline.

| Probe case | Observed result |
|---|---|
| Close at 1 s, replace after close confirmation at 2 s | The MAC emitted a real `VDE_INTERRUPTED` indication for request 1 before confirming closure. The application held that indication for the stale-callback control. The new socket bound and submitted its own request 1. At 3 s the held indication failed both `belongsToSocket()` and `processMessage()` on the new socket and produced no completion callback. The new request expired at 4 s and caused exactly one callback. |
| Local destroy at 1 s, replace at 2 s while the MAC stays up | The replacement bind returned `VDE_ALREADY_BOUND`. The original request expired at 4 s with its original socket ID. The application discarded the old indication and observed zero callbacks on the replacement. |

Both cases passed in debug and release with OMNeT++ 6.5.0. The probe source, NED, INI and four logs are under `/tmp/inet-u16-lifecycle.6ZW3Xy`. This establishes direct routing, socket identity and graceful replacement with the MAC up. It leaves eventual selector stop accounting, shutdown while binding, whole-node lifecycle ordering and service recovery after application-only crash for C2.

### Single-queue composition

The debug dual-gate probe used an application derived from
`MarineObservationGateway` in a `StandardHost`. The host's inherited
UDP connections delivered a production observation through the queue and
to the final sink. Extra TER gates connected the same gateway's
`VdeSocket` to an extended `VdesVessel` with its standard TER application
disabled. The socket bound to the actual MAC and received one terminal
expiry at the absolute deadline of 4 s. The probe is in
`/tmp/inet-u16-composition.R5sPYGWP`.

The [selector fixture](../../../../../tests/protocol/maritime/multi-bearer-gateway.md)
adds a concrete egress policy to the existing FIFO owner and verifies
the wired and TER egress paths. Graceful restart is scoped to a live TER
peer. The selector rejects restart after crash or a stop timeout because
its abandoned socket can leave the peer binding active.

The native debug selector test passed nine configurations. In particular,
the UDP departure at 4 s preceded the outstanding TER request's terminal
callback. The single-slot control expired the first record at exactly 5 s
and admitted the new record at that tick without overflow. The restart
control observed one old-socket indication, one interrupted completion
and one successful completion. The native legacy queue, UDP gateway and
TER gateway tests also passed. Logs and raw results are under
`/tmp/inet-u16-composition.R5sPYGWP/work`.

## Satellite short-data qualification

The current satellite short-data service supports vessel-to-satellite and satellite-to-vessel directions through `VdeSocket::sendShortData`, with callbacks for request completion and satellite payload receipt. The production short-access path caps these two directions at 1 B and 23 B respectively. The 23 B v1 observation header alone exceeds the uplink cap and fills the downlink cap. An intact nonempty observation therefore needs a separately qualified service before SAT enters the selector. [Short-access limits](../../../../../src/inet/linklayer/vdes/sat/VdeSatShortAccess.cc#L97) · [ITU-R M.2092-2 Annex 5, §§A5-3.10 and A5-3.13](https://www.itu.int/rec/R-REC-M.2092-2-202602-I/en).

Native debug `M20922VdeSatShortUplink.test` and `M20922VdeSatShortDownlink.test` passed five runs each. They inspect on-air short data and responses, receipt bytes, limits, and terminal results when a response is late or negative in the configured synthetic satellite visibility fixture. The test-local NED path was set explicitly for the temporary harness. Logs are in `/tmp/inet-u16-sat.g0fO67`. These link procedures verify the short-data path. An observation adapter would still require an allocated session or a separate payload contract and its own end-to-end coverage. [SAT short-data fixture map](../../../../../tests/protocol/vdes/vde-sat-access.md).

## U16-C3 optical and acoustic source selection

The source uses one wildcard UDP binding in the opt-in configuration. `UdpSocket::sendTo()` preserves the explicit source address tag and UDP passes the selected interface request to IPv4. The selector checks the configured optical window, operational interface state and effective IPv4 MTU. It allocates one observation identity and timestamp independently of the bearer choice. The `packetSent` signal records actual local submissions. A generated record refused by both bearers reaches the observation recorder through `observationRefused`, which preserves the deadline cohort without creating a departure.

The native debug [protocol fixture](../../../../../tests/protocol/maritime/MarineMultiBearerOptical.test) passed all six boundary, alignment and MTU cases. It verified the serialized observation and both IPv4 addresses through each actual radio, 115 B and 116 B frame sizes, and the final record identity at the sink. Exact case inputs and expected results are in the [reviewer document](../../../../../tests/protocol/maritime/multi-bearer-optical.md). The analyzer reconciled the generated and received totals in all six captured runs. The local refusal and the misaligned optical submission each yielded one missing matured record. Debug output and capture files are in `/tmp/inet-u16-optical.ZKokoz`.

## U16-C4 local admission and destination deadline

The DTN leaf uses the existing gateway queue and service pace. It hands off the original serialized observation on a direct local gate to the BPA. At most one DTN admission can be pending. UDP and TER service still use the same pace while that request is pending. The BPA assigns its own bundle identity. The gateway matches the request ID and verifies the creation millisecond in an acceptance result. At the destination a registered DTN sink reconstructs the observation deadline using its original wire timestamp and the configured record age. Accepted observations use the same validation, deduplication and receipt instrumentation as the existing UDP sink. This sink is a separate application and leaves the UDP sink's deadline behavior unchanged.

The gateway subtracts one from the exclusive deadline's integer millisecond bucket, then subtracts the current bucket. A negative result leaves the record ineligible for DTN. For a submission at 2.1 s, exact and fractional deadlines of 4.5 and 4.5005 s both give 2399 ms. Submitting one nanosecond earlier gives 2400 ms. Both cases expire at 4.5 s under the restricted U9 profile. The destination uses the exclusive application deadline even when the observation arrives in a bundle accepted for a longer lifetime.

The native [local gate fixture](../../../../../tests/module/MarineDtnObservationSink_1.test) passed with integrated debug and release libraries. At 2.099999999 s the BPA allocated creation time 3099 ms with a 1000 ms epoch offset and accepted both requests in the handoff tick. Both retained remote bundles remained available at 4.499999999 s and expired at 4.5 s. The sink accepted the observation one nanosecond before its deadline and suppressed its duplicate carried by a distinct bundle. The sink rejected the next observation at the deadline and rejected a later stale observation after graceful deregistration and re-registration. The final sink recorded one unique observation, one duplicate and two expired observations. The probe logs and scalar output are in `/tmp/inet-u16-dtn-sink.qC7pLz`.
## Matched workload benchmarks

The two surface paths also ran three synthetic workloads under the same 36 s horizon and seed zero. Each pair uses the same payload and offer schedule. The aquaculture and offshore-survey cases vary those inputs while keeping the receiver and service geometry fixed. All generated records arrived uniquely, and both gateway queues ended empty. Goodput counts only bytes in the application payload.

| Workload and bearer | Records | Application bytes | Goodput (B/s) | Mean delay (s) | Final event | Wall time (s) | Peak RSS (KiB) |
|---|---:|---:|---:|---:|---:|---:|---:|
| Aquaculture UDP | 4 | 40 | 1.111 | 3.242010 | 135 | 1.56 | 154796 |
| Aquaculture VDE-TER | 4 | 40 | 1.111 | 9.545844 | 550 | 2.12 | 155948 |
| Observatory UDP | 3 | 33 | 0.917 | 3.658678 | 110 | 1.61 | 155368 |
| Observatory VDE-TER | 3 | 33 | 0.917 | 9.279178 | 481 | 1.78 | 156504 |
| Offshore survey UDP | 2 | 32 | 0.889 | 4.008013 | 85 | 1.65 | 155392 |
| Offshore survey VDE-TER | 2 | 32 | 0.889 | 9.265847 | 412 | 2.62 | 156400 |

These are six debug runs, with wall time and peak process RSS from GNU time. The event column is the final event number printed by Cmdenv. Mean delays come from the shore observation receipt vectors. Run artifacts are in `/tmp/inet-u16-benchmarks.ssXmso`. [Configurations](../../../../../showcases/maritimegateway/SurfaceObservatory.md).
