# When does the buoy know that shore received a reading?

**Eight observations required eight transmissions with feedback and
sixteen without it.** In both cases the shore application accepted eight
unique records. The additional traffic came from missing confirmations
on a working Ethernet link.

The existing `BufferedSurface` control completed in both release and
debug with eight submissions, eight unique arrivals and no duplicates.
Its default gateway sends each record once without waiting for replies.
The ten feedback cases below use the new opt-in gateway.

The [feedback experiments](feedback.ini) use the charted gateway and its
two acoustic senders. Four survey readings from source 42 and four sensor
readings from source 43 accumulate before the contact opens at 20 s.
The simulation lasts 45 s at seed zero. Unless a case overrides it, the
buoy waits one second for a response and may retry once.

```mermaid
sequenceDiagram
    participant A as 🌊 Acoustic source
    participant B as 📦 Buoy
    participant S as 🏠 Shore
    A->>B: Source 43, sequence 3, generated at 19 s
    B->>S: UDP record at 20 s
    alt Reply enabled
        S-->>B: 21-byte confirmation
        Note over B: Advance confirmed time for source 43
    else No reply
        B->>S: Retry at 21 s
        Note over S: Count duplicate, preserve original
    end
```

*Figure 1. The source-to-buoy hop remains unchanged. The reverse UDP
datagram crosses Ethernet from the sink to the buoy's output socket.*

## What counts as a confirmation?

The sink option `acknowledgeObservations` defaults to false. When enabled,
the sink acknowledges a valid first arrival or an identical duplicate.
A conflicting duplicate receives no reply. The project-local response
contains type 0x81, the four-byte source, eight-byte sequence and eight-byte
generation timestamp in network byte order. It excludes payload and length.
The buoy checks address, port and the entire response against its single
outstanding record. The identity assumes a source never reuses a sequence
and timestamp for different payloads. There is no authentication.

The [feedback gateway](../../src/inet/applications/maritime/MarineFeedbackGateway.ned)
keeps one transmitted copy outside its bounded waiting queue. A retry
uses the same bytes and shares the normal pacing and contact constraints.
The minimum delivery time is a configured estimate. An attempt must leave
strictly more than this interval before expiry. Confirmations advance the
source's generation time monotonically. A restart clears the in-memory
history and outstanding copy.

## How does the order change?

Below the congestion threshold the buoy serves the oldest queued item.
Otherwise it considers alarms, commands, telemetry and bulk in that order.
The mapping is by source, with one optional source for each non-telemetry
class. Within a class the score is the positive increase over the latest
confirmed source timestamp divided by serialized record bytes. A new
source starts at time zero. Equal scores retain arrival order. Every
fourth initial submission reserves service for the oldest waiting record.

| Policy | First four submissions | Latest sensor reading sent |
|---|---|---:|
| FIFO | 42/0, 43/0, 42/1, 43/1 | 27 s |
| Confirmed freshness | 43/3, 42/3, 42/0, 43/0 | 20 s |
| Sensor alarms and survey bulk | 43/3, 43/0, 43/1, 42/0 | 20 s |

The latest sensor reading leaves seven seconds earlier. Under class
priority, the fourth submission still carries survey data. These are
buoy transmission times. They do not measure end-to-end delay.

## What happens at timing boundaries?

| Case | Initial sends | Retries | Matched replies | Ignored replies | Unique at shore | Duplicates |
|---|---:|---:|---:|---:|---:|---:|
| FIFO | 8 | 0 | 8 | 0 | 8 | 0 |
| Freshness | 8 | 0 | 8 | 0 | 8 | 0 |
| Classes | 8 | 0 | 8 | 0 | 8 | 0 |
| Missing | 8 | 8 | 0 | 0 | 8 | 8 |
| Closed | 1 | 0 | 0 | 0 | 1 | 0 |
| Lifetime | 5 | 4 | 0 | 0 | 5 | 4 |
| Late | 8 | 0 | 8 | 0 | 8 | 0 |
| Stale | 8 | 0 | 0 | 8 | 8 | 0 |
| Duplicate | 8 | 8 | 8 | 8 | 8 | 8 |
| Expiry | 0 | 0 | 0 | 0 | 0 | 0 |

The first reply reached the buoy after 13.14 µs. A 1 ns timeout in
`FeedbackLate` makes the retry eligible, but the one-second service
interval delays it. The original reply cancels that retry. With a 10 µs
timeout and 10 µs spacing, the next record can already be outstanding
when the previous reply arrives.

```mermaid
sequenceDiagram
    participant B as 📦 Buoy
    participant S as 🏠 Shore
    B->>S: First record at 0 µs
    B->>S: Second record at 10 µs
    S-->>B: First reply at 13.14 µs
    Note over B: Wrong identity, keep waiting for second
    B->>S: Third record at 20 µs
```

*Figure 2. Times are offsets from 20 s in FeedbackStale. The retry
budget is zero. FeedbackDuplicate instead permits one retry.*

The closed contact leaves seven records queued at the simulation limit.
The lifetime case loses two waiting records to expiry and suppresses one
initial attempt with insufficient time. Its other suppressed attempt is
a retry. The `lifetimeLimited` counter includes cases where no later
contact exists. `submitted` counts first attempts and `retries` counts
additional transmissions. Both consume a service slot.

## Reproduce the comparison

From the repository root with both environments active, use a fresh
output directory for each mode.

```sh
for mode in release debug; do
    python3 tests/maritime/campaign.py "/tmp/shore-$mode" --mode "$mode" \
        --pattern 'maritimegateway/feedback.ini:Feedback' --jobs 3 &&
    python3 showcases/maritimegateway/check_feedback.py "/tmp/shore-$mode"
done
```

The checker matches UDP arrivals to application counters and checks
selection order, pacing, expiry and the timing of the stale reply.
Negative release checks rejected a negative retry budget, disabled
expiry, a fairness interval of one and duplicate class assignments.
Limiting history to one source raised an error on the second distinct
confirmation. These are deterministic checks on synthetic Ethernet
and acoustic links. They do not establish the performance of other
bearers or transport protocols.
