# Vehicle networks and controller timing

[Research review](README.md) · Topics 4–6

## 4. Payload-dependent CAN bit stuffing and DBC signal timing

**Two CAN messages with the same payload size can fall on opposite sides
of a deadline.** Classical Controller Area Network (CAN) inserts a complementary
bit after five identical bits from the start of the frame through the
cyclic redundancy check (CRC). A signal change can alter both the payload
and its CRC. A CAN database (DBC) file specifies how to pack those signals into bytes.
Realistic timing also requires their values over time and the instants
when the sender makes each message ready.

[Nolte, Hansson and Norström, 2002, §6](https://www.es.mdh.se/pdf_publications/352.pdf)
already compared real and random data. In roughly 25,000 extended-format
frames, masking the payload reduced the largest observed stuff count from
17 to 7. That was a sample maximum. [Cena et al., 2013](https://doi.org/10.1109/TII.2013.2240310)
prevented stuffing in the data field by encoding eight bits in nine.
That changes the wire representation and costs payload capacity. Neither
result predicts the effect of unchanged production signal layouts on a
downstream gateway.

[Howson et al., 2025](https://www.usenix.org/conference/vehiclesec25/presentation/howson)
released CAN traffic from ten vehicles with labelled manoeuvres.
[Baráth and Ihász, 2026](https://www.mdpi.com/2673-4591/157/1/52)
decoded steering, brake and accelerator messages at 100 Hz with a DBC
file and replayed the inputs in a driving simulator. A bus capture records
messages that have won arbitration. Reusing its timestamps as release times
can count contention twice.

For the [two DBC samples](../signals/), an offline calculation following
[CanBitTiming](../../../src/inet/linklayer/can/common/CanBitTiming.cc)
gives the following values for identifier `0x100`. Each bit takes 2 µs at
500 kbit/s. The 79 bits before stuffing comprise 32 data bits and 47
other bits, including the three-bit intermission between frames.

| Four payload bytes | CRC-15 | Stuff bits | Occupancy, (79 + stuff bits) × 2 µs |
|---|---|---:|---:|
| `d2 04 fe 09` | `0x5069` | 6 | 170 µs |
| `00 00 7f 0f` | `0x020f` | 9 | 176 µs |

Occupancy and delivery differ. In the [gateway example](../gateway/),
eight `0xaa` bytes take 226 µs including intermission. The gateway reports
218 µs because [CanBus](../../../src/inet/physicallayer/wired/can/CanBus.cc)
delivers the frame with one end-of-frame bit and three intermission
bits remaining. The four bits account for 8 µs.

**Proposed test.** Does preserving signal order change the fraction of
updates that miss the next FlexRay slot? Extend the [fixed sender](../../../src/inet/applications/canapp/CanDataApp.cc)
to replay eight-byte samples compatible with the [gateway](../gateway/).
The four-byte fixture would be rejected. Use sender-side release logs
or explicitly assumed periods. Shuffle whole payloads within each
identifier, preserving release times, priorities and competing load.
Compare ordered and shuffled runs across release phases with
[exact and average stuffing](../../../src/inet/physicallayer/wired/can/CanPhy.ned).
An order effect persisting under fixed average durations would challenge
the stuffing explanation.

## 5. Distributed, domain and zonal electrical/electronic architectures

**A shorter wiring harness can coexist with a longer control path.** A
distributed design assigns functions to dedicated electronic control units
(ECUs). Domain controllers consolidate related functions such as chassis
control. Zone controllers aggregate physically nearby connections. A
vehicle can combine functional consolidation and geographical wiring, as
[Wang et al., 2024](https://link.springer.com/article/10.1007/s42154-023-00266-9)
explain in their review. The location of the control computation remains
a separate decision.

The [SAE abstract by Mishra, 2025](https://doi.org/10.4271/2025-28-0337)
reports a distributed versus zonal comparison using simulated execution
times for three features. Its assessment changes when ease of updating
the feature enters the decision. It supplies no measured latency ranking.
[Park, Cui and Park, 2024](https://www.mdpi.com/1424-8220/24/10/3248)
simulated two to ten zones in OMNeT++. Mean command delays tended to rise
on paths traversing additional controllers. LiDAR delays stayed similar.
The authors estimated wiring separately from vehicle geometry.
[Näke et al., 2025, §IV](https://ifte.de/mitarbeiter/lienig/ITEC_AP_2025.pdf)
optimized routing on synthetic point-to-point connections. Two zones used
about as much wire as the original design and ten used about 42%, excluding
wires between zone controllers.

Gateway policy can also change the comparison. In an off-road vehicle
simulation, [Bianchi, Merlino and Passerone, 2024, §3.5](https://doi.org/10.3390/s24154889)
delayed CAN forwarding to bundle messages. Ethernet backbone utilization
fell only from 63.43% to 63.26%, while camera and radar latency and jitter
increased. Forwarded CAN traffic was a small share of that workload.

**Proposed test.** Does placing the brake decision in the receiving zone
reduce delay compared with a central processor? Map the same
sensor and actuator locations, workload, link rates and total processing
budget onto dedicated ECUs, a chassis controller and two or four zones.
Run both local and central decisions on each zonal layout. Extend the
[gateway topology](../gateway/AutomotiveGateway.ned) with a return path
for central commands. Ethernet currently ends at a monitor. Compare the
99th percentile of sensor-to-actuator delay by route under matched
background traffic. Report routed wire length including backbone links
separately. If the delay relative to dedicated ECUs persists with local
decisions, the trip to the central processor cannot fully explain it.

## 6. Joint scheduling of ECU tasks and network transmissions

**A small change in task completion time can cost an entire bus cycle.**
The [gateway](../gateway/) sends the latest buffered value in slot 3 every
5 ms. Its [FlexRay controller](../../../src/inet/linklayer/flexray/FlexRayController.cc)
selects the buffer version at slot start. The diagram assumes an existing
valid value, one update and no later overwrite.

```mermaid
flowchart LR
    S["CAN update"] --> G["Gateway task finishes"]
    G --> T{"Buffer updated before<br/>slot 3 starts?"}
    T -->|Yes| A["New value in this cycle"]
    T -->|No| B["Previous value in this cycle"]
    B --> C["New value 5 ms later"]
```

[Zeng et al., 2011](https://doi.org/10.1109/TII.2010.2089465)
jointly scheduled tasks and static FlexRay transmissions using integer
optimization on vehicle prototype workloads. They could optimize either
spare slots or the smallest timing margin across paths.
[Craciunas and Serna Oliver, 2014](https://scraciunas.github.io/pdf/conferences/craciunas_rtns14.pdf)
jointly synthesized preemptive task and switched Ethernet schedules on
synthetic systems. [Houtan et al., 2023](https://www.es.mdu.se/pdf_publications/6696.pdf)
showed how ignoring synchronized ECU clocks can overestimate end-to-end
delay in time-sensitive networking.

Changing when each periodic task starts is a strong baseline.
[Günzel and Becker, 2025, Fig. 7](https://doi.org/10.1109/RTAS65571.2025.00026)
reported a 28% median latency reduction versus simultaneous release for
synthetic 50-task chains, with no gain for two tasks. Their analysis fixes
when tasks read inputs and publish outputs. The 2026 workshop benchmark
by [Craciunas et al.](https://www.cs.uni-salzburg.at/~scraciunas/pdf/conferences/craciunas_rtsops26_v2.pdf)
offers 500 synthetic instances derived from one driver-assistance system.
Its source chains frequently reuse middleware tasks.

**Proposed test.** Does joint scheduling reduce deadline misses beyond
task phasing alone when CAN contention varies? Add finite processor time,
preemption and competing jobs to the [event-driven gateway](../../../src/inet/applications/automotive/gateway/CanGateway.cc).
Compare independent, task-only, slot-only and joint schedules under equal
compute budgets and slot counts. Freeze each schedule before testing unseen
release jitter and clock offsets. Trace each sample through the selected
buffer version to its first actuation. Count overwritten samples and measure
the age of the value actually used. Extend the [one-shot brake actuator](../connected/)
to follow the assigned slot and distinguish successive commands. Repeated
slot receptions alone cannot establish freshness.
