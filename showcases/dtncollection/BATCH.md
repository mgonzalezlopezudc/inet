# How many observations fit in a contact?

**Six slots can deliver all three observations.** Sending each record's
two halves and parity before starting the next record delivered only
two. Interleaving the first two halves across records delivered all
three. Planning for six slots also cut peak relay storage by one third,
from 633 to 422 serialized bytes.

```mermaid
flowchart LR
    A["🌡 Temperature A<br/>17 bytes"] --> Q["📦 Producer<br/>priority A, B, C"]
    B["Depth B<br/>8 bytes"] --> Q
    C["Salinity C<br/>11 bytes"] --> Q
    Q --> F["Complete each first<br/>A0 A1 AP B0 B1 BP"]
    Q --> I["Interleave<br/>A0 B0 C0 A1 B1 C1"]
    F --> X["🏠 Shore<br/>A and B · 25 bytes"]
    I --> Y["🏠 Shore<br/>A, B and C · 36 bytes"]
```

*Figure 1. Six submissions at one-second intervals, from 25 through 30 s.*
Zero and one denote data halves. P denotes their XOR. All nine bundles
reach the relay in both schedules. The six-slot window limits the second
hop. No packets are randomly lost in these comparisons.

## A shorter contact changes the decision

| Configurations | Actual slots | Planned symbols | Complete records | Recovered bytes | Peak relay bytes |
|---|---:|---:|---:|---:|---:|
| BatchFull, BatchInterleaved | 10 | 9 | 3 | 36 | 633 |
| BatchSix | 6 | 9 | 2 | 25 | 633 |
| BatchSpread | 6 | 9 | 3 | 36 | 633 |
| BatchBudget | 6 | 6 | 3 | 36 | 422 |
| BatchSeven | 7 | 7 | 3 | 36 | 495 |
| BatchShort | 2 | 9 | 1 | 17 | 633 |
| BatchShortSpread | 2 | 9 | 0 | 0 | 633 |
| BatchTwo | 2 | 2 | 1 | 17 | 146 |
| BatchOne | 10 | 0 | 0 | 0 | 0 |
| BatchStore | 10 | 9 | 3 | 36 | 422 |
| BatchData | 10 | 6 | 3 | 36 | 422 |

With just two unexpected slots, interleaving leaves two incomplete
records. Sending the highest priority pair first preserves temperature.
The producer uses `symbolBudget` to reserve a pair per record in priority
order, then spends remaining slots on a third symbol in the same order.
BatchOne predicts one slot and sends nothing. BatchStore limits the
producer to six bundles. The first six interleaved symbols carry parity
and left halves, so the receiver reconstructs all three right halves
even though storage refuses the last three submissions.

## Scope and reproduction

The [configuration](batch.ini) uses one batch from a known sensor.
A two-byte envelope carries version 2 and a zero-based record index,
followed by a complete [version 1 symbol](ERASURE.md). Separate decoders
verify each reconstructed record against its configured bytes. Indices
are local to this one batch of up to 256 records. The code remains
two-of-three with optional redundancy. The configured budget measures
paced submissions, independent of symbol length.

From the repository root with INET active, choose fresh directories.

```sh
for mode in release debug; do
    python3 tests/maritime/campaign.py "/tmp/batch-$mode" --mode "$mode" \
        --pattern 'dtncollection/batch.ini:Batch' --jobs 3 &&
    python3 showcases/dtncollection/check_batch.py "/tmp/batch-$mode"
done
```

All twelve cases passed in both builds. The checker verifies each
record's incoming symbols and first decodable pair, admission refusals,
forwarding counts, useful bytes and peak relay occupancy. The eleven
single-record cases and three uncoded controls also passed in both builds.

## Deriving the budget from both contacts

The [forecast comparison](forecast.ini) lets the producer read the
configured UDP convergence layers in path order. Each layer predicts
when each symbol could reach the next hop, respecting the opening,
exclusive closing time, current pacing state and bundle expiry. The next
layer uses those arrival times as its earliest possible service times.
The producer allocates pairs and redundancy from the final count.

```mermaid
flowchart LR
    S["📦 Producer<br/>up to 9 symbols"] --> A["First contact<br/>27 to 35 s"]
    A -->|"First arrival 27.002 s"| R["Relay contact<br/>25 to 31 s"]
    R -->|"Last send 30.002 s"| D["🏠 Shore<br/>4 symbols, 2 records"]
    D -.->|"Predicted capacity"| S
```

*Figure 2. ForecastOverlap.* The relay opens two seconds before the
producer can transmit. Although the contact durations are eight and six
seconds, only four paced submissions fit along the route. The dashed
edge is a calculation at the producer. No feedback packet is sent.

| Case | Limiting condition | Feasible slots | Submitted | Recovered bytes |
|---|---|---:|---:|---:|
| ForecastSix | Six-second relay contact | 6 | 6 | 36 |
| ForecastSource | Four-second source contact | 4 | 4 | 25 |
| ForecastRelay | Two-second relay pacing | 3 | 3 | 17 |
| ForecastOverlap | Delayed first hop | 4 | 4 | 25 |
| ForecastMiss | First hop opens at relay close | 0 | 0 | 0 |
| ForecastExpiry | Second predicted arrival equals expiry | 1 | 0 | 0 |
| ForecastTick | Lifetime extended by 1 ms | 2 | 2 | 17 |
| ForecastCapped | Explicit ceiling of two submissions | 2 | 2 | 17 |

The 2 ms per-hop delay is a scenario assumption. In ForecastExpiry
the second predicted arrival is 26.002 s. A lifetime of 25,001 ms
from creation at 1 s makes 26.002 s the first expired millisecond.
ForecastTick moves that cutoff to 26.003 s. The forecast assumes one
static contact per hop, packets that fit the link and no competing
traffic. It neither reserves capacity nor learns the path over the
network. The configured module order supplies that knowledge.

```sh
for mode in release debug; do
    python3 tests/maritime/campaign.py "/tmp/forecast-$mode" --mode "$mode" \
        --pattern 'dtncollection/forecast.ini:Forecast' --jobs 3 &&
    python3 showcases/dtncollection/check_batch.py "/tmp/forecast-$mode" --forecast
done
```

All eight cases passed in both builds. Separate release checks rejected
two contacts on a hop, a negative delay, an empty record and an invalid
negative symbol budget.
