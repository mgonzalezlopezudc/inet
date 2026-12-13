# Binary tone-round ambiguity policy

The [UDP fixture](TLohi.test) observes the production MAC outcome,
backoff and data departure. Three matched seed-zero controls expose
the first contender to one of these sources from 120 m away.

| Case | Offered tone bursts | Local result at the first phase boundary |
|---|---|---|
| 4 | Two 5 ms, 1 µW tones starting together | Busy |
| 5 | Two 5 ms, 1 µW tones starting 5 ms apart | Busy |
| 6 | One 5 ms, 2 µW tone | Busy |

The tones start at 2 s and take 80 ms to reach the contender. The
second tone in case 5 starts at 2.005 s and reaches the contender
as the first tone ends. The production tone port supplies one busy
outcome at 2.105 s. Each control skips four slots with the same seeded
backoff draw. The MAC submits the pending UDP frame after a quiet
round at 12.105 s. The sink counts one delivery.

```mermaid
sequenceDiagram
    participant T as Controlled tone ports
    participant O as Contender tone observer
    participant M as Contender MAC
    participant S as UDP sink
    M->>O: Start round at 2 s
    T->>O: In-band tone energy at 2.080 s
    Note over O: Coincident, adjacent, or stronger single input
    O->>M: Busy at 2.105 s
    Note over M: Draw once and skip four slots
    M->>O: Start round at 12 s
    O->>M: Quiet at 12.105 s
    M->>S: Send pending frame
```

The [production tone-port fixture](../../module/AcousticTonePort_1.test)
also masks the first arrival with a real local data transmission.
With that arrival alone, the missing samples yield incomplete. When
a second tone becomes observable after the local transmission ends,
the same window yields busy. The MAC uses the same defer branch for
busy and incomplete.

```mermaid
sequenceDiagram
    participant D as Local data radio
    participant T as Peer tone ports
    participant O as Production tone observer
    D->>O: TX masks samples from 1.005 through 1.014 s
    T->>O: First tone arrives at 1.010 s while masked
    alt Masked arrival only
        Note over O: No available busy sample
        O-->>O: Incomplete at 1.105 s
    else Additional visible tone
        T->>O: Second tone arrives at 1.016 s
        O-->>O: Busy at 1.105 s
    end
```

The detector reads only local energy and sample availability. The
number of offered tones is controlled by the fixture and is never
passed to the detector or MAC. These are native tests of the existing
binary policy, using the unchanged implementation at `54548f1ffd`.
All seven UDP cases, eight production tone-port cases and nine
aggregate-observation cases passed in debug and release. A headless
Firefox render confirmed both diagrams.
