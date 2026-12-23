# FlexRay active star

C7 adds an active star whose enabled branches share one ingress selection. The parent could distribute activity through a passive tap. The star admits contention during its setup window, forwards each admitted transmission with its own identity, and shields the selected ingress from later starts. A powered detector can move an asleep star to normal forwarding while a wakeup pattern is still in progress. [EPL10 §§9.3.2 and 9.3.5–9.3.6](../../../../inet-standards/flexray-epl-3.0.1.pdf#page=84)

Each fixture branch adds 75 ns. The star adds 100 ns from ingress to egress, making the full source-to-receiver delay 250 ns. A start at the setup limit is admitted. Overlap corrupts decoding at the receiving PHY while independent egress transmission identities preserve the end of each contributor.

```mermaid
sequenceDiagram
    participant A as First ingress
    participant B as Contending ingress
    participant S as Active star
    participant R as Observing branch
    A->>S: Frame start
    S->>R: Forward A after 100 ns
    B->>S: Start at the 500 ns setup limit
    S->>R: Forward B after its own 100 ns delay
    B->>S: Shorten B after A finishes
    S->>R: Update B's egress identity after 100 ns
    Note over R: Recognize idle after the shortened last contributor
```

| Fixture | Observation |
| --- | --- |
| [Forwarding and isolation](FlexRayActiveStarForwarding.test) | Enabled peers see the 250 ns path. The sender sees no reflection. A disabled ingress causes no egress alone and has no effect when it overlaps the enabled sender. |
| [Setup and contention](FlexRayActiveStarContention.test) | Starts inside and at the setup limit corrupt reception. A later start leaves the selected frame intact. Reversing simultaneous starts preserves idle timing. The shortening of B moves the end of activity and idle recognition together. The receiver reports separate overlapping contributions. These events cannot establish a combined electrical Data_0 level. |
| [Dynamic overrun](FlexRayActiveStarOverrun.test) | Both observing branches receive the cutoff at 4942.25 µs. The same buffer reaches both receivers on its next-cycle retry. |
| [Wakeup](FlexRayActiveStarWakeup.test) | One symbol leaves the star asleep. The 14-symbol pattern qualifies ingress at 234.075 µs and the star enters normal forwarding at 304.075 µs. That transition cancels a second ingress's pending wakeup qualification. The downstream driver qualifies the relayed pattern at 354.25 µs; the first four forwarded pulses retain their 6 µs lengths and 24 µs start spacing. |
| [Frame interrupts wakeup](FlexRayActiveStarFrameDuringWakeupIdle.test) | An encoded frame interrupts the second idle phase on a sleeping branch. The original star reported wakeup at 44.075 µs. The revised detector qualifies the next clean pair at 124.075 µs. [EPL10 §9.3.6](../../../../inet-standards/flexray-epl-3.0.1.pdf#page=91) |
| [Frame in flight at wakeup](FlexRayActiveStarWakeupInFlight.test) | The star wakes four microseconds after the start of a frame reaches an ingress. The receiver observes the remaining activity from 2993.25 µs and recognizes idle at 3008.35 µs. The received bits match the transmitted frame with a 4 µs encoding offset. The first complete frame reaches the downstream host at 8021 µs in the next cycle. [PS10 §3.2.1.1.1](../../../../inet-standards/flexray-protocol-3.0.1.pdf#page=70) |
| [Mixed cluster](FlexRayActiveStarCluster.test) | Two coldstart nodes and an ordinary integrator exchange startup frames over passive A and active B. The integrator receives static traffic on A and dynamic traffic on B. Before the integrator enters normal operation, its A receiver must see startup IDs 1 and 2 in cycles 4, 5, 6 and 7. These observations leave the correction terms unmeasured. |

The debug star fixtures use seed 0. Select them with `-w '^tests/protocol/flexray$' -f 'FlexRayActiveStar.*\.test$'`. The digital wakeup stimulus uses the 6 µs low and 18 µs idle EPL timing reference. The modeled delay and wakeup inputs represent the functions described for the NXP transceiver and star. [EPL10 Figure 9-8](../../../../inet-standards/flexray-epl-3.0.1.pdf#page=91) · [NXP TJA1081](https://www.nxp.com/docs/en/data-sheet/TJA1081.pdf#page=13) · [NXP TJA1085](https://www.nxp.com/docs/en/data-sheet/TJA1085.pdf#page=6)

For each cycle from 4 through 7, the cluster test requires one in-range measurement for each combination of startup ID (1 or 2) and channel (A or B). The `syncMeasured` signal identifies the cycle, frame ID and channel directly. The test also checks the offset result every cycle and the rate result on odd cycles. Additional out-of-range measurements are excluded from the counts.
