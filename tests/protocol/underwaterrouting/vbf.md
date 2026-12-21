# Fixed-pipe vector-based forwarding

U8-C3 adds `UnderwaterVbf` to the acoustic UDP broadcast overlay. Configure
a shared local Cartesian origin, one position estimate per participant and
a fixed target at the source. Sink delivery requires the configured local
position to match the encoded target. The 62-byte v1 overlay header carries
the source, target and latest forwarder coordinates. Each relay changes the
latest forwarder, decrements the hop budget and broadcasts on the configured
acoustic interface. Flooding and DBR retain their 30-byte headers.

The hold and duplicate threshold follow the fixed-pipe equations. Position
estimates and boundaries use the millimetre grid. The candidate must be
within the closed pipe and range, and project forward from the last sender
toward the target. During the hold, each additional IPv4 source address
contributes at most one score. Submit only when the minimum score is strictly
below the reduced threshold. The pending copy's timer and budget stay fixed.
The history capacity bounds the number of sender identities retained per
pending record. One more distinct sender suppresses the record at its
original deadline. Suppression enters the bounded decision history until
normal expiry or eviction.
[Source equations](../../../doc/project/evidence/model/acoustic/vector-forwarding-qualification.md)

```mermaid
sequenceDiagram
    participant S as Source at 0 m
    participant A as Relay at 45 m
    participant B as Relay at 40 m
    participant T as Sink at 90 m
    S->>A: Complete first frame at 1.080 s
    S->>B: Complete first frame at 1.076667 s
    A->>B: Relay at 1.241447 s, received at 1.294781 s
    A->>T: Forward the target's record
    Note over B: Reevaluate at 1.306940 s and suppress
```

In the 50 ms frame control, the second relay's score stays 0.2 while its
threshold drops from 0.3 to 0.15. The sink delivers one record. At 100 ms
of frame airtime the second relay submits at 1.356940 s because the first
relay's repeat has yet to finish arriving. With the earlier relay disabled,
a local estimate at −10 m transverse displacement relays, and moving the
estimate one millimetre outside the pipe suppresses forwarding. Further
cases check equality at the score threshold, the 50 m last-hop limit, one
millimetre beyond it, and refusal of a degenerate source configuration.
The fixture uses seed zero and 1 ns ticks. Its wire assertions cover signed
coordinates and the relay budget.

Cases 8 and 9 isolate the sender history limit at relay B. Both use the
50 ms frame and a threshold of 0.6. B hears the source and then A. Its
minimum score of 0.2 is below the reduced threshold of 0.3. With space
for one sender, the second distinct sender overflows the history and B
cancels. With space for two, B submits at tick 1306940131. Both cases
record one duplicate at B and one delivery at the sink.

The [history unit test](../../unit/VbfForwarderHistory_1.test) also checks
that a repeat from a known peer cannot improve the score or exhaust
capacity. A score equal to the threshold suppresses forwarding. A score
of zero qualifies for any positive threshold, even if halving it rounds
to zero.

Run `Vbf.test` with the same native protocol runner as `Dbr.test`,
`DbrAdmission.test`, `Flooding.test` and `FloodingQueue.test`. The two frame
durations come from 130 B at 26 kbps with 10 ms and 60 ms preambles.

The [fixture](Vbf.test) expects nine successful runs and one configuration
error in case 7, where source and target coincide.

## Runtime position adapter lifecycle

[RuntimeVbfEstimate.test](RuntimeVbfEstimate.test) exercises both live VBF
and HH-VBF routing with a bound range producer. Cases 7 and 8 crash or stop
the VBF position adapter at 1.1 s, during the first relay hold. A new valid
position at 1.4 s changes the transverse coordinate from 9 to 10 m while
the adapter is unsubscribed. A second offer arrives during the interruption.
Startup at 1.8 s restores the subscription and queries the current fix. Only
the third offer, sequence 2 at 2 s, crosses the relay with wire coordinates
(40000, 10000, 0) mm. The probe checks the two estimator revisions and their
exclusive expiry timestamps. Case 9 produces a valid estimate beyond 100 km
from the frame origin, outside the adapter's conversion bound. No forwarding
or static-coordinate fallback occurs. The two conversion unit tests cover
numeric boundaries separately. Module deletion is outside these lifecycle
fixtures.
