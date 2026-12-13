# Static laboratory range measurements

> **Kind:** report · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [U14 plan](../../../../../plan/pending/u14-acoustic-ranging-localization.md), [underwater scene coordinates](environment-coordinates.md)

The fixture uses the U5 local Cartesian convention in metres, with x east, y south and z up. The origin is a surveyed corner of a synthetic tank whose water surface is at z=5 m. The reference coordinates are `origin=(0,0,0)`, `east=(4,0,0)`, `south=(0,4,0)` and `up=(0,0,4)`. The synthetic sensor truth is (1,1,1) and belongs to fixture generation and independent error evaluation. Replay exposes observations alone. Any later solver supplies its own reference configuration.

## Input and replay

The [offline reader](../../../../../examples/syntheticacousticranging/range_trace.py) validates a UTF-8 CSV with the header `frameId,referenceId,timeNs,valueM,valid`. The caller supplies the frame and valid reference IDs. Times are unsigned decimal nanoseconds in the nonnegative signed 64-bit range at 1 ns resolution. Times must increase strictly within each reference stream. The reader rejects missing or extra fields, mixed frames, unknown references, nonfinite or negative values, distances that underflow to zero, invalid flags, and duplicate or reversed time for a reference. An unavailable observation has flag 0 and a zero placeholder. The reader limits input to 1 MiB and 10,000 rows and validates the entire file before returning immutable records.

Replay sorts by timestamp and reference ID and emits one group per observed tick. A consumer can iterate the same loaded trace repeatedly without changing it. It sees missing references as absent rows and receives explicit unavailable rows at their declared ticks. The estimator keeps the latest observation per reference, applies incoming rows before evaluating any expiry at that tick, and publishes one result per evaluation tick. At 1 ns resolution the sample remains eligible through equality with the configured age limit and expires one tick later. The replay evaluates without new input when a sample crosses that boundary.

## Independent numerical controls

The exact distances from the sensor to the four references are √3, √11, √11 and √11 m. The axis-aligned fixture permits an independent calculation by subtracting the first squared distance equation from each of the other three. For example, the x coordinate is `(16 + r_origin² − r_east²) / 8`. These equations fix the unique position (1,1,1). Direct distance substitution gave an RMS residual of 0 m in binary64.

Replacing the first two distances by 1 m makes them inconsistent with the 4 m separation between the first two references. Their signed residuals sum to at least 2 m by the triangle inequality. The RMS over all four references is therefore at least √0.5 m. The same fixture-specific calculation produced a finite candidate (2,0.75,0.75) with an RMS residual of 0.9810761316 m. A 0.1 m tolerance distinguishes these two synthetic controls. Collinear references lack three independent difference equations. A missing reference leaves fewer than the four observations required by this fixture.

The [offline estimator](../../../../../examples/syntheticacousticranging/estimate_static_position.py) uses the fixture-specific equations with the fixed reference arrangement above. Its statuses distinguish input errors, too few usable ranges, unsupported reference geometry, failed or nonfinite computation and a residual above the 0.1 m fixture tolerance. An estimator for other lab geometries requires its own solver and qualification.

## Verification

`python3 -B -m unittest discover -s examples/syntheticacousticranging -v` passed thirteen original tests. The reader tests exercise exact and seeded biased traces, missing and unavailable observations, equivalent same-tick order, repeat traversal without random draws, malformed input, UTF-8 and resource limits. Estimator checks include the exact position, inconsistent residual lower bound, invalid and degenerate inputs, exception and nonfinite solver controls, immediate invalidation by an unavailable sample and age boundaries. With the oldest sample at tick 0 and three others at tick 5, an age limit of 10 ns gives a valid result through tick 10 and an insufficient result at tick 11. At tick 16 the result has no observation time. Supplying a replacement at tick 11 publishes one valid result.

The [documented offline workflow](../../../../../examples/syntheticacousticranging/README.md) generates two CSV traces, then reads and estimates them together. For the seed 7 comparison the valid position errors were 0.012743 and 0.009417 m at ticks 0 and 5, with RMS fit residuals 0.018085 and 0.019166 m. Both quantities were zero at those ticks for the exact trace. At tick 16 both estimates were insufficient with no numeric residual or error. The CLI test checks all three outcomes and leaves truth out of the estimator API.

