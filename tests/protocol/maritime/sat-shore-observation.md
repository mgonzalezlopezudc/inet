# Allocated satellite observation through to shore

U16-C5 qualifies the proposed vessel-to-shore composition with test-local
SAT endpoints. The vessel submits a 34-byte observation generated at 63 s
to the existing allocated VDE-SAT service at 64 s. The satellite endpoint
checks the vessel ID, destination ID, record bytes and age before handing
off. The named `groundPath` adds 2 s. The production UDP egress sends
the intact record across 100 Mbps Ethernet to the shore observation sink.
The sink fixture checks the same absolute deadline before calling the
production observation acceptance path.

```mermaid
sequenceDiagram
    participant V as Vessel SAT socket
    participant S as Satellite SAT socket
    participant G as Ground UDP egress
    participant R as Shore observation sink
    V->>S: Allocated segment carrying one observation
    S->>G: Checked observation over the 2 s groundPath
    G->>R: IPv4 UDP carrying the original record
    Note over R: Accept only before the original expiry
```

The SAT receipt occurred at 94.420662098856 s in the visible fixture.
The ordinary shore receipt occurred at 96.420669188856 s. The difference
includes the 2 s ground path and 7.09 µs of modeled Ethernet delivery.

| Case | Sender result | SAT receipt | UDP submission | Unique shore receipt | Expired at shore |
|---|---|---:|---:|---:|---:|
| Ordinary delivery | Success | 1 | 1 | 1 | 0 |
| 93 s expiry | Expired | 0 | 0 | 0 | 0 |
| 96 s expiry in the ground path | Expired | 1 | 1 | 0 | 1 |
| Unbound shore port | Success | 1 | 1 | 0 | 0 |
| Visibility loss before the data arrival | No ACK | 0 | 0 | 0 | 0 |
| Deadline at the shore arrival tick | Expired | 1 | 1 | 0 | 1 |
| Deadline 1 ps after shore arrival | Expired | 1 | 1 | 1 | 0 |

Seed zero and 1 ps ticks were used throughout. Native `opp_test` passed
all seven cases in debug and release. Logs and per-case scalar files are
under `/tmp/inet-sat-shore.v74LFe`. The real SAT service, ground delay
and UDP delivery are exercised here. The test-local endpoint and
configured ground delay are the qualification scope. A production
adapter still needs its own configuration, admission, lifecycle and
bounded accounting contracts.

## Production adapter

`MarineVdeSatSender` binds to the vessel's `satApp` service gates and
accepts validated v1 records on `localIn`. It allows one request in
flight and tracks submitted identities through their original expiry.
Duplicates and excess concurrent or retained requests are refused locally.
There is no end-to-end retry based on a sender outcome.

`MarineVdeSatReceiver` binds to the satellite's service and checks
the configured vessel ID, destination ID, payload bound, and age before
emitting the original record on `groundOut`. Connect that gate through
the modeled ground path to the `MarineVdeUdpEgress` app. Configure
`MarineDeadlineObservationSink` on the shore UDP port with the same
`maximumAge` as both SAT endpoints. Sender result, SAT receipt, ground
handoff and final UDP receipt are counted separately. Graceful restart
requires confirmation that the old SAT socket closed before the adapter
binds a fresh socket. The sender retains submitted identities to their
original deadlines across that restart. A crash or stop timeout with an
unconfirmed binding blocks restart.

`MarineVdeSatAdapter.test` uses the real production adapters for the
same seven paths above, plus a replay after successful completion, a
second offer while the first is outstanding, and an above-limit offer.
Three more runs exercise graceful shutdown and restart of the sender
application, the vessel, and the satellite. Both sender restart controls
interrupt the old request, suppress its replay and deliver a new record.
The satellite restart interrupts no active transfer and delivers a second
record after rebinding. The fixtures check complete final bytes and
independent hop counts.

All thirteen production-adapter cases passed in both native debug and release
under `opp_test`. Logs and scalar files are under
`/tmp/inet-sat-restart.D2Dpxf`.
