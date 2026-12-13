# Allocated SAT fallback for marine observations

`MarineSatMultiBearerGateway` adds a third service to the existing one-FIFO
UDP/TER selector. Configure the inherited UDP and TER sockets as before, and
connect the new SAT socket gates to a dedicated local vessel SAT service.
Set `satDestinationId`, sorted half-open `satAvailability` intervals, and a
positive `maxRecordAge`. The two terrestrial services keep their existing
relative priority, including the `preferVde` option.

```mermaid
flowchart LR
    I[IPv4 UDP ingress] --> Q[Observation FIFO and pacing timer]
    Q -->|Wired UDP| R[Deadline-aware shore sink]
    Q -->|Acknowledged TER| T[Base station and UDP bridge]
    Q -->|Allocated SAT fallback| S[Satellite and ground UDP bridge]
    T --> R
    S --> R
```

SAT uses the original observation deadline and accepts one outstanding
request. Its serialized record limit defaults to 217 B, the bound
enforced by the existing allocated SAT data service. The selector holds
up to 16 live SAT submission identities by default. It counts a replay
against that history as a local drop regardless of the next eligible
bearer. If the history is full, SAT waits for the earliest identity to
expire, while any eligible terrestrial option can still take the head.
Completion, including expiry or interruption, leaves the record's
identity in history until its original deadline. Graceful restart
preserves this history and requires a confirmed close. Terminal SAT
results and final shore deliveries have independent counters.

The [native fixture](MarineSatMultiBearerGateway.test) connects real UDP,
TER and SAT services. Each observation record occupies 34 B. The first
record is generated at 63 s and the nominal SAT window opens at 64 s.
Seed zero and 1 ps ticks were used throughout.

| Case | Expected and observed result |
|---|---|
| SAT fallback | One successful SAT request and one shore delivery |
| All open, prefer UDP | One UDP submission and one shore delivery |
| All open, prefer TER | One acknowledged TER request and one shore delivery |
| SAT expiry before satellite receipt | One SAT attempt, zero resubmissions or shore deliveries |
| SAT expires in the ground path, with replay | One SAT attempt, one suppressed replay after UDP reopens, one expired shore arrival |
| New record while SAT is busy | One timely UDP delivery and one eventual SAT delivery |
| Graceful selector app restart | One SAT interruption, one suppressed replay and one delivery of a new record by UDP |
| SAT limit one byte below the record length | Queue expiry without submission |
| SAT window closes before ingress | Queue expiry without submission |
| SAT window closes at the next paced service tick | UDP delivers the first record. The second expires in the queue with no SAT attempt. |
| SAT window closes one tick after the next paced service tick | UDP delivers the first record. The second submits to SAT at 65 s and reaches shore. |

The last two cases admit two distinct records before 64 s. The open UDP
window takes the first at 64 s and pacing makes the second eligible at
65 s. The UDP window has then closed, and the TER window opens after
the second record's deadline. End the SAT interval at 65 s, then repeat
with its end at 65.000000000001 s. The observer checks exact submission
times. Gateway and shore scalars account for both accepted records
through queue expiry or actual shore delivery.

All eleven cases passed in native debug and release under `opp_test`.
The fixture uses the existing allocated uplink and a fixed 2 s ground
delay. Coverage prediction and simultaneous independent app and vessel
shutdown are outside this fixture.