## Native trace replay

C1 uses the existing CSV validator as the offline input reader. The
exporter groups typed records by timestamp in an XML file that OMNeT++
can load with `xmldoc()`. The native source checks the configured frame,
reference set, exact nanosecond tick order, finite range values, validity
flags and duplicate keys before it schedules its first event. This uses
the existing XML reader and avoids a second CSV parser or interpreter
dependency in the model. The signal exposes an entire immutable observation
group, including explicit unavailable rows. The listener can copy the
group if it needs to keep the result beyond the callback. The native
replay does no evaluation or timestamp conversion at reception.

The [module test](../../../../../tests/module/SyntheticAcousticRange_1.test)
checked two groups at 0 and 5 ns, exact ranges, the generated seed-7 input,
reference ordering and absent versus unavailable observations. A duplicate
reference in the second group was refused during initialization. The
sixteen Python tests passed together. The
`SyntheticRangeLab` example reported two groups in both exact and biased
debug runs and in the exact release run. A 1 ps simulation was refused
during initialization. An isolated debug build with
`SyntheticAcousticRanging` as its only enabled feature also ran the exact
example. Logs and results are under `/tmp/inet-range-replay.6dz963/`.

The simulation source is supplied by the independent
`SyntheticAcousticRanging` feature. The position solution and expiry
analysis remain the qualified offline C2 path. It uses no application
packet exchange, radio, mobility state or simulator ground truth.

## Packet timestamp investigation

