# JANUS private wake experiment

The [nine-case fixture](JanusWakeExchange.test) checks whether an independently
received announcement can survive a lost follow-up and whether a whole frame
fits within a decoder wake interval. The pre-existing baseline and repeat
fixtures do not exercise a sleeping decoder. This private profile carries
data in separate 64-bit frames. The [cargo investigation](../../../doc/project/evidence/model/janus/cargo-design.md)
explains why these checks cannot establish ANEP-87 cargo interoperability.

```mermaid
sequenceDiagram
    participant A as Sending JanusApplication
    participant T as FIFO and JanusMac
    participant R as Receiving JanusMac
    participant B as Sink JanusApplication
    A->>T: Three independent baselines at 0 s
    T->>R: Wake marker ends at 3.4 s
    R->>R: Open decoder window on detection
    T->>R: Reservation ends reception at 6.7 s
    R->>B: Announce ID 65535
    T->>R: Follow-up ends at 10 s
    R->>B: Match ID and deliver 4660 before expiry
```

The nodes are 150 m apart. The FIFO feeds the production MAC and JANUS
radios on the acoustic medium. A listener checks the receiving MAC event,
announcement ID, delivered value, event counts and times with runtime
exceptions in both build modes. Each entry below gives the expected
announcement and follow-up counts in a 12 s seed-zero run.

| Case | Stimulus | Announcement | Delivery |
|---|---|---:|---:|
| 0 | Detect the valid marker and stay awake for 7 s | 1 | 1 |
| 1 | Miss the marker | 0 | 0 |
| 2 | Miss the marker, then wake spuriously at 4 s | 1 | 1 |
| 3 | Stop decoding 1 ns before the last frame ends | 1 | 0 |
| 4 | Extend an open decoder window at 5 s | 1 | 1 |
| 5 | Stop decoding exactly at the last frame end | 1 | 1 |
| 6 | A second wake touches the first window at 9.4 s during reception | 1 | 1 |
| 7 | Send no follow-up | 1 | 0 |
| 8 | Send an ordinary type-63 frame without an announcement to an always-on sink | 0 | 0 |

Case 6 failed when touching windows reset the start of the awake interval
and thereby rejected a frame already in progress. Preserving the original
start until the next wake occurs strictly after the previous end fixes it.
The [showcase checker](../../../showcases/janus/check-wake.py) separately
verifies the modeled receiver energy, including the union of overlapping windows.

## Receiver power interruption

[JanusInterruptedWake.test](JanusInterruptedWake.test) switches off the
receiver radio at 3, 6 or 9 s. These times interrupt the marker, announcement
or cargo respectively. Only stages completed before the interruption may
reach the sink. None of the three runs may deliver the first cargo.

At 11 s the probe restores receive mode and checks the first exchange
separately. A second sender starts at 15 s. The sink must detect the marker
at 18.4 s, announce 22 at 21.7 s and deliver cargo 222 exactly once at 25 s.
The application and MAC remain active throughout.

## Verification

The native OMNeT++ test runner passed all nine original runs in debug and release
with signal validation enabled. The six other JANUS fixtures also passed in
both builds. The checks use a synthetic 150 m geometry, two deterministic
detector probabilities (0 and 1), and an injected false alarm. They give no
estimate of a physical detector's performance.
