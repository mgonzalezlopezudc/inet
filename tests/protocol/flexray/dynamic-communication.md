# FlexRay dynamic communication

C3 adds activity-dependent media access on A and B. The parent starts the next cycle after its static segment and has no path for a dynamic buffer to reach the wire. The fixtures use a nominal 5 ms cycle, a controller epoch at 10 µs, and 125 ns passive trunk segments unless specified otherwise. [PS10 §§5.1.4 and 5.3.3–5.3.5](../../../../inet-standards/flexray-protocol-3.0.1.pdf#page=124)

The static segment ends at 2985 µs. Its action-point offset equals the minislot action-point offset, so the first dynamic action point is at 2989 µs. With slot 86 empty, slot 87 starts at 2998 µs. A one-word frame in slot 86 drives the bus through the third minislot's action point at 3007 µs. Including the configured idle minislot, slot 87 transmits at 3025 µs in the same relative schedule. Both cases start the symbol window at 4956 µs and network idle at 4996 µs.

```mermaid
sequenceDiagram
    participant A as Channel A
    participant B as Channel B
    Note over A,B: Static segment ends at 2985 µs
    A->>A: Slot 86 drives from 2989 to 3007 µs
    B->>B: Slot 86 is empty
    B->>B: Slot 87 starts at 2998 µs
    A->>A: Slot 87 starts at 3025 µs
    Note over A,B: Symbol window starts at 4956 µs
```

| Fixture | Observation |
| --- | --- |
| [Dynamic minislots](FlexRayDynamicMinislots.test) | Empty and occupied slot 86 produce slot 87 starts at 2998 and 3025 µs relative to the fixture's first cycle. Symbol and idle boundaries retain their configured positions in both cycles. |
| [Latest transmit](FlexRayDynamicLatestTx.test) | Slot 87 transmits at minislot 5 and waits through a cycle in which the five-word slot-86 frame moves it to minislot 6. |
| [Independent channels](FlexRayDynamicDualChannel.test) | An occupied slot 86 on A leaves B's slot 87 at 2998 µs while A's slot 87 moves to 3025 µs. |
| [Frame validation](FlexRayDynamicFrameValidation.test) | A valid slot-86 control is delivered; null, sync and startup indicators each cause a separately timed content error. Equal-length coding preserves the following action point. |
| [Noise recovery](FlexRayDynamicNoiseRecovery.test) | A two-microsecond pulse crossing the CHIRP boundary increments the slot ID twice and blocks the next transmit slot. Longer activity without DTS uses CHIRP to confirm the preceding idle start. |
| [Frame after noise](FlexRayDynamicFrameAfterNoise.test) | A pulse starts at 2993 µs and a slot 87 frame starts at 2998 µs. The receiver advances to slot 87 at 3003 µs during reception and delivers the payload at 3030 µs. The undisturbed transmission delivers at the same point in the next cycle. [PS10 Figure 5-21](../../../../inet-standards/flexray-protocol-3.0.1.pdf#page=143) |
| [Activity spanning the static boundary](FlexRayDynamicAlreadyBusy.test) | A pulse crosses into the dynamic segment after reaching the frame threshold in the static segment. The original counter advanced while A was still busy. The listener now uses idle recognition and the two-minislot idle phase and opens slot 87 at 3039 µs. [PS10 Figures 5-20 and 5-21](../../../../inet-standards/flexray-protocol-3.0.1.pdf#page=142) |
| [Overrun](FlexRayDynamicOverrun.test) | Frame 268 occupies 32 minislots. Frame 269 stops at 4942 µs and its shortening reaches the far PHY at 4942.125 µs. The next cycle retries frame 269. A rejected short, nonzero host write leaves its pending all-zero 254-byte payload intact. |
| [DTS cutoff](FlexRayDynamicCutoff.test) | A 6-bit TSS, 1-bit FSS, 10 bits for each encoded byte, 2-bit FES and one DTS bit give 25, 27 and 29 µs for 8, 9 and 10 words. The deadline is 27 µs. The first two frames deliver; at equality, FES has already begun. The last is shortened before FES, with the update checked at the receiver. |
| [Segment offset](FlexRayDynamicSegmentOffset.test) | A 5-macrotick static action-point offset and a 4-macrotick minislot offset place the first dynamic action at macrotick 2980. The symbol window and network idle start at macroticks 4947 and 4987. |
| [Slot rollover](FlexRayDynamicSlotRollover.test) | Slot 2047 occupies minislot 2031. The identifier becomes zero at minislot 2032 and the following static segment begins at slot 1. |
| [Final minislot](FlexRayDynamicFinalMinislot.test) | An accepted buffer at minislot 218 stays pending and off the wire when `pLatestTx = 219`. It produces no selection, shortening or transmit-success signal. Since no frame is emitted, the common outgoing-tag guard is not exercised by this case. |

The cutoff compares the oscillator timestamp at the end of the first DTS bit with the MAC action point. Equality meets the deadline. The PHY retains the drive through the selected stop action point so that the receiver can use the recognized DTS to determine the occupied slot's end. [PS10 Figures 3-21 and 5-22](../../../../inet-standards/flexray-protocol-3.0.1.pdf#page=144)

The dynamic and static protocol cases use seed 0. Select them with `-w '^tests/protocol/flexray$' -f 'FlexRay(Dynamic|Static|Configured|FrameValidation).*\.test$'`.

The noise control distinguishes the start of potential idle at 8002.125 µs from confirmation across the minislot boundary. The overrun case checks the cycles of the transmissions. At exact equality of DTS qualification and timeout, the observed decision remains a model regression because the simultaneous-event priority has not been established.
