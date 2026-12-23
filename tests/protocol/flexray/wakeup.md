# FlexRay wakeup

C5 lets the host select one channel in CONFIG, enter READY and request wakeup. A listening controller can return on a valid header before the frame finishes, or on a qualified pattern. During transmission, activity on the selected channel can stop the pattern and start collision detection. A sleeping bus driver detects a remote pattern independently of controller startup. [PS10 §7.1.3](../../../../inet-standards/flexray-protocol-3.0.1.pdf#page=169) · [EPL10 §8.11](../../../../inet-standards/flexray-epl-3.0.1.pdf#page=72)

The parent has no host-driven wakeup or sleeping driver. On a nominal A/B passive fixture, the host requests B wakeup at 3 µs. Listening lasts 100 µs, and the sender starts its 14-symbol pattern at 103 µs. With 250 ns propagation and 4 µs idle qualification, the far driver reports B at 137.25 µs. The host enables that driver at 450 µs and the controller stays in CONFIG.

```mermaid
sequenceDiagram
    participant Host as Initiating host
    participant Controller
    participant Receiver as Sleeping B driver
    participant Peer as Remote host
    Host->>Controller: Select B, CONFIG_COMPLETE, WAKEUP
    Note over Controller: Listen for headers or a wakeup pattern
    Controller->>Receiver: Low 6 µs, idle 18 µs, repeat
    Note over Receiver: Qualify two low and idle phases
    Receiver->>Peer: Remote B wakeup
    Controller->>Host: TRANSMITTED after all 14 symbols
```

| Fixture | Observation |
| --- | --- |
| [Pattern and collision](FlexRayWakeupPattern.test) | The remote B driver wakes and A remains quiet. A received wakeup during listening returns RECEIVED_WUP. A 6.6 µs pulse arrives when the first 6 µs transmit-low phase starts. Zero blanking leaves enough low time for COLLISION_UNKNOWN. Seven bit times of blanking cover the remaining pulse and the pattern completes. In a separate attempt, a peer pattern during B transmission qualifies at 1744 µs and returns COLLISION_WUP. |
| [Headers](FlexRayWakeupHeader.test) | A header on A ends B listening before the truncated payload ends, with no host delivery. Wrong header CRC and wrong BSS controls allow the pattern to proceed. A B header during send triggers COLLISION_HEADER. An A header during send leaves the B pattern intact. Repeating each header one cycle later leaves the completed wakeup results intact. |
| [Rejection](FlexRayWakeupRejection.test) | An isolated symbol and a pair outside the receive window produce no wakeup. Two qualified symbols wake a sleeping driver and end a separate controller's listening phase. |
| [Wakeup with the host omitted](FlexRayWakeupWithoutHost.test) | Two low pulses at 10 and 34 µs qualify at the sleeping PHY. The hostless controller remains in CONFIG through the 100 µs check. The original wiring sent an indication to a dispatcher with no registered FlexRay host and stopped the run. |
| [Frame interrupts the idle phase](FlexRayWakeupFrameDuringIdle.test) | A frame begins 2 µs into the last 4 µs idle qualification. The original PHY reported wakeup at 44.125 µs. A fresh pair at 90 and 114 µs qualifies at 124.125 µs. [EPL10 Figure 8-14](../../../../inet-standards/flexray-epl-3.0.1.pdf#page=73) |
| [Quiet and noise deadlines](FlexRayWakeupListenInterrupted.test) | A 2 µs pulse interrupts a 100 µs quiet interval. The controller starts a new interval at idle recognition and sends at 198.225 µs. The original controller sent at 103 µs. On a second attempt, a long pulse holds the only channel busy through the noise timeout. The controller sends when it recognizes idle at 851.225 µs. [PS10 Figure 7-3](../../../../inet-standards/flexray-protocol-3.0.1.pdf#page=171) |

The debug protocol cases use seed 0. Select them with `-w '^tests/protocol/flexray$' -f 'FlexRayWakeup.*\.test$'`.

The [header](FlexRayWakeupHeaderLongListen.test) and [interruption](FlexRayWakeupListenInterruptedLongListen.test) controls repeat these scenarios using the [400242-microtick listen interval](ttd-startup.md#listen-time-controls). The accelerated cases retain their original event order and serve as model regressions.
