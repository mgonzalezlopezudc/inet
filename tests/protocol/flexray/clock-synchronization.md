# FlexRay running clock synchronization

C4 gives epoch-aligned controllers a running TT-D clock correction. On the parent, the configured oscillators separate by approximately 1 µs per 5 ms cycle at a relative frequency difference of 200 ppm. The receiver now timestamps the second bit of the first BSS, removes the decoding and modeled path delays, and compares the resulting reference with its local action point. [PS10 §§3.2.6 and 8.5–8.7](../../../../inet-standards/flexray-protocol-3.0.1.pdf#page=209)

```mermaid
sequenceDiagram
    participant Even as Even cycle
    participant Odd as Odd cycle
    participant Next as Next even cycle
    Even->>Odd: Retain qualified deviations by ID and channel
    Note over Odd: Use current deviations for offset and same-channel pairs for rate
    Odd->>Odd: Distribute offset over the correction interval
    Odd->>Next: Apply the new rate at the next cycle start
```

| Fixture | Observation |
| --- | --- |
| [Three oscillators](FlexRaySyncCorrection.test) | Two coldstart senders and one integrator use −100, +100 and 0 ppm clocks on passive A/B trunks. The faster sender has a shorter encoded frame. The maximum measured phase spread across cycles 16–31 was 0.227008 µs. The limit was 3 µs. |
| [Cross-channel status](FlexRaySyncCrossChannelContentError.test) | A wrong-cycle B copy suppresses the A sync measurement while the A payload reaches the host. A later A copy with B silent qualifies. |
| [Same-channel rate pairs](FlexRaySyncRatePairing.test) | Alternating channel loss gives a missing rate term. Two later same-channel pairs accumulate +4 and +8 microticks with damping. A subsequent missing term retains +8. |
| [Clock loss](FlexRaySyncLoss.test) | Without a peer sync source, a sync sender becomes passive after the first missing double cycle. It still receives ordinary traffic. It halts after the second missing double cycle. |
| [Offset boundary](FlexRaySyncOffsetBoundary.test) | A +40-microtick correction places macrotick 4995 at 4995.5 µs after the odd-cycle start and extends the cycle to 5001 µs. |
| [Correction limits](FlexRaySyncBounds.test) | A +154-microtick even-cycle deviation halts a receiver when configured to halt. A second receiver clips the odd-cycle offset to +153 and stays passive after receiving an in-bounds measurement. |
| [Clock arithmetic](../../unit/FlexRayClockCorrection_1.test) | Independent checks cover midpoint trimming, signed rounding, same-channel pairs, configured bounds and microtick distribution. |

Five debug protocol cases passed with seed 0 under `-w '^tests/protocol/flexray$' -f 'FlexRaySync.*\.test$'`. The debug unit test passed under `-f 'FlexRay(ClockCorrection|FrameCodec)_1\.test$'`.

The unit test injects measurements directly. In the active-even to passive-odd transition it records the model's treatment of a measurement with the local identifier. It cannot determine whether such a frame would pass qualification on a live channel. The three-microtick offset bound in the passive recovery fixtures is a synthetic stress setting.

The bounds fixture checks the odd result after the even excursion and observes whether the node remains passive. Cross-channel content errors are checked alongside the corresponding correction outcome.
