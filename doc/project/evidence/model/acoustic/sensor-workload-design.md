# Observation workload and forwarding qualification

> **Kind:** report · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [U15](../../../../../plan/pending/u15-marine-sensor-applications.md)

The numeric workload, freshness analyzer and batching fixtures are exercised through the existing observation source and sink. The comparison records sample generation, network record generation, actual receipt and age as distinct events. [Wired protocol evidence](../../../../../tests/protocol/maritime/numeric-observation.md) · [Acoustic comparison](../../../../../examples/maritimegateway/README.md).

## Deadline policy investigation

This hand trace isolates the effect of queue ordering. Two distinct 18 B readings fit a queue of two records. With a 5 s age limit, the newer record is generated at 5 s and enters first at 5.1 s. The older record was generated at 1.5 s and enters next at 5.2 s. Service is available from 6 s with 2 s pacing and 0.25 s delivery delay. Expiry is exclusive at 6.5 s and 10 s for the older and newer records respectively.

| Policy | First submission and delivery | Next disposition |
|---|---|---|
| Current FIFO | Newer at 6 s, delivered at 6.25 s | Older expires at 6.5 s |
| Candidate earliest deadline | Older at 6 s, delivered at 6.25 s | Newer submits at 8 s and arrives at 8.25 s |

With one queue slot the older record is refused when it arrives. With both
records expiring at 6 s the expiry sweep removes both before transmission.
Equal deadlines retain FIFO order. Earliest-deadline selection alone has
no unconditional starvation guarantee under sustained overload.

The [native queue probe](../../../../../tests/module/MarineObservationQueueOrder_1.test)
feeds controlled UDP indications to the production gateway. A test-local
subclass selects the earliest absolute deadline at submission while the
production admission, expiry, pacing and accounting run in both cases.
All five cases passed in debug. FIFO submitted only the newer record
at 6 s. The candidate selected the older one at 6 s and the newer one
at 8 s. The controls reproduced the one-slot overflow, the two expiries
at 6 s and FIFO order for equal deadlines. With open service and enough
queue capacity, an earlier deadline admitted ahead of every service
opportunity can still delay a waiting record until expiry. This fixture
qualifies the queue decision and accounting under its controlled ingress.

### A reserved oldest-first submission

The extended native probe adds a third arrival at 7.1 s. The three
records expire at 10, 8 and 9 s in admission order. Pure earliest deadline
submits record 2 at 6 s and record 3 at 8 s, and record 1 expires. Reserving
every second successful submission for the oldest still-eligible admission
instead submits record 2 at 6 s and record 1 at 8 s. Record 3 then expires.
Both policies admit all three records and end with zero queued bytes.

Set `udpOldestFirstInterval = K` on the base UDP gateway, with `K >= 2`
and a finite positive `maxRecordAge`, to enable this policy. The default
zero selects FIFO. The policy keeps admission order among records with
equal deadlines and applies the expiry sweep before selection. It numbers
successful local submissions from one on each start. A closed window,
expiry sweep, failed admission or local pre-submission drop does not
advance the count. With a reservation every `K` submissions, an
admitted, continuously eligible record with `q` earlier admissions ahead
gets a turn within `K × (q+1)` successful submissions, including its own.
New admissions cannot take an older record's reserved position. The
bound counts service opportunities. An outage, local refusal or expiry
can still prevent delivery. The native queue fixture exercises the
production policy. Its pure earliest-deadline selector is a test control.
The multi-bearer gateways retain FIFO.

The recorded acoustic-to-wired observatory run also used the production
gateway at seed zero with both `K=2` and FIFO. Both runs delivered all
three observations within 10 s of generation and produced byte-identical
freshness reports. The native queue fixture supplies the differing
admission and generation order needed to observe selection.

## Bulk records

The observation header carries the length of one complete record. The selected no-fragmentation UDP path and VDE service cap bound that record. Carrying larger logical objects would require a separately defined service. Its qualification must cover segment identity, maximum retained bytes, timeout, duplicate or conflicting segments, and end-to-end completion before a new wire format is proposed.

At a configured IPv4 MTU of 1500 bytes with no IPv4 options, UDP can
carry 1449 observation payload bytes after the 28-byte network and
transport headers and the 23-byte observation header. The qualified
TER short-data path permits a 194-byte observation payload. Batching
complete readings cannot transport one object above either relevant
limit.

A candidate can forward opaque segment records through the existing
gateway and use a dedicated bulk sink port. The proposed v1 segment
header is 24 bytes, in network order.

| Bytes | Field |
|---:|---|
| 1 + 3 | Version 1 and three zero reserved bytes |
| 8 | Source-assigned object ID |
| 4 | Complete object size |
| 2 + 2 | Zero-based segment index and total segment count |
| 4 | CRC-32 of the entire object |

Use 170 bytes per nonfinal segment for the shared TER and UDP profile.
Accept nonempty objects up to 65,536 bytes, with a final segment of 1–170
bytes and a self-consistent count. Bound each receiver to four active
objects and 262,144 reserved payload bytes. Keep segment metadata bounded
by the maximum 386 indices per object. Deduplicate using outer origin,
object ID and segment index, and require consistent size, count, CRC and
generation timestamp. Each outer segment record has its own sequence.
Exact duplicates do not extend the generation-based deadline. A conflict
invalidates the object until that deadline. Delivered identity markers
need the same deadline and a separate cap with admission refusal when
that cap is exhausted. Check the exclusive deadline before admission or
final delivery. Reassemble by index and emit one sink receipt only
after a full-object CRC match. The existing UDP and TER handoff results
remain per record. These limits and the header are a candidate for
review and require independent wire and reassembly controls before
production use.

The header oracle for object 7 with the ASCII data `123456789` gives
`0100000000000000000000070000000900000001cbf43926`. Independently
calculated split boundaries are 170 bytes in one segment, 171 bytes
in two (170 + 1), and 65,536 bytes in 386 (385 × 170 + 86). Reassembly
coverage uses the [bounded reference receiver](verify_bulk_reassembly.py).
It passed reversed segment order up to the 65,536-byte case, exact
duplicates, contradictory bytes, malformed lengths, CRC mismatch,
exclusive expiry, and independent byte and identity limits.

The reference reserves one replay-ledger entry when it admits a new
object. Its combined active and terminal identity capacity is 16. An
active entry becomes a terminal marker on completion, contradictory
contents or checksum failure. This transition always has space, even
when no new object can be admitted. Active objects reserve their full
declared payload size. Both reservations expire at the original deadline.
The native bulk endpoints use these bounds.
`MarineBulkObservationSource` emits paced observation records, and
`MarineBulkObservationSink` reassembles them on a dedicated UDP port.
The production UDP gateway carries the original opaque segment records.
The wired fixture checks complete delivery at both 171 and 65,536 bytes,
plus the fault cases. [Bulk protocol fixture](../../../../../tests/protocol/maritime/bulk-observation.md).
The acoustic UDP and acknowledged TER showcase reconstructs a 320 B
object in two segments and checks shore expiry and unbound-port controls.
[Bulk observatory](../../../../../showcases/maritimegatewayvde/README.md#bulk-observatory).
