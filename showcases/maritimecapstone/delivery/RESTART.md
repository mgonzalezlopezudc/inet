# Recovering BPv7 observations after an outage

**The ground relay recovered all six observations after either shutdown
or crash.** The same shutdown with volatile storage discarded all six.
Both cases use the same acoustic, optical and satellite workload. Only the
bundle protocol agent stops. The radio, UDP convergence layer and contact
clock keep running.

## What survives?

Enable `persistentStore` on a [BundleProtocolAgent](../../../src/inet/applications/dtn/BundleProtocolAgent.ned)
to model nonvolatile storage during a simulation. The default is false.
The module must survive the lifecycle operation. Its retained C++ objects
model stored state within one run. This does not save a file for a new
process or a recreated module by itself. A separate [queue transfer](#moving-a-queue-between-processes)
supports unsent observations. Storage read and write delay, wear and
power consumption are outside the model.

```mermaid
flowchart LR
    A["📦 Admit bundle"] --> B["Store bytes, identity<br/>and original deadline"]
    B --> C["⏸ Agent offline<br/>No forwarding"]
    C --> D{"Still live<br/>at restart?"}
    D -->|Yes| E["📡 Resume at next<br/>eligible contact"]
    D -->|No| F["Reclaim bytes<br/>and count expiry"]
    E --> G["🏠 Shore delivery"]
```

*Figure 1. A local residence limit can free the bytes while retaining an
identity for duplicate suppression until the original lifetime ends.*

The agent retains forwarding metadata, admission times, pending local
delivery, fragment reassembly and duplicate history. Service registrations
remain volatile. A local consumer must register again. A surviving UDP
convergence layer retains its per-contact submission markers, so the same
opening cannot transmit an already submitted bundle twice. Restarting
the convergence layer itself has separate lifecycle semantics.

The agent cancels its expiry event while offline. Before it advertises
records at restart, it removes expired entries without generating deletion
reports for the outage. It also accounts for expired entries if the run
ends while offline. Spray-and-Wait credits remain volatile and cannot be
combined with this storage option.

## Timing and delivery

The [restart configurations](restart.ini) use the observatory at seed zero
for 240 seconds. The six records enter the ground agent between 66.192 s
and 96.421 s. The nominal shore contact is open from 110 s up to 160 s,
with one second between submissions.

```mermaid
sequenceDiagram
    participant R as 📦 Ground agent
    participant U as 📡 UDP convergence layer
    participant S as 🏠 Shore
    Note over R: Six bundles by 100 s
    Note over R: Shutdown at 100 s
    Note over U: Contact opens at 110 s
    Note over R: Restart at 120 s
    R->>U: Six live records
    U->>S: First submission at 120 s
    U->>S: Last submission at 125 s
```

*Figure 2. First shore reception occurs at 120.00101216 s, ten seconds
later than the uninterrupted control.*

| Ground agent case | Recovered live records | Expired offline | UDP submissions | Unique at shore |
|---|---:|---:|---:|---:|
| Uninterrupted | — | — | 6 | 6 |
| Volatile shutdown | — | — | 0 | 0 |
| Persistent shutdown | 6 | 0 | 6 | 6 |
| Persistent crash | 6 | 0 | 6 | 6 |
| 40 s residence limit | 1 | 5 | 1 | 1 |
| First contact missed | 6 | 0 | 6 | 6 |
| Restart during contact | 6 | 0 | 6 | 6 |
| Five delivery reports before outage | 1 | 0 | 6 | 6 |
| Offline at finish | 0 | 6 | 0 | 0 |
| Two restarts | 12 | 0 | 6 | 6 |

Recovery counts are cumulative across restarts. Two restarts recover
the same six stored copies twice, while the UDP layer submits only six.
In the report case, five retired data identities and five processed
report identities survive alongside one live record.

## Where are duplicates removed?

Two contacts offer eleven data submissions. Five precede the shore
restart and six follow it. The shore service deregisters before shutdown
and registers again after restart.

| Shore storage | Replays suppressed by BPv7 | Application arrivals | Application duplicates | Unique |
|---|---:|---:|---:|---:|
| Volatile | 0 | 11 | 5 | 6 |
| Persistent | 5 | 6 | 0 | 6 |

In a separate case all six bundles arrive while the local service is
inactive. The shore agent crashes at 118 s and restarts at 120 s. All
six deliveries wait until service registration at 125 s.

## What happens at the deadline?

The last record enters storage at 96.420669191 s. The DTN clock counts
whole milliseconds. A 40 s local residence cap therefore ends at
136.420 s. At 136.419 s the agent recovers the record and submits it.
It reaches shore at 136.42001216 s. This local cap controls residence
at the relay and does not shorten the lifetime carried on the wire.
At 136.420 s the restart removes that record before forwarding.

## Reproduce the checks

Run from the repository root with the INET and OMNeT++ environments
active. Each invocation needs a fresh result directory.

```sh
for mode in release debug; do
    python3 tests/maritime/campaign.py "/tmp/recovery-$mode" --mode "$mode" \
        --pattern 'maritimecapstone/delivery/restart.ini:Store' --jobs 3 &&
    python3 showcases/maritimecapstone/delivery/check_restart.py "/tmp/recovery-$mode"
done
```

All 15 cases passed in release and debug. The checker compares the six
input records across runs, then verifies payload bytes, multiplicity,
exact arrival times and the recovery counters. A separate release run
rejected persistent storage with two Spray-and-Wait credits at startup.
The restart matrix exercises whole bundles over UDP. It does not test
fragment recovery, simultaneous failure of the convergence layer or
resumption of TCP sessions.

Five existing protocol tests also passed in both modes. They cover
`BundleContacts`, `BundleScheduledRetention`, `BundleDeliveryReport`,
`BundleSprayWait` and `BundleTcpResidenceExpiry`. These regression checks
exercise the default behavior. The [coded collection comparison](../../dtncollection/ERASURE.md)
combines relay recovery with a contact that can carry only two bundles.

## Moving a queue between processes

The fresh process delivered the same six observations at the same times
as the original run. With a 40 s residence limit, five had already expired
when the second process resumed service. Only the sixth reached shore.

```mermaid
flowchart LR
    A["📡 Process A<br/>6 observations"] --> B["⏸ Stop at 100 s<br/>before contact"]
    B --> F["💾 Queue file<br/>BPv7 bytes and admission times"]
    B --> C["Restart A at 120 s<br/>reference deliveries"]
    F --> D["📦 Process B<br/>empty relay restarts at 120 s"]
    D --> E["Apply original deadlines<br/>forward remaining records"]
    E --> G["🔎 Compare bytes,<br/>order and arrival times"]
    C --> G
```

*Figure 2. Two independent executions of the same simulation timeline.*
Process B listens on an unused ingress port, blocking both the coastal
and satellite feeds. The checker rejects any new bundle admission from
the gateway capture. This matters because disabling the coastal path
alone still allowed one satellite observation to reach the producer.

| Residence cap | File size | Live at 120 s | Retired identities | Arrival times at shore |
|---|---:|---:|---:|---|
| Off | 733 bytes | 6 | 0 | 120.00101216 to 125.00101216 s, 1 s apart |
| 40 s | 737 bytes | 1 | 5 | 120.00101216 s |

Set `persistentStore = true` in both runs. Set `exportQueueFile` on
the writer and `importQueueFile` on the reader. Use a distinct writable
path per writer. The first stop or simulated crash writes a temporary
file and renames it after closing. The first restart of the reader must
be in a later DTN millisecond. Both processes must use the same source
endpoint, epoch, clock resolution and residence cap. A staged store
checks the complete file against capacity and bundle validity before
the relay makes it available for forwarding.

The format covers an origin queue of whole bundles before its first
UDP submission. It excludes TCP sessions, protected traffic, local
services, status reports, fragments and previously retired identities.
It preserves simulation timestamps. Wall time between executions does
not age the observations. The file is a simulation artifact and does
not recover a host process killed before the simulated stop.

Run the comparison from the repository root with fresh output directories.

```sh
for mode in release debug; do
    python3 showcases/maritimecapstone/delivery/check_transfer.py "/tmp/transfer-$mode" --mode "$mode"
done
```

All eight simulations passed their checks in each build. The four
negative cases exercise an incompatible residence cap, a nonempty
reader, a writer that has already submitted bundles and a truncated file.
