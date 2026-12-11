# VDE-TER observation gateway handoff

> **Kind:** decision · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [U6 maritime integration plan](../../../../../plan/pending/u6-maritime-integration.md)

## Selected service

Use the existing terrestrial acknowledged short-data service,
`VDE_SHORT_ACKNOWLEDGED`, for the initial stationary ship-to-shore
adapter. The model sends Message 92 on a ship RAC opportunity, waits for the
shore's Message 13 on ASC, and returns a request completion through
`VdeSocket::Callback::sendCompleted`. See the mapped requirements for
[ITU-R M.2092-2](../../protocol/vdes/standards.md) and its
[Annex 4 catalog](../../standard/itu-r-m2092-2/catalog.md).

Annex 4 §4.9.5 Table 40 identifies Message 92 and its retransmission field.
Its notes assign ship transmissions to RAC and shore acknowledgments to ASC.
Section 4.20 describes the short-message access context, §4.21 specifies RAC
selection and retry, and §4.28.9 and Figure 41 show the ship-to-shore
exchange. Section 4.9.6 defines the separate Message 93. The reviewed PDF's
SHA-256 is `3203b66127ef69a25ae9fbac995702fb947d67feaec30bb812381c36d448523b`.
[ITU-R M.2092-2, Annex 4](https://www.itu.int/dms_pubrec/itu-r/rec/m/R-REC-M.2092-2-202602-I%21%21PDF-E.pdf)

The implementation uses Link ID 17 and a 234-byte information block. Its
4-byte block deduction and 13-byte acknowledged short-data header leave
217 bytes for VDE application data. The version-1 observation header consumes
23 of those bytes, leaving **194 bytes** of opaque observation payload.
The source ID inside the observation remains distinct from the buoy station
ID. The sender's on-air VDE source ID is the configured `VdesVessel.mmsi`;
the destination is the configured shore station ID.

## Socket, deadline and ownership

`VdeSocket::bind()` submits a bind request. The adapter may submit data
only after `socketBound(VDE_SUCCESS)`. `sendShortData` copies the byte
vector into a service request, assigns a local request ID starting at 1 and
returns the ID. Keep one outstanding request and correlate the terminal
`sendCompleted` callback with that ID. A successful callback follows a
matching acknowledgment. It does not assert delivery to an observation sink.
The receive callback gets a reference to a temporary decoded
`VdeTerShortData` held by the socket's packet. Copy its payload before the
callback returns, then validate the observation header and deliver it.

The expiry argument is an absolute simulation time. Zero disables expiry;
an enabled expiry at or before submission time yields `VDE_EXPIRED`. Pass
the original record deadline when age is enabled, after checked time
arithmetic. The MAC owns retry of missing acknowledgment and returns
`VDE_NO_ACK` after its configured attempts when the request does not expire
first. Do not retry from the application. Normal close reports interrupted
pending requests and then socket close. Adapter crash and restart require
their own deterministic coverage.

## Stationary composition and observations

`VdesVessel` has `terApp: <...> like IApp`, wired by
`terApp.socketOut --> terMac.appIn` and
`terMac.appOut --> terApp.socketIn`. Its TER radio, AIS radio and
coordinator all remain inside the same vessel. The existing type has no IP
dispatcher or ordinary UDP gate. The candidate uses a collocated stationary
ordinary IP host as the local ingress endpoint and an opt-in VDE service
application in the vessel's TER slot. A typed, explicitly connected local
message path transfers a newly owned packet from the UDP endpoint to that
application. Moving-node use remains pending a shared-mobility composition.

The UDP endpoint is an `IApp` in the ordinary host. It binds its ingress
socket, receives each datagram, and transfers the owned packet through
`sendDirect` to an `@directIn localIn` gate on the TER app selected by an
explicit module path. The TER app has the normal `socketIn` and `socketOut`
gates connected by `VdesVessel` to its existing MAC. The two fixed
components use the same configured position. The UDP endpoint has no FIFO,
does not keep a packet after transfer, and performs no VDE service action.
Its socket receive indication is not a VDE delivery or completion.

The TER application owns the only observation FIFO. It validates each record
with `MarineObservationCodec::readHeader`, including the 194-byte payload
limit and creation time, before admission. It stores immutable observation
bytes and an optional checked deadline. The existing
`MarineObservationGateway` cannot serve as this FIFO because its queue and
service functions are private to the UDP application and it removes a record
when handing a datagram to UDP. Use the same admission, byte capacity,
individual deadline, availability and service-interval semantics in the
separate TER owner. This is a separate application queue, not a second queue
along the same record path.

When age is enabled, calculate the deadline as the original creation time
plus `maxRecordAge` using checked simulation-time arithmetic. Before
admission, remove every queued record whose deadline is at or before the
current time, reject future timestamps and records already at the deadline,
and release their byte capacity. When age is disabled, send `SIMTIME_ZERO`
as the VDE expiry. When enabled, send the checked absolute deadline to
`VdeSocket`. At each service event, expire due FIFO records, then submit at
most one head only if the socket is bound, the availability interval is open,
the last attempt's service interval has elapsed, and there is no outstanding
request. Move the bytes from the FIFO to one outstanding request before any
following service attempt. A matching completion releases the outstanding
entry and recomputes service and expiry scheduling. If the callback arrives
before the next eligible service time, retain the timer until that time.
Do not treat an outstanding request as an expired queued record; its VDE
completion determines its terminal result.

Track `ingress`, `malformed`, `expiredOnArrival`, `overflow`,
`accepted`, `queued`, `queuedBytes`, `expiredInQueue`,
`discardedOnStop`, `localDrop`, `submitted`, `outstanding`,
`completedSuccess` and `completedFailure` separately. During a live
run, `accepted = queued + expiredInQueue + discardedOnStop + localDrop + submitted`
and `submitted = outstanding + completedSuccess + completedFailure`.
The UDP bridge can count its own received and transfer failures but must not
count them as TER submissions. Destination unique records are reported by
the shore sink and are not inferred from the VDE callback.

A temporary variation of the existing short-data fixture used a real
`StandardHost` UDP loopback endpoint. Its application forwarded the
received 217-byte packet by `sendDirect` to a dedicated `@directIn` gate
on the existing vessel's TER application. The copied bytes comprised the
23-byte observation header for source 42, sequence 1, creation time 1 s,
payload length 194 and 194 bytes of value `7d`. At 5 s the TER app
submitted request 1, and the shore callback checked every byte. The 217-byte
Message 92 began at 10.08 s with retransmission number 0. The first matching
shore ACK ended at 11.065833333333 s and request 1 completed successfully at
11.065834000461 s. The same fixture submitted 218 acknowledged bytes and
observed `VDE_FRAME_TOO_LONG` before transmission.

This is a local-gate composition probe. It does not yet include the acoustic
network endpoint, gateway queue or a deployed adapter. The
`sendDirect` probe establishes a typed gate and ownership path between
collocated components, with no reception-signal transport. Production design
must carry the actual record bytes and enforce its byte limit before socket
submission.

The `M20922VdeTerAutonomousShortData.test` missing-response case also
passed. A temporary copy of its support header printed four data
transmissions, one wrong-band ACK, zero accepted ACKs and `VDE_NO_ACK` at
36.535333333333 s. This establishes the existing MAC failure path
independently of gateway retry behavior.

A second temporary bridge fixture placed two records into a single bounded
TER-app FIFO. The first entered at 5 s and was submitted as request 1. The
second entered at 5.01 s while request 1 was outstanding, and remained
queued. Both carried a 1 s creation timestamp and were sent with absolute
expiry 31 s. The first callback arrived at 11.065834000461 s; only then did
the app submit request 2. Both completed, and the final check observed two
accepted, two completed, zero queued and zero outstanding. Its source and
output are retained under `/tmp/inet-adapter-c0.mJ1dfA/queue-tests/`. This
probe implements an experimental queue inside the temporary fixture. It
establishes the event ordering for the selected handoff; the production
queue, timer, overflow, stop and expiry cases remain U6-C3 work.

A separate short-data fixture submitted the 217-byte acknowledged request at
5 s with absolute expiry 5.05 s. The request completed with `VDE_EXPIRED`
at 5.05 s before any corresponding short-data transmission. Later requests in
the same fixture still completed. The modified fixture and its output are
retained under `/tmp/inet-adapter-c0.mJ1dfA/expiry-tests/`.

## Reproducibility and dependent test

The probes ran with OMNeT++ 6.5.0 and the active debug library SHA-256
`e57969aaaea530475083c31b2251b43faaf7c0463f0e984284353745dc98d417`.
The original short-data and autonomous tests and their outputs are under
`/tmp/inet-adapter-c0.mJ1dfA/`. The bridge variation's source and output are
in `tests/M20922VdeTerShortData/` under that temporary directory. It uses
the existing fixture's run 0, seed set 0 and 24 s simulation limit. Its
temporary support header has SHA-256
`291c63ab4c6a43c5bd9cb86dd6fd407d9c265bcd2f0428680b0d423fcdae2305`.

The implemented shore TER application validates the source and station IDs
and copies the bytes before its receive callback returns. It transfers the
record over a direct local gate to a UDP egress app, which uses a wired hop
to the existing `MarineObservationSink`. Deduplication and conflict
detection stay with that sink. Both bridges transfer packet ownership with
no application FIFO.

The stationary profile supports initialization and simulation teardown.
A live snapshot at finish reports queued and outstanding work, and
`discardedOnStop` stays zero in this profile. Runtime start, stop, crash
and restart are outside the profile. A future lifecycle extension needs
to define what happens when the VDE socket is binding, because `close()`
only issues a request in the bound state.

[MarineVdeTerGateway.test](../../../../../tests/protocol/maritime/MarineVdeTerGateway.test)
exercises acoustic ingress, the full byte boundary, single outstanding
ownership, submission cadence, expiry on arrival and in the queue, expiry
as a service result and later progress, real Message 92 and Message 13
transmissions, and shore delivery. The receiver-sleep case demonstrates
that receiver delivery may precede a later sender failure. The downstream
Ethernet loss case demonstrates that a successful acknowledgment may
coexist with zero unique observations at the sink.

The protocol fixture passed all seven seed-0 runs with OMNeT++ 6.5.0
in integrated debug and release builds with `--check-signals=true`.
Six related debug protocol files passed, covering acoustic and wired UDP forwarding,
TER short data and autonomous access, and AIS/ASM co-site priority and
restart. The [example](../../../../../examples/maritimegatewayvde/README.md)
ran through 24 s at seed 0. The [showcase](../../../../../showcases/maritimegatewayvde/README.md)
ran for the same duration with seed sets 0 through 4 in debug and release. Every run had one
application submission, one successful terminal callback, zero outstanding
work and one unique record.

The `TER and shore accounting` chart rendered from the five showcase runs
using `opp_charttool imageexport`. Two exports at the same size and
resolution yielded byte-identical PNGs.

The official chart runner selected the `VdeTer` configuration, completed
its 24 s release simulation and exported
`doc/media/VdeTerAccounting-new.png`. The current media pin
`f6c26aec1810660fb8a1f4ebdfe98f336dd7f000` predates the showcase. The
isolated run created its empty media directory so the exporter could
write the candidate. The comparison reported `Baseline chart not found`.

The approved first reference was then installed in the isolated local
media checkout at `showcases/maritimegatewayvde/doc/VdeTerAccounting.png`.
Its SHA-256 is `3295f67424366e189788ac834ec1ca60e8b9c6b690adeae5c6c0fab0288a7fb1`.
The media checkout remained at the same pin with this single untracked
PNG. The focused official comparison completed one 24 s release run and
reported one chart pass with zero image difference. The run log is
`/opt/workspace-opt/inet-maritime-pinned-check.wiE1am/chart-vde-local-reference.log`.

Disabling `MaritimeVdeGateway` in an isolated feature configuration left
the wired gateway enabled and excluded the adapter's source package and
both demonstration NED packages. The simulator completed
`AcousticToWired` using that NED exclusion list and reported the
`VdeTer` showcase network unavailable. This check exercised feature
selection and discovery using the integrated debug library.
