# Hop-by-hop vector-based forwarding

The `UnderwaterHhVbf` application uses the existing IPv4 limited-broadcast
overlay, but calculates the pipe from the previous forwarder to the
target at every hop. It uses the projection-based score and duplicate
suppression from the selected HH-VBF profile. [Nicolaou et al., §III-A](https://www.cs.ucy.ac.cy/~nicolasn/pubs/Confs/PDF/A-VBF_UWSN%28OCEANS07%29.pdf#page=3)

For in-range candidates, the score is `(R - projection) / R` and the
holding time is the configured factor times the square root of that
score plus the remaining propagation allowance. The candidate must
be inside the finite pipe segment and make positive projected
progress. The millimetre radius and radio-range boundaries are
inclusive. A distinct in-range forwarder's copy suppresses a pending
copy if the receiver's perpendicular distance to that forwarder's
target line is at or below `hhVbfRedundancyRadiusMm`. The trigger can be
heard from ahead of the pending node. A repeat from the initial peer
has no effect. This research profile uses fixed position estimates and
the overlay's bounded hop budget and duplicate history.

The 62 B private header retains source, target, and previous-forwarder
coordinates and uses discriminator 3. Fixed-pipe VBF uses discriminator 2.
Each HH-VBF receiver requires the configured target in the record.

```mermaid
flowchart LR
    S["Source (0, 0)"] --> A["Relay A (40, 8)"]
    A --> B["Relay B (75, 12)"]
    B --> T["Sink (100, 0)"]
```

In the staggered geometry, the 10 m fixed pipe excludes relay B, while
the pipe from A to the target admits it. The 50 m hop limit prevents a
direct source or A delivery to the sink. The `water` payload arrives
once with a zero remaining relay budget after passing through both relays.
In the fixed-pipe control A transmits and the sink receives nothing.

In separate suppression controls a pending relay hears a forwarder
on the x-axis. At 5 m from the new line it suppresses its copy. At
5.001 m it transmits. Both runs deliver one unique record to the sink.
The [native fixture](HhVbf.test) checks the selected wire format,
payload, transmit counts and suppression accounting. All six
underwater-routing fixture files passed in debug and release.
