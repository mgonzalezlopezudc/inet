# FlexRay wakeup

C5 lets the host select one channel in CONFIG, enter READY and request wakeup. A listening controller can return on a valid header before the frame finishes, or on a qualified pattern. During transmission, activity on the selected channel can stop the pattern and start collision detection. A sleeping bus driver detects a remote pattern independently of controller startup. [PS10 §7.1.3](../../../../inet-standards/flexray-protocol-3.0.1.pdf#page=169) · [EPL10 §8.11](../../../../inet-standards/flexray-epl-3.0.1.pdf#page=72)

The parent has no host-driven wakeup or sleeping driver. On a nominal A/B passive fixture, the host requests B wakeup at 3 µs. Listening lasts 100 µs, and the sender starts its 14-symbol pattern at 103 µs. With 250 ns propagation and 4 µs idle qualification, the far driver reports B at 137.25 µs. The host enables that driver at 450 µs and the controller stays in CONFIG.

```mermaid
sequenceDiagram
    participant Host
    participant Controller
    participant Receiver as Sleeping B driver
    Host->>Controller: Select B, CONFIG_COMPLETE, WAKEUP
    Note over Controller: Listen for headers or a wakeup pattern
    Controller->>Receiver: Low 6 µs, idle 18 µs, repeat
    Note over Receiver: Qualify two low and idle phases
    Receiver->>Host: Remote B wakeup
    Controller->>Host: TRANSMITTED after all 14 symbols
```

| Fixture | Observation |
| --- | --- |
| [Pattern and collision](FlexRayWakeupPattern.test) | The remote B driver wakes and A remains quiet. A received wakeup during listening returns RECEIVED_WUP. A 6.6 µs pulse arrives one microtick into the first 6 µs transmit-low phase. Zero blanking leaves enough low time for COLLISION_UNKNOWN. Seven bit times of blanking cover the remaining pulse and the pattern completes. |
| [Headers](FlexRayWakeupHeader.test) | A header on A ends B listening before a truncated payload ends. Wrong header CRC and wrong BSS controls allow the pattern to proceed. A B header during send triggers COLLISION_HEADER. An A header during send leaves the B pattern intact. |
| [Rejection](FlexRayWakeupRejection.test) | An isolated symbol and a pair outside the receive window produce no wakeup. Two qualified symbols wake a sleeping driver and end a separate controller's listening phase. |

All three debug protocol cases passed with seed 0. The selector was `-w '^tests/protocol/flexray$' -f 'FlexRayWakeup.*\.test$'`.
