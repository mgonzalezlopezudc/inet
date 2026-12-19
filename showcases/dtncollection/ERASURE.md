# Recovering an observation when one bundle misses the contact

[Concurrent observations](BATCH.md) compares interleaving and priority
ordering when several records compete for the same contact.

**The receiver reconstructed the 17-byte observation from every pair of
symbols.** The third symbol increased peak serialized storage at the
relay from 142 to 213 bytes. The extra 71 bytes buy tolerance of one
missing bundle. They do not help if only one bundle gets through.

The [collection example](erasure.ini) sends three independent BPv7
bundles over wired PPP links. This is an application coding experiment.
It uses the existing BPv7 encoding, UDP convergence layer and contact
scheduler unchanged. A symbol is an application data unit, separate from
BPv7 fragmentation.

## How recovery works

```mermaid
flowchart LR
    O["🌡️ temperature=16.5C<br/>17 bytes"] --> A["Left · 9 bytes"]
    O --> B["Right · 8 bytes<br/>plus zero padding"]
    A --> P["Parity · left XOR right"]
    B --> P
    A --> R["📦 Relay<br/>Three stored bundles"]
    P --> R
    B --> R
    R -->|Parity at 25 s| D["🏠 Receiver"]
    R -->|Left at 26 s| D
    R -.-> X["Contact closes at 27 s<br/>Right stays behind"]
    D --> V["Recover right by XOR<br/>Remove padding and verify"]
```

*Figure 1. In ErasureNoRight the relay receives parity first, then the
left half, then the right. One-second pacing allows two submissions in
the half-open interval from 25 to 27 s.*

The [codec](../../src/inet/applications/dtn/BundleErasureCode.h) prefixes
each symbol with a version byte, an index byte and a two-byte original
length in network byte order. The receiver uses the length to remove
padding. It decodes once at the second distinct symbol. An identical
repeat cannot substitute for a missing symbol. A third distinct symbol
checks parity without delivering the record again.

The endpoint handles **one record from one configured source**. Its
`codedPayload` supplies producer input and an independent expected value
for the receiver's byte comparison after decoding. The decoder only
receives symbol bytes. Empty configuration keeps the original one-byte
example. The 16-bit length bounds the codec. The selected path MTU and
bundle limits can impose a smaller bound. This code tolerates erasures
and cannot generally correct corrupted symbols.

## Measured trade-offs

| Case | Sensor sends | Relay sends | Reconstructed bytes | Peak relay bytes |
|---|---:|---:|---:|---:|
| Two halves without parity | 2 | 2 | 17 | 142 |
| Both halves and parity | 3 | 3 | 17 | 213 |
| Parity misses contact | 3 | 2 | 17 | 213 |
| Left misses contact | 3 | 2 | 17 | 213 |
| Right misses contact | 3 | 2 | 17 | 213 |
| Left alone | 3 | 1 | 0 | 213 |
| Parity alone | 3 | 1 | 0 | 213 |
| Even-length record, missing left | 3 | 2 | 8 | 198 |
| Lifetime ends before relay contact | 3 | 0 | 0 | 213 |
| Crash with volatile store | 3 | 0 | 0 | 213 |
| Crash with persistent store | 3 | 2 | 17 | 213 |

The sensor uses the 5–10 s contact. The relay's second contact opens at
25 s. For the three single-loss cases, the producer rotates symbol order
while timing, traffic volume and contact duration stay fixed. All three
reconstructions complete at 26.001848 s. The fully forwarded run also
completes at that time. The parity symbol arriving later adds no second
delivery. The shorter eight-byte example completes at 26.001808 s.

Peak storage counts serialized bundles in the relay agent. It excludes
transport and PPP headers, application buffers and object overhead.
The two-half control measures the extra cost of parity relative to
splitting. It does not compare against an unsplit 17-byte transfer.

## Combining recovery with a relay crash

The paired crash cases stop the relay agent at 11 s and restart it at
25 s, exactly when forwarding becomes possible. The volatile agent loses
three bundles. The [persistent agent](../maritimecapstone/delivery/RESTART.md)
restores all three but only parity and the left half fit the contact.
The decoder still reconstructs the original 17 bytes.

## Reproduce the comparison

From the repository root with the INET and OMNeT++ environments active,
choose a new output directory for each mode.

```sh
for mode in release debug; do
    python3 tests/maritime/campaign.py "/tmp/erasure-$mode" --mode "$mode" \
        --pattern 'dtncollection/(erasure.ini:Erasure|omnetpp.ini:(Delivered|Expired|CollectionStatic)$)' --jobs 3 &&
    python3 showcases/dtncollection/check_erasure.py "/tmp/erasure-$mode"
done
```

The checker verifies the admitted and received symbol sets, the pair
that enabled recovery, delivery time, forwarding counts and three legacy
controls. The [unit test](../../tests/unit/BundleErasureCode_1.test)
covers all ordered pairs at eight payload lengths, including 65,535
bytes, and malformed, duplicate and conflicting inputs.

All eleven erasure cases and three legacy controls passed in release
and debug. The codec, bundle store and bundle encoding unit tests also
passed in both modes. Separate negative release runs rejected the
repeated index in `020` at startup and a deliberately incorrect receiver
expectation at 26.001848 s.
