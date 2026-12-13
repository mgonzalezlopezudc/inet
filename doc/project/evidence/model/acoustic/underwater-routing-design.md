# Underwater forwarding composition

> **Kind:** measurement · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [U8 revision 21](../../../../../plan/pending/u8-underwater-routing.md)

## U8-C0 UDP path

The probe uses one shared `AcousticRadioMedium` and three acoustic hosts at depths 200, 100 and 0 m. Adjacent receivers are 100 m apart and the endpoints are 200 m apart. On the active build, an acoustic background of −64 dBm and an energy-detection threshold of −62 dBm let adjacent datagrams decode. No endpoint received the other endpoint's direct acoustic datagram. The relay has a second IPv4 interface connected to an Ethernet witness.

The source specifies the acoustic interface by `InterfaceReq`. The UDP socket sets TTL 1 and sends with IPv4 DF to 255.255.255.255. The relay re-originates that link-local datagram from its UDP socket after receive completion. This uses the limited-broadcast delivery scope in [RFC 1122 §3.2.1.3](https://www.rfc-editor.org/rfc/rfc1122.html#page-30). The overlay uses a 68 B minimum IPv4 interface MTU, corresponding to the forwarding minimum in [RFC 791](https://www.rfc-editor.org/rfc/rfc791.html#page-25).

| Probe input | Observed result |
|---|---|
| 35 B UDP payload, same acoustic interface, unicast destination | Relay received it at 1.116666667 s with destination 10.1.0.2 and refused admission. |
| Same bytes, same acoustic interface, limited broadcast | Relay received it at 2.116666667 s with destination 255.255.255.255. Sink and source received the relay broadcast at 2.233333334 s. |
| Same bytes, Ethernet limited broadcast | Relay received it on the Ethernet interface and refused admission. The Ethernet witness received no acoustic overlay broadcasts from the relay. |
| 40 B UDP payload at 68 B IPv4 MTU | Relay and sink received exact-fit datagrams at 4.118707483 and 4.237414966 s. |
| 41 B UDP payload with DF | No relay or sink receipt. |

With 35 B of UDP data including the overlay header, the frame's modeled airtime is 50 ms from `(35 + 8 + 20 + 23 + 12) * 8 / 19600 + 0.01` seconds. One-hop propagation adds 66,666,667 ns at the configured 1500 m/s. The observed one-hop delay agrees with the resulting 116,666,667 ns. At 40 B the added five bytes give about 2.041 ms more airtime. The source receives reflections of a relay copy, so the app suppresses its own origin before duplicate-state updates. The temporary probe source, settings and debug run log are in `/tmp/inet-u8-probe.m0wSOx`, with the selected result in `probe-64.log`.

## U8-C1 flooding

The implementation reuses the existing IPv4 and UDP path under `UnderwaterForwarding` with unchanged acoustic MAC behavior. Both time and jitter use 1 ns ticks. A positive jitter bound must fit one call to the configured OMNeT++ RNG's bounded-integer method. A receiver holds at most one pending record per identity and expires it before same-tick forwarding or new admission. Forward history keeps identities in submission order. A forwarding duplicate cannot extend the retention interval. The sink keeps its own bounded history with immutable record data for conflict checking and refuses new identities at capacity.

See the [protocol fixture and reviewer instructions](../../../../../tests/protocol/underwaterrouting/flooding.md).

## U8-C2 depth-based forwarding

The static relay depths are configured in metres and encoded as positive-down millimetres. Hold calculations promote decoded depths before subtraction, bound the absolute difference by the configured range, and round once to nanoseconds. The implementation follows Equation (4) and the Q1/Q2 workflow described in [Yan, Shi and Cui (2008), §3.3 and Figure 4](https://dl.ifip.org/db/conf/networking/networking2008/YanSC08.pdf). The profile uses strict positive progress, bounded FIFO forwarding history and the explicit hop budget. The maximum separation in the shared-medium timing fixture is 60 m, below its 150 m DBR reference range.

The [DBR reviewer instructions](../../../../../tests/protocol/underwaterrouting/dbr.md) describe the two actual-radio timelines and controlled UDP admission cases. In the 250 ms control the later relay submits at 2.07 s and the medium observes its transmission with the same start time. The long incoming frame therefore has no opportunity to cancel that timer before transmission. The 50 ms control produces no transmission at the later relay.

## Executed verification

The native `opp_test` runner passed `Flooding.test` (six runs), `FloodingQueue.test` (five), `Dbr.test` (two) and `DbrAdmission.test` (eleven) in each of debug and release. Tests use an isolated build of the production `UnderwaterForwarder.cc` shared library, linked to the active checkout's matching `libINET` and loaded through the test command. Test generation, compilation and run artifacts are under `/tmp/inet-u8-impl.2lu5T2/test-debug` and `/tmp/inet-u8-impl.2lu5T2/test-release`. The 11 B source payload refusal log is under the debug `work/Flooding` directory. Feature-off compilation was outside this focused check.

## U8-C4 overlay comparison and AODV probe

The [overlay comparison](../../../../../showcases/underwaterrouting/README.md) runs matched sparse, dense and void topologies for flooding and DBR, with three 5 B records per run. It records submission and unique receipt timestamps, duplicate and history-eviction counts, and radio transmission-state intervals. The six summaries match across debug and release. Both runs excluded the AODV module and node NED packages. The release run loaded the isolated forwarder library. Raw output and byte-identical CSV summaries are under `/tmp/inet-u8-comparison.3oGUe9`. This was a package-discovery and runtime isolation check with the existing binaries.

For AODV, a separate three-node probe uses the sparse overlay geometry and acoustic channel, offers the same `water` bytes at 1, 6 and 11 s, and binds AODV to `wlan0`. The probe disables IPv4 default, subnet and static route creation. It records both routing-table changes and acoustic transmissions. Source and sink are out of direct reach in the void control, which moves the relay away while retaining its configured interface. The probe's application supplies bytes through the standard UDP socket. The production AODV model is used as-is.

The 102 m hop takes about 68 ms for propagation. Add at most 45.511 ms of control frame serialization here and up to 5 ms of configured RREQ jitter. The probe has no concurrent application transmissions or modeled processing delay during route discovery. The 200 ms conservative one-hop estimate allows for these contributions and margin in this fixture. The default 40 ms falls below propagation alone. This maps to the one-hop traversal estimate and dependent timers in [RFC 3561 §10](https://www.rfc-editor.org/rfc/rfc3561.html#section-10).

| AODV configuration | One-hop estimate | First ring timeout | Network traversal | Path discovery | Received | Data frames | Control frames | Control frame bytes |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| DefaultTimers | 0.04 s | 0.32 s | 2.8 s | 5.6 s | 3 | 6 | 12 | 1020 |
| AcousticTimers | 0.2 s | 1.6 s | 14 s | 28 s | 3 | 6 | 8 | 680 |
| Void | 0.2 s | 1.6 s | 14 s | 28 s | 0 | 0 | 4 | 348 |

With the acoustic timer, the relay and sink receive the initial RREQ at 1.116461354 and 1.220522247 s. The corresponding RREP reaches the relay and source at 1.319374540 and 1.435460347 s. The source installs 10.1.0.2 as next hop to 10.1.0.3/32 at 1.435460347 s and releases its queued record. The shore sink receives it at 1.633932220 s. The default timer expires at 1.32 s before the reply, adding an RREQ and RREP transmission on each discovery. With 68 B data frames the tuned probe sends 1088 total acoustic frame bytes. The mean generation-to-receipt delay is 0.488218 s in that run. Static sparse overlay runs use 588 frame bytes each, with their own holding and jitter policies.

The temporary AODV probe source, INI files, results and trace logs are under `/tmp/inet-u8-aodv.iZrT8r`. `AcousticTimers-#0.rt` records route installation. The debug and release probes each executed these three run-0 configurations. Observations apply to this static fixture and offered workload.

### AODV showcase

The [runnable AODV comparison](../../../../../showcases/underwaterrouting/README.md#aodv-on-the-sparse-route)
uses production UDP source and sink modules. It preserves the sparse
overlay geometry, 5 B offer size, times and acoustic radio configuration.
It uses deterministic synthetic payload bytes and disables configured
default, static and subnet routes. The hosts retain their directly
connected interface routes.

The acoustic estimate is 200 ms, compared with the INET default of
40 ms. The resulting first ring timeouts are 1.6 s and 0.32 s,
respectively, from twice the traversal estimate times the sum of
`ttlStart = 2` and `timeoutBuffer = 2`. The configured `netDiameter`
of 35 gives network traversal times of 14 s and 2.8 s, and path
discovery times of 28 s and 5.6 s. Both runs set the
route lifetime advertised by the destination to 56 s, meeting the
two-times-path-discovery lower bound for either estimate. The same
lifetime in both controls isolates the change in traversal estimate.
[RFC 3561 §10](https://www.rfc-editor.org/rfc/rfc3561.html#section-10)

In the acoustic run, the relay and sink receive the first RREQ at
1.116241199 s and 1.219690368 s. The RREP arrives at the relay at
1.318542661 s and at the source at 1.433983086 s. The route recorder
shows the new host route to `10.1.0.3/32` through `10.1.0.2` at that tick.
The first queued datagram reaches the sink at 1.632454959 s. The source
in the default-timer run retries at 1.320000000 s, before the first
RREP reaches it. The two runs install the route at the same time and
deliver packets at the same three ticks. The void run installs no
route to the sink and delivers zero records.

All three AODV CSV rows and all nine overlay CSV rows matched between
native debug and release. The sparse DBR control also ran with the
AODV NED packages excluded. The summary converts complete radio
transmission intervals to frame sizes using the configured preamble and
bitrate. The data, RREQ and RREP frames occupy 68 B, 87 B and 83 B each.
The comparison covers one static seed and its offered workload.

### Static relay estimate bias

The [six matched runs](../../../../../showcases/underwaterrouting/README.md#static-relay-estimate-bias)
use the sparse geometry and run 0, with `seed-set=0` and the separate RNG
stream seeded to 1. Each offers three 5 B records. The physical relay
stays at (−20, 0, −100) m. DBR receives the positive-down depth through
`app[0].depth`, and VBF receives its forwarding coordinates through
`vbfX`, `vbfY`, and `vbfZ`. The two baseline and four biased runs match
within each algorithm in physical geometry, application payload,
offer schedule, and acoustic radio configuration.

For DBR, the source announces 200 m depth. Changing the relay estimate
from 100 to 130 m reduces progress from 100 to 70 m. With a 150 m
reference range, sound speed 1500 m/s, and 30 m depth scale, the hold
increases from 0.333333333 to 0.533333333 s. Both runs deliver three
records, and the observed mean delay increases by exactly 0.2 s. The
200 m estimate gives zero progress, so the relay receives all three
offers but submits none.

For VBF, the pipe is vertical. The relay has 100 m axial progress and
transverse distance `x` of 20 or 25 m. Substituting these into the
configured hold `0.5*sqrt(x/25 + 50/150) + (150 - sqrt(100^2 + x^2))/1500`
gives 0.564303721 and 0.608631842 s after rounding to nanoseconds. Both
estimates deliver three records. The observed mean delay changes by
44.328121 ms. The 25.001 m estimate rejects three records with the
relay's `outOfRange` counter, after all three reach the relay UDP layer.
Only the three source frames go on air in the two refusal cases.

The six debug and six release runs on `14fbfc7579` plus the showcase
change produced byte-identical CSV summaries. Raw results, logs, and
the CSV summaries are under `/opt/workspace-opt/inet-u8-estimates.wlruks/`.
This compares constant configured estimates in one synthetic layout.

### Time-varying DBR estimate qualification

Source inspection at `9c935f193e` locates two uses of local depth in
the [forwarder](../../../../../src/inet/applications/underwaterrouting/UnderwaterForwarder.cc).
It reads and quantizes configured depth during initialization.
`socketDataArrived()` then uses that cached depth for progress and
suppression, and `submit()` serializes it as the previous-hop depth.
The pending record keeps the first copy's payload and budget, and the
earliest-event timer processes expiry before submissions. A
time-varying depth would need to reach both call sites under a common
pending-record contract.

The [native U14 replay group](../../../../../src/inet/applications/ranging/SyntheticRangeObservationGroup.h)
carries the ranges, reference IDs, frame and observation time.
The [offline solver](../../../../../examples/syntheticacousticranging/estimate_static_position.py)
selects the most recent usable sample per reference and exposes the
maximum contributing tick on its result. With reference ticks 0, 5, 5
and 5 ns and a 10 ns age limit, the result at tick 5 reports timestamp
5 ns and becomes unusable at 11 ns. The latest tick alone would yield
an incorrect expiry of 16 ns. Exporting a usable interval takes the
first expiry of any required contributor. Frame alignment is also
explicit. The U14 tank surface is at `z=5 m` and its exact solution has
`z=1 m`, so its relay depth is `5 - 1 = 4 m` in that tank.
[U14 fixture](ranging-measurement-design.md#independent-numerical-controls) · [U5 coordinate contract](environment-coordinates.md).

The [native profile](../../../../../plan/pending/u8-underwater-routing.md#u8-c4-follow-up--qualify-time-varying-local-estimates-for-dbr)
uses already prepared synthetic local depth intervals. A relay selects
an estimate at ingress and pins it to the pending identity. The update
event changes admissions at its effective tick, and a withdrawal clears
all pending work that used the local estimate. An ordinary valid update
can coexist with earlier pending work until each pinned estimate expires.
A retransmitted packet can enter through normal UDP admission, and
estimate updates alone never requeue discarded work. The modeled
physical relay position stays fixed.

Set `dbrEstimateFrame` to the expected frame and `dbrEstimateTrace`
to a matching `depthTrace` root. This two-row trace replaces the
90 m estimate with 60 m at 1.1 s. Each expiry is exclusive, and
`<withdraw timeNs="1700000000"/>` replaces the active estimate
with an unavailable interval from 1.7 s.

```xml
<depthTrace frameId="fixture-depth">
    <estimate timeNs="0" depthMm="90000" validUntilNs="3000000000"/>
    <estimate timeNs="1100000000" depthMm="60000" validUntilNs="3000000000"/>
</depthTrace>
```

For the numeric oracle, take a 150 m DBR reference range, 30 m scale,
and 1500 m/s sound speed. Use a valid 90 m relay estimate when packet
A first arrives from 120 m at 1 s with budget 1. At 1.1 s, change the
available estimate to 60 m. Preserve A's generation, identity and
payload for its duplicate controls.

| Independent sequence | Expected result |
|---|---|
| A alone, then the update | A has 30 m progress and a 0.8 s hold. Submit at 1.8 s with a 90000 mm previous-hop depth and budget zero. |
| A, then the update and an eligible duplicate from 150 m with budget 3 at 1.1 s | A's pinned depth gives 60 m progress for the duplicate and a 0.6 s hold. Advance submission from 1.8 to 1.7 s. Its outgoing depth and budget still come from the original pending decision. |
| Fresh identity from 120 m at the 1.1 s update | Select 60 m at admission and submit at 1.7 s with a 60000 mm previous-hop depth. |
| A, then the update and a duplicate from 75 m at 1.1 s | Relative to A's pinned 90 m depth this is nonpositive progress. Cancel A. |
| Advance A to 1.7 s, then compare exclusive validity ticks of 1.7 s and 1.700000001 s | Expire A in the first case and submit once in the second. An explicit withdrawal at 1.7 s also cancels A. |
| Stop or crash with A pending, then restart into a valid estimate | Discard A and release its timer obligation. A new UDP identity can use the estimate applicable at restart. |

An independent Python calculation checked the hold times, the paired
exclusive validity boundary, depth orientation and the U14
oldest-contributor expiry. All 16 existing synthetic ranging Python
tests passed, and the previous static debug and release summaries still
match byte for byte. The native debug and release runs each passed all
seven underwater protocol fixtures. The replay covered nine valid
scenarios through acoustic UDP, rejected four invalid traces before
admission, and failed its first oracle with the pre-change library.
That library passed both static DBR controls. [Native fixture and
results](../../../../../tests/protocol/underwaterrouting/dbr-estimate-replay.md#native-results).