The generic packet-level receiver copies the whole-signal arrival start
and end into the local `SignalTimeInd` tag. The FAMA framing fixture
reads the tag at the receiving radio's upper-layer gate. In the clean
case the RTS arrives from 1.200 to 1.450 s and the DATA from 3.200 to
4.000 s, with both packets handed up at their tagged end. The overlapping
interference controls distinguish a bit-error packet with arrival
timing from a DATA frame that the radio suppresses. A gated-out frame
provides no upper-layer timestamp. All nine fixture cases passed with
acoustic FAMA enabled in debug and release on `c429237a68`.
[Receiver tag creation](../../../../../src/inet/physicallayer/wireless/common/base/packetlevel/ReceiverBase.cc#L102) · [Framing fixture](../../../../../tests/module/AcousticFamaPhyFraming_1.test).

The fixture's transmitter times come from a separate simulator probe.
The receive tag describes a local arrival in simulation time. A
two-way exchange would need separately qualified remote transmit-time
observability, the mapping between endpoint clocks, and a way to
distinguish reply turnaround from transit time. The fixture establishes
none of those contracts.

The U14-C3 timestamp investigation established the receive boundary.
The laboratory estimator uses the pre-generated range trace.

### Endpoint clock qualification

The [synthetic clock fixture](../../../../../tests/module/SyntheticEndpointClockTiming_1.test)
reads two existing INET oscillator-based clocks at four prescribed
events at 100, 110, 130, and 140 ms of simulation time. The clocks
start at different offsets. Subtracting elapsed intervals within each
clock cancels those offsets. With equal rates the two local intervals
are 40 and 20 ms, so their difference is 20 ms. With the second clock
running at twice the rate for a clear numerical control, the two
intervals read 40 and 40 ms. Their uncorrected difference is zero.
The preconfigured rate ratio recovers the 20 ms reference.
Both clock cases passed in debug and release.

An exchange needs local clock readings at its actual transmit and
receive boundaries. The existing clock conversion
API accepts current or future simulation times. Mapping a recorded
arrival tag after the fact therefore needs a defined historical mapping
or a reading captured during the modeled event. A real exchange also
needs a qualified way to associate a response with its request and
account for reply timing. The clock fixture is an isolated arithmetic
control, with no wire format or operational ranging result.
[Clock contract](../../../../../src/inet/clock/contract/IClock.h).

### Synthetic packet timing qualification

The [native packet fixture](../../../../../tests/module/SyntheticPacketTiming_1.test)
exchanges two packets between fixed test endpoints in the synthetic
tank. Two GenericRadio modules use the direct-path acoustic medium.
The fixture uses 30 m separation and 1,500 m/s propagation speed,
giving an independent one-way delay of 20 ms. Each test packet has
4 bytes of fixture data and a 96-bit generic PHY header, so the
1,000 bit/s configuration occupies 128 ms.

The initiator captures its local clock at the request's actual
transmission end and at the reply's actual reception start. It uses
the second reading only after the same packet completes and reaches
the upper gate without a bit error. The responder captures its clock
at request reception end, schedules a local-clock wait, and measures
that elapsed time for the reply. Its actual transmission-start
callback checks that the encoded interval reaches the radio unchanged.
The four test bytes carry a direction field, a request identity, and
the responder's elapsed whole milliseconds in two bytes. These fields
belong to the fixture. The wire format of a reusable exchange remains
outside this qualification.

```mermaid
sequenceDiagram
    participant A as Initiator
    participant B as Responder
    A->>B: Request TX from 100 to 228 ms
    Note over A: Capture local clock at 228 ms
    Note over B: Request RX ends at 248 ms
    Note over B: Wait 60 ms on the responder clock
    B->>A: Reply TX from 308 to 436 ms
    Note over A: Capture local clock at 328 ms arrival start
    Note over A: Validate completed reply at 456 ms
```

In the equal-rate control the initiator's two clock readings are
100 ms apart. The encoded wait is 60 ms and the difference is
40 ms, consistent with the two 20 ms path intervals. Distinct
endpoint offsets cancel in each local elapsed interval. With the
responder clock at twice the rate for a clear numerical control, the
same 60 ms local wait occupies 30 ms of simulation time. The raw
difference becomes 10 ms. Applying the configured rate ratio in the
test oracle recovers 40 ms. The rate ratio is a configured control input.

| Case | Expected disposition |
|---|---|
| Equal rates, distinct clock offsets | One matching reply before the deadline and a 40 ms interval difference |
| Different rates | One matching reply and the expected 10 ms uncorrected interval |
| Missing reply | One expiry and zero reply arrivals |
| Wrong identity | One ignored reply and one expiry |
| Late completion | One expiry and one ignored reply whose arrival began before the deadline |
| Completion at the deadline, timer first | One expiry and one ignored reply |
| Completion at the deadline, packet first | One expiry and one ignored reply |

All seven cases passed in debug and release with Clock, GenericRadio,
Mobility and AcousticThreshold enabled. The existing clock-only and
FAMA framing fixtures passed in both modes alongside them.

These controls use an exclusive deadline in simulation time and one
outstanding request.

### Reusable exchange research

The follow-up extends the same native fixture. The three rate cases and
the aligned case use fixed, known rates rather than a rate estimate. Let
`a` and `b` be endpoint clock nanoseconds per simulation nanosecond.
Divide each measured interval by its own rate before subtraction.
The result is the sum of the two propagation intervals. Within the
stationary reciprocal fixture, half that sum gives a one-way interval.
The clock-rate ratio alone leaves the absolute time scale unresolved.
[Two-way timing analysis, §3.1](https://pmc.ncbi.nlm.nih.gov/articles/PMC6387385/#sec3-sensors-19-00616).

| Follow-up case | Native result |
|---|---|
| Initiator twice as fast | The initiator measures 200 ms, the reply carries 60 ms, and the corrected two-leg interval is 40 ms. |
| Both clocks twice as fast | The measured intervals are 140 ms and 60 ms. Subtracting them directly gives 80 clock-ms. The corrected two-leg interval is 40 ms. |
| Responder handoff deferred 10 ms | The reply still carries 60 ms. Transmission starts after an actual 70 ms responder turnaround. The accepted test packet implies 50 ms for a channel whose two-leg interval is 40 ms. The callback detects the mismatch even though the receiver cannot infer it from that packet. |
| Initiator clock stepped by 5 ms after departure | `SettableClock` emits clock-change notifications. The packet completes normally and the fixture discards its timing sample because its transmit and receive readings became incomparable under the configured rate. |
| Same-instance exchange-state reset at 350 ms | The fixture cancels the pending deadline while the first reply is on the air. That reply finishes at 456 ms and contributes no sample. A fresh request at 500 ms uses the next identity and completes at 856 ms. |

All 12 native runs passed in debug and release with seed zero. The
reset case drives the exchange state in the test endpoint and keeps the
radio running, so the stale reply actually reaches the upper gate.
A native `LifecycleOperation` on a reusable endpoint remains an
implementation acceptance test. The native fixture checks missing,
wrong-sequence and late replies. Five offline tests confirmed the
exact clock arithmetic, a wrong peer and an old reply while a new
key is pending, the strict completion boundary, failed decode and
conversion of a static estimator result. Run
`python3 -B doc/project/evidence/model/acoustic/verify_synthetic_ranging_contract.py -v`.
[Exact research vectors](verify_synthetic_ranging_contract.py).

#### Synthetic endpoint contract

The [endpoint](../../../../../src/inet/applications/ranging/exchange/SyntheticRangingEndpoint.ned)
is wired directly to its own whole-frame GenericRadio and local clock.
Keep one pending initiator request and one responder wait in their
respective endpoints. Extend the existing local radio signal path.
Record the request transmit end and the corresponding reply receive
start in initiator clock time. Use the local reception's transmission
ID to connect receive-start and receive-end notifications, then check
the delivered packet's immutable fields and error status at the upper
gate. The transmission ID serves local event correlation only. Peer
acceptance uses the configured endpoint IDs carried in the decoded
packet. [Radio callbacks](../../../../../src/inet/physicallayer/wireless/common/radio/packetlevel/Radio.cc) · [Clock contract](../../../../../src/inet/clock/contract/IClock.h).

For a separate native qualification, use an exact 22-byte laboratory
record in network byte order. The fields are version 1 (u8), kind
request 1 or reply 2 (u8), requester and responder IDs (two nonzero,
distinct u16 values), request sequence (positive u64), and turnaround
in responder clock nanoseconds (u64). The request writes zero in the
last field. A reply echoes the endpoint IDs and sequence and writes
the configured nonnegative representable turnaround. Reject wrong
length, values, direction, or unconfigured endpoint IDs. Admit a
decoded reply only while its full key is pending and its reception
completes strictly before the simulation-time deadline. Consume the
key on the first accepted reply. Preserve the initiator's monotonic
sequence on stop and crash of the same instance and fail at exhaustion.
Expire the pending exchange and cancel the responder wait through
their owning clocks and timers. Keep a clock-generation reading with
each capture, invalidate a pending elapsed interval on any supported
clock change, and test that a clock-event callback scheduled before
an adjustment cannot commit a reply afterward.

The responder must be ready to submit at its selected departure tick.
The first candidate uses an idle radio with no queue, transmission
switching, other producer, or delayed gate. Encode the responder's
local interval at submission and verify equality at that radio's actual
departure callback. A mismatch fails the fixture because the already
committed bytes cannot reflect a later start. Other compositions need a
qualified precommit hook or a distinct timing protocol. With 30 m and
1,500 m/s as above, the new record occupies 272 ms including the
96-bit generic PHY header at 1,000 bit/s. An aligned request starts
at 100 ms and completes transmit at 372 ms. The reply starts at
452 ms, arrives at 472 ms and completes at 744 ms. The candidate's
default exclusive deadline is 800 ms. Each equality control
overrides the deadline to 744 ms, with one control for each order
of deadline timer and packet completion. These are independent wire
oracle values. The earlier packet-timing fixture uses its separate
four-byte encoding.

`SyntheticRangingEndpoint` is available under the
`SyntheticAcousticRangingExchange` feature. Send a trigger to the
initiator's `requestIn` gate while it is idle. Both endpoints use local
clocks with periodic clock-time telemetry disabled. Configure their two
fixed rates independently and use nanosecond simulation resolution.
The supported lab scenario uses stationary links, undelayed radio
gates and a responder whose radio can depart on the selected tick.
The endpoint emits `observationGroup` with the observation timestamp
and validity described below. Trace replay remains a separate feature
dependency with its own NED model.

The [native acceptance fixture](../../../../../tests/module/synthetic-ranging-endpoint.md)
passed all 19 cases in debug and release. The nominal exchange
reported 30 m with an observation time of 372 ms. The two
configuration probes rejected delayed departure and delayed upper-gate
delivery. The original timing, clock, trace-replay and Slotted FAMA
fixtures passed alongside it.
The IdealClock teardown control ends with a pending responder timer.
The endpoint cancels that timer during pre-deletion while the clock
still exists. The pre-fix release crashed during network cleanup.

#### Observation and DBR boundary

A successful static exchange can supply a typed
`SyntheticRangeObservationGroup` for one configured lab reference.
Stamp the observation with the simulation tick of actual request
transmit end. The consumer receives it after reply completion and
checks both the observation time and the age at delivery. If a
transmitted attempt expires or becomes invalid while the endpoint is
up, emit one unavailable observation for that reference with the
same transmit-end tick and zero placeholder. If a request never
reaches transmit end, record the submission failure locally and
leave the observation stream unchanged. Provide position truth only
to the fixture oracle. The existing replay grants
this type an immutable per-tick signal and the offline solver uses a
fixed four-reference tank. A single exchange alone gives no depth.
An offline DBR adapter can map a valid, same-frame solved z coordinate
to positive-down millimetres using the configured tank surface. Reject
an above-surface estimate, wrong frame, or out-of-range conversion.
Round ties upward after checking the unrounded depth domain. Its
exclusive validity is the oldest contributing observation plus the
admitted age plus one representable tick. An invalid solution can emit
a withdrawal. The oracle's 5 m surface and 1 m estimated z produce
4,000 mm at tick 5 with exclusive validity at tick 11, even though its
youngest observation arrives at tick 5. The solver now retains both
ends of the usable observation interval.
The [depth exporter](../../../../../examples/syntheticacousticranging/export_dbr_depth.py)
creates the existing native DBR trace format. The composed test
regenerates its XML from the static CSV inputs and checks forwarding
at the exclusive validity boundary and after explicit withdrawal.
[Native DBR handoff](../../../../../tests/protocol/underwaterrouting/dbr-estimate-replay.md#static-range-solver-handoff).
[Observation group](../../../../../src/inet/applications/ranging/SyntheticRangeObservationGroup.h) · [DBR input contract](../../../../../plan/pending/u8-underwater-routing.md#u8-c4-follow-up--qualify-time-varying-local-estimates-for-dbr).

The [native ranging handoff](../../../../../tests/protocol/underwaterrouting/dbr-estimate-replay.md#native-ranging-solver-handoff)
captures the endpoint's typed observations from four independent
radio exchanges. Its CSV carries request transmit-end and actual
delivery ticks separately. The offline solver waits until delivery
to use an observation and applies the age bound to transmit-end.
A later failed exchange supplies an unavailable origin observation
and withdraws the estimate. The generated traces drive the production
DBR relay at the expiry and withdrawal boundaries. Four additional
exchanges are staggered by 100 ms. A later origin timeout and a
successful request after responder restart withdraw and restore the
solution. Native DBR checks admission before a complete solution,
pending cancellation, outage admission and forwarding after recovery.

## Seeded tank comparison

U14-C4 replays the generated four-reference tank traces for seeds 0
through 31 and an exact control. Each seed contributes one estimate
at 0 ns and one at 5 ns. The distribution for each tick uses 32
estimates and each tick uses the same seeds. The range generator adds
a uniform positive bias between 0.01 and 0.03 m. Replay uses a 10 ns
age limit and a 16 ns horizon.

| Evaluation | Valid seeded estimates | Median position error | Median RMS fit residual |
|---|---:|---:|---:|
| 0 ns | 32 of 32 | 15.907 mm | 23.102 mm |
| 5 ns | 32 of 32 | 16.629 mm | 22.086 mm |

Both exact estimates have zero error and zero residual. Every trace
reports insufficient observations at 16 ns, with no remaining usable
sample. The script checks these statuses and evaluates position error
against the fixture truth only after estimation. All 16 Python tests
passed, and the same environment reproduced the PNG byte for byte.
[Reproduction and figure](../../../../../examples/syntheticacousticranging/README.md#position-error-across-seeds).
