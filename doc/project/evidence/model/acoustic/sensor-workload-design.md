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
limit. A candidate bulk service needs explicit reassembly limits and a
sink receipt after reconstruction. Wait for that contract before
assigning segmentation bytes or a new format version.
