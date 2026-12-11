# DTN observation forwarding

The optional gateway retains the inherited observation FIFO and pace.
The DTN service submits a complete v1 observation record as a bundle
application data unit through a zero-delay local request gate. The gateway
retains request metadata until it receives the BPA's typed admission result.
The source ID, observation sequence, creation time and payload bytes survive
both convergence-layer hops. The BPA assigns its own bundle identity.
[Selector](../../../src/inet/applications/maritimedtnvde/MarineDtnMultiBearerGateway.cc)
[Bundle forwarding profile](../dtn/bundle-contacts.md)
[Wire subset](../dtn/bundle-format.md)

The final observation adapter reconstructs the original exclusive deadline
from the observation's creation time and the same configured maximum record
age. The adapter rejects stale arrivals before the ordinary sink's duplicate
and freshness accounting. The destination boundary is exercised independently
of bundle expiry in the module fixture.
[Destination adapter](../../../src/inet/applications/maritimedtn/MarineDtnObservationSink.cc)
[Destination boundary test](../../module/MarineDtnObservationSink_1.test)

## Contact and deadline checks

The test generates the observation at 1 s. The gateway offers it at 2.1 s
with an observation deadline of 4.5 s. The shared BP epoch offset is
1000 ms, so the bundle creation timestamp is 3100 ms and its lifetime
is 2399 ms. The wired UDP convergence layer submits at 2.2 s on the
first contact and 3.1 s on the second. A later relay contact at 3.4 s
sends the same 95 B bundle again. The receiving BPA counts the duplicate
and the observation sink receives one unique record. The monitor compares
the relay and receiver bytes with the original submitted bundle.

The fractional-deadline control offers the record at 2.099999999 s with
an observation deadline of 4.5005 s. The bundle creation timestamp is
3099 ms and the lifetime is 2400 ms. Its first expired simulation tick
is 4.5 s, the opening of the second contact. The relay therefore submits
no copy. In the same-millisecond control, both the opportunity at 2.1001 s
and the deadline at 2.1009 s lie in a partially valid bucket. The record
stays queued until expiry.

## Accounting and lifecycle checks

| Case | Handoffs | Admitted | Rejected | Unknown | First / second CLA submissions | Unique DTN / UDP receipts |
|---|---:|---:|---:|---:|---:|---:|
| Two contacts and repeat | 1 | 1 | 0 | 0 | 1 / 2 | 1 / 0 |
| Fractional deadline | 1 | 1 | 0 | 0 | 1 / 0 | 0 / 0 |
| No contact | 1 | 1 | 0 | 0 | 0 / 0 | 0 / 0 |
| BPA capacity refusal | 1 | 0 | 1 | 0 | 0 / 0 | 0 / 0 |
| Delayed admission result | 1 | 1 | 0 | 0 | 1 / 1 | 1 / 1 |
| Same-millisecond deadline | 0 | 0 | 0 | 0 | 0 / 0 | 0 / 0 |
| Graceful stop with pending result | 1 | 1 | 0 | 0 | 1 / 1 | 1 / 0 |
| Application crash with pending result | 1 | 0 | 0 | 1 | 1 / 1 | 1 / 0 |

With a delayed admission response, UDP can submit the next queued
record at 3.1 s while the first record's result remains pending until
3.6 s. The application stop drains the pending result before completing.
In the crash case the independent BPA still owns the admitted bundle and
the gateway counts an unknown disposition once. The late result increases
only the stale-result count. These controls cover application lifecycle
while the local BPA remains up.
