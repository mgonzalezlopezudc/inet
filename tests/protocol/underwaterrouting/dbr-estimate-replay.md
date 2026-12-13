# Time-varying local depth for a DBR relay

The [native fixture](DbrEstimateReplay.test) uses a raw UDP source, the
production DBR relay and a DBR sink on an acoustic medium. The source
offers independently constructed DBR records. The observer separately
matches relay UDP submissions, acoustic radio departures, and unique
sink deliveries. The source and sink are each 30 m from the relay and
60 m apart. Receiver sensitivity isolates the two 30 m links.

## Pending depth and replacement

The following sequence checks the duplicate arriving at the replacement
tick. In the control without the duplicate, the relay submits A at
1.8 s. A separate case admits fresh record B at 1.1 s and offers both
B at 1.7 s with 60000 mm and A at 1.8 s with 90000 mm.

```mermaid
sequenceDiagram
    participant S as Raw UDP source
    participant R as DBR relay
    participant D as DBR sink
    S->>R: A from 120 m, budget 1, delivered at 1 s
    Note over R: Pin 90 m, due at 1.8 s
    Note over R: 60 m estimate starts at 1.1 s
    S->>R: Duplicate A from 150 m, budget 3, at 1.1 s
    Note over R: Pinned 90 m gives advancement to 1.7 s
    R->>D: A from 90 m, budget 0
    Note over D: Unique delivery at 1.77 s
```

Changing the duplicate to 75 m and budget zero cancels A. The current
60 m estimate would give positive progress, while the pinned 90 m
estimate gives the nonpositive progress that triggers cancellation.

## Exclusive validity and withdrawal

```mermaid
sequenceDiagram
    participant S as Raw UDP source
    participant R as DBR relay
    participant D as DBR sink
    S->>R: A at 1 s, with duplicate at 1.1 s
    Note over R: Pinned estimate, submission due at 1.7 s
    alt Valid only before 1.7 s, or a withdrawal at 1.7 s
        Note over R: Discard pending A before submission
    else Valid until 1.700000001 s
        R->>D: A at 1.7 s with 90000 mm and budget 0
    end
```

After withdrawal the fixture offers another identity at 1.9 s. The
relay refuses the new admission because no estimate is available.

## Lifecycle and trace validation

```mermaid
sequenceDiagram
    participant S as Raw UDP source
    participant R as DBR relay
    participant D as DBR sink
    S->>R: A at 1 s
    Note over R: Stop or crash at 1.05 s discards A
    Note over R: Restart at 1.2 s, use the row from 1.1 s
    S->>R: Fresh identity B at 1.3 s
    R->>D: B at 1.9 s with 60000 mm and budget 0
```

Invalid cases each refuse activation with an initial frame mismatch,
depth beyond the unsigned 32-bit wire range, equal update ticks, or an
exclusive validity boundary equal to its update tick. The existing
[static cases](dbr.md) are the controls for disabled trace replay.

## Native results

The seven underwater protocol fixtures passed in debug and release.
The replay fixture completed nine valid scenarios and rejected all
four invalid traces before admitting traffic. Each delivery followed
its matched relay submission and radio start by 70 ms. The two static
DBR fixtures also passed against the pre-change release library. The
replay with the same library failed its first timing and depth oracle.
