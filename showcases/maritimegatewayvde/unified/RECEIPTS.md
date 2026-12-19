# How long should the gateway wait for shore?

**A UDP observation reached shore in 7.01 µs. The gateway learned about
it at 13.06 µs.** A 10 µs budget marks the same delivery timely with ideal
feedback and late with transmitted feedback. A timeout measures lack of
confirmation and can occur even when the observation arrived.

## Four forward paths, one return link

```mermaid
flowchart LR
    G["📦 Gateway<br/>paced queue"] -->|UDP| S["🏠 Shore UDP sink"]
    G -->|Terrestrial VDE| T["Coastal bridge"]
    G -->|Satellite VDE| A["🛰️ Ground bridge"]
    A --> S
    T --> S
    G -->|BPv7 contact| B["Shore bundle sink"]
    B --> R["✉️ Local receipt sender"]
    S --> R
    R -->|21-byte UDP receipt over Ethernet| G
```

*Figure 1. Both sinks and the receipt sender share one host. The last
arrow crosses the simulated network. All four forward services use the
same Ethernet return link in this experiment.*

Configure `MarineReceiptSender` with local sink module paths, an IPv4
socket and the destination gateway's output address and port. At the
gateway, set `feedbackPort` to the sender's UDP port. The expected peer
address is the gateway's configured `destAddress`. A closed return window
suppresses a receipt immediately. There is no return queue. Leave
`feedbackSinks` empty when using transmitted feedback. Existing ideal
subscriptions and fixed priors remain available.

The sink signals valid first arrivals and byte-identical duplicates.
The gateway checks the source address, UDP port, message type, source ID,
sequence and generation timestamp. A matching receipt updates the bearer
that handed off the record. The original observation lifetime bounds
history. Multiple indistinguishable handoffs cannot be credited to a
specific bearer. The receipt carries no payload or authentication.

## What changes in the gateway?

The [comparison](receipts.ini) uses a 123 s simulation, seed zero, and
weight 0.75 for the latest confirmation outcome. The learned delay
includes the return path. Each timely observation contributes its elapsed
time to the delay estimate. Each timeout contributes a failed probability
sample. The optional waiting-energy estimate uses 2 W in these cases.

| Case | Shore deliveries | UDP receipts sent | Timely | Ignored packets | Timeouts |
|---|---:|---:|---:|---:|---:|
| Four paths in sequence | 4 | 4 | 4 | 0 | 0 |
| One-second budget | 5 | 5 | 4 | 1 | 1 |
| Thirty-second budget | 5 | 5 | 5 | 0 | 0 |
| Return link closed | 4 | 0 | 0 | 0 | 4 |
| Wrong sender port | 4 | 4 | 0 | 4 | 4 |
| Return link closes at 70 s | 4 | 2 | 2 | 0 | 2 |
| UDP with one-second budget | 1 | 1 | 1 | 0 | 0 |
| UDP with 10 µs budget | 1 | 1 | 0 | 1 | 1 |
| UDP with 13.06 µs budget | 1 | 1 | 0 | 1 | 1 |
| UDP with one extra picosecond | 1 | 1 | 1 | 0 | 0 |
| Ideal signal with 10 µs budget | 1 | — | 1 | — | 0 |

The first bundle waits for the scheduled contact at 82 s. With a one-second
budget the gateway lowers the bundle success estimate from 1 to 0.25
and sends the next four records by UDP. With thirty seconds it continues
using bundles for all five. Both policies deliver all five observations.

```mermaid
sequenceDiagram
    participant G as 📦 Gateway
    participant S as 🏠 Shore
    G->>S: UDP observation
    Note over S: 7.01 µs · valid record
    Note over G: 10 µs · confirmation timeout
    S-->>G: 13.06 µs · late receipt ignored
```

*Figure 2. Times are offsets from the UDP handoff. The return link
adds 6.05 µs under this configuration.*

## Verification

Run from the repository root in an active INET environment with fresh
output directories.

```sh
for mode in release debug; do
    python3 tests/maritime/campaign.py "/tmp/receipts-$mode" --mode "$mode" \
        --pattern 'maritimegatewayvde/unified/receipts.ini:' --jobs 3 &&
    python3 showcases/maritimegatewayvde/unified/check_receipts.py "/tmp/receipts-$mode"
done
```

All eleven cases passed in both modes. The checker compares handoff
bytes with independent UDP and BPv7 sink captures, checks bearer ordering
and reconstructs delay estimates from the recorded times. Separate
release checks rejected simultaneous ideal and UDP feedback, port 65536,
a nonlocal sink path and a zero sender port.
