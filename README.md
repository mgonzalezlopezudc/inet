# INET Framework for OMNEST/OMNeT++

[INET](https://inet.omnetpp.org) is an open-source network simulation framework for [OMNEST/OMNeT++](https://omnetpp.org). It provides wired and wireless protocol models, physical-layer models, and applications. Check that the models and results are valid for your simulation scenario.

## Getting started

1. Follow the [installation instructions](INSTALL.md).
2. Run an [example](examples), follow a [tutorial](tutorials), or explore a [showcase](showcases).
3. Define your topology in NED and configure its parameters in `omnetpp.ini`. You can reuse existing modules without writing C++. [INET User's Guide](doc/src/users-guide/index.rst)

To extend a protocol, work under `src/inet` and run `make makefiles` after adding source files. To connect external interfaces, enable the `Emulation` feature in the IDE or with `inet_featuretool`, then run `make makefiles`. [Developer's Guide](doc/src/developers-guide/index.rst) · [Contributor documentation](doc/project/README.md)

[GitHub Actions](https://github.com/inet-framework/inet/actions) shows the Linux, macOS, and Windows builds and scheduled tests. For per-change test results on `master`, see the merge queue run that landed the commit. [Release changes](WHATSNEW) · [Changes in development](doc/whatsnew) · [Contributors](CREDITS.md)

## FlexRay in INET

FlexRay gives electronic control units (ECUs) a repeating schedule for exchanging data. In INET, each ECU runs that schedule on its own oscillator and uses received frames to align its cycle with the cluster. A control value can have a fixed slot every cycle. Less frequent traffic can use the dynamic segment, where activity on one channel can delay later slots on that channel. The model covers distributed time-triggered synchronization (TT-D), wakeup and coldstart, and digital signaling at a nominal 10 Mbit/s over passive buses and active stars. Its scope is the digital behavior of the FlexRay Consortium v3.0.1 profile. Electrical waveforms, cascaded stars, and wakeup during normal operation are outside the modeled profile. [Standards profile](doc/project/evidence/protocol/flexray/standards.md)

### Architecture

A `FlexRayNode` contains a message dispatcher, an interface table, a local oscillator-based clock, and an optional host. Its `FlexRayInterface` contains one controller and one PHY per enabled channel. In the mixed cluster below, all three ECUs attach to the same passive bus on A and the same active star on B. The shared XML configuration supplies cycle geometry, channel assignments, key slots, and transmit buffer entries. Each controller reads that configuration at initialization and runs its own schedule. [Node wiring](src/inet/node/flexray/FlexRayNode.ned) · [Interface wiring](src/inet/linklayer/flexray/FlexRayInterface.ned) · [Architecture reference](doc/project/design/flexray-model-architecture.md)

```mermaid
flowchart LR
    Config["Cluster XML schedule"]
    subgraph ECU["One FlexRayNode"]
        Host["Host"] <--> Dispatch["Message dispatcher"]
        Dispatch <--> Controller["FlexRayController"]
        Clock["Local oscillator clock"] -.-> Controller
        Clock -.-> A["PHY A"]
        Clock -.-> B["PHY B"]
        Controller <--> A
        Controller <--> B
    end
    Config -.-> Controller
    A <-->|"A"| Bus["Passive bus and WireJunction taps"]
    B <-->|"B"| Star["Active star"]
```

#### Class diagram

The controller owns the local cycle, host buffers, slot snapshots, and clock correction. The PHY owns the driver, wire activity, and in-flight receptions for one channel. It times encoded bits using the same oscillator that the controller uses to schedule MAC boundaries. The star selects ingress signals and forwards them to its other enabled branches. The diagram shows C++ relationships at those boundaries. Diamonds mark owned state, arrows mark references, and dashed lines mark message paths. [Controller header](src/inet/linklayer/flexray/FlexRayController.h) · [PHY header](src/inet/physicallayer/wired/flexray/FlexRayPhy.h) · [Star header](src/inet/physicallayer/wired/flexray/FlexRayActiveStar.h)

```mermaid
classDiagram
    direction TB
    class Slot {
        version
        frameSent
    }
    class TransmitBuffer {
        payload
        version
        valid
    }
    FlexRayController --> FlexRayClusterConfiguration : reads schedule
    FlexRayController *-- FlexRayClockCorrection
    FlexRayController *-- "2" Slot
    FlexRayController *-- "0..*" TransmitBuffer
    Slot --> "0..1" TransmitBuffer : selected buffer
    FlexRayController .. FlexRayPhy : commands and observations
    FlexRayPhy *-- FlexRayWakeupDetector
    FlexRayActiveStar *-- "0..*" FlexRayWakeupDetector : branch detectors
    FlexRayPhy .. FlexRayActiveStar : star connection
    FlexRayPhy .. WireJunction : passive connection
```

### From wakeup to a delivered payload

1. **Wake the line.** The initiating host selects a channel and requests wakeup. The controller listens and can emit a wakeup pattern. A sleeping PHY reports remote wakeup so its host can enable that driver. A sleeping active star first detects the pattern and wakes, then forwards the remaining activity. In the mixed example the host wakes B, waits for `READY`, and selects A for the second wakeup. [Wakeup control](src/inet/linklayer/flexray/FlexRayControllerWakeup.cc) · [Demo host](src/inet/applications/flexray/FlexRayDemoApp.cc)
2. **Establish the schedule.** After the host issues `RUN`, a permitted coldstarter that finds an idle channel can send a collision avoidance symbol (CAS) and start a local cycle. It sends startup/sync frames in its key slot. An integrating ECU uses an even/odd startup frame pair to initialize timing and checks the required startup identities before joining. Redundant copies of one key-slot frame count as one identity. [Startup control](src/inet/linklayer/flexray/FlexRayControllerStartup.cc)
3. **Send and receive in slots.** A host writes a payload with a `FlexRayReq` tag identifying its configured buffer. The controller snapshots the buffer at slot start and starts transmission at the action point inside that slot. It assembles a five-byte header, the payload and any padding, and a three-byte CRC trailer. The PHY encodes the frame and sends a `FlexRayWireSignal`. The receiving PHY decodes it and reports it to its controller. After slot and frame validation, the receiving controller delivers a non-null payload with `FlexRayInd` identifying the observed slot, cycle, and channel. A dual-channel frame can yield one indication per channel. [Frame path](doc/project/design/flexray-anatomy.md#follow-a-static-payload)
4. **Keep the clocks aligned.** The controller compares eligible sync-frame receive timestamps with its own expected action points after compensating for delays. At network idle start it computes offset and, in odd cycles, rate corrections. The offset is applied near the end of the odd cycle, and the new rate is used from the next even cycle. These terms move the MAC schedule. The oscillator continues to determine PHY bit timing. [Clock correction](src/inet/linklayer/flexray/FlexRayControllerSync.cc)

```mermaid
%%{init: {"sequence": {"actorMargin": 25, "width": 120, "mirrorActors": false}}}%%
sequenceDiagram
    participant H as Sending host
    participant C as Sending controller
    participant P as Sending PHY A
    participant R as Receiving PHY A
    participant D as Receiving controller
    participant E as Receiving host
    H->>C: Write slot 3 on A
    Note over C: At slot start,<br/>snapshot and pad to 16 B
    C->>P: Send at action point
    P->>R: Encoded activity on A
    R->>D: Report decoded frame
    D->>E: Deliver FlexRayInd<br/>at slot end
```

#### Reading the schedule

In the example cluster a nominal 5 ms cycle has **85 static slots × 35 µs**, then **219 dynamic minislots × 9 µs**, a **40 µs symbol window**, and **14 µs of network idle time**. Both action points are four nominal 1 µs macroticks into the slot or minislot. The example uses key slots 1 and 2 for startup and synchronization, and slot 3 for the periodic two-byte host value. The static slot can send a null frame when its buffer has no valid data. [Example schedule](examples/flexray/README.md)

The dynamic scheduler tracks slot ID and minislot position independently on A and B. An empty slot takes one minislot. Occupying slot 86 on A uses additional minislots on A, so ECU 1 reaches its A and B slot 87 buffers at different times in the same cycle. The controller also enforces a transmit cutoff so an overlong transmission can be shortened before it overruns its allowed window. [Dynamic controller](src/inet/linklayer/flexray/FlexRayControllerDynamic.cc)

### Runnable examples and showcases

The three example configurations each run a three-ECU cluster for 240 ms. Two ECUs can coldstart the cluster and the third integrates. All three examples completed in the same debug environment used for the charts below. Enable the `FlexRay` and `FlexRayExamples` build features. From `examples/flexray`, run `inet --debug -u Qtenv -c MixedDualChannel -r 0` to see the two paths together. [Example configurations](examples/flexray/README.md)

| Example | Medium and traffic |
| --- | --- |
| `PassiveBus` | Channel A connects three taps on a linear bus. The initiating ECU wakes A. |
| `ActiveStar` | Channel A uses a sleeping active star. Peer drivers wake after the star starts forwarding. |
| `MixedDualChannel` | A uses the bus and B uses the star. The host wakes B, then A. Slot 86 carries traffic on A, and slot 87 carries traffic on both channels. |

The showcases use short comparisons to isolate individual behaviors. The charts below come from fresh debug simulations of all ten configurations, run 0, seed set 0, on INET `6eb3fecf0d` and OMNeT++ `6.4.0aipre2`. Each configuration contributes one run, with no warm-up configured. The samples show the timing of the supplied clusters. [Showcase index](showcases/flexray/index.rst) · [Result selection and plotting code](showcases/flexray/analyze.py)

#### Wakeup through a passive bus or star

In the 24 ms `PassiveWakeup`, `StarWakeup`, and `SequentialWakeup` runs, the time from the sender entering wakeup send to peer detection is about **34 µs** on the bus and **154 µs** through the sleeping star. The sequential run shows that same behavior on B, then A. Host `RUN` is scheduled beyond the observation window. [Wakeup showcase](showcases/flexray/wakeup/doc/index.rst)

![Peer wakeup and sender completion relative to wakeup transmission](showcases/flexray/implementation-summary/wakeup.png)

#### Startup and late integration

In `ClusterStartup`, the leading and following coldstarters enter normal active at **52.045 ms** and **57.045 ms**, and ECU 2 joins at **62.046 ms**. Moving ECU 2's `RUN` to 100 ms in `LateIntegration` moves its normal-active transition to **132.052 ms**. With the second coldstarter held back in `SingleColdstarter`, four attempts occur and none of the ECUs reaches normal active within the **140 ms** run. [Startup showcase](showcases/flexray/startup/doc/index.rst)

![RUN commands, normal-active transitions, first slot 3 delivery, and coldstart attempts](showcases/flexray/implementation-summary/startup.png)

#### Clock alignment with oscillator drift

For each cycle count from 24 through 39, take the latest minus the earliest recorded cycle start among the three controllers. In the 240 ms `NominalClocks` run the spread is **0.025 µs**. With −100, +100, and 0 ppm oscillators in `OscillatorDrift`, it ranges from **0.136 to 0.237 µs**. Both configurations use clock correction. [Synchronization showcase](showcases/flexray/synchronization/doc/index.rst)

![Cycle-start spread for nominal and drifting oscillators](showcases/flexray/implementation-summary/synchronization.png)

#### Dynamic scheduling on A and B

In the 100 ms `EarlierSlotEmpty` and `EarlierSlotOccupied` runs, use ECU 0's cycle 8 start as the time origin. The left panel shows static slot 3 starting **74.007 µs** into the cycle in both cases. The right panel follows slot 87 from transmission start at ECU 1 to delivery at ECU 2. Occupying slot 86 delays slot 87 on A by **26.997 µs** at transmission and **27.000 µs** at delivery. Both timestamps on B stay fixed. [Scheduling showcase](showcases/flexray/scheduling/doc/index.rst)

![Static slot 3 and dynamic slot 87 timing when slot 86 on A is empty or occupied](showcases/flexray/implementation-summary/scheduling.png)

### Qtenv captures

**Mixed topology and a dynamic frame.** Run `EarlierSlotOccupied` from `showcases/flexray/scheduling` and use **Simulate → Run Until** with `76.095ms`. The blue passive bus runs below the ECUs, and the green branches converge at `starB`. The message log highlights the A copy forwarded from `tap[2]` to ECU 2. Opening `encapsulatedPacket → data → FlexRayHeader` shows frame ID **87**, cycle **8**, and **one payload word**. This view observes a wire transmission. The host delivery in the scheduling chart comes from the receiver's `receivedOnA` vector.

![Qtenv mixed-channel topology with the slot 87 frame and its header open](showcases/flexray/implementation-summary/qtenv-mixed-slot87.png)

**A joining ECU in normal operation.** Run `ClusterStartup` from `showcases/flexray/startup`, use **Run Until** with `62.152ms`, and select `node[2].flexray.controller` in the object tree. The watched values show `NORMAL_ACTIVE`, cycle 8, and static slot 4, just after the host's first slot 3 reception. The startup chart uses that host event and the recorded `controllerState` transition.

![Qtenv passive-bus cluster showing the third ECU's controller state after integration](showcases/flexray/implementation-summary/qtenv-startup-controller.png)

### Reproduce the charts

Set up the matching OMNeT++ and INET environments, then run this from the INET root. The existing analyzer reads the result vectors through `omnetpp.scave.results`, checks that each configuration contributes exactly one run with the expected run and seed, and writes four PNGs. It uses host and controller state events for wakeup and startup, controller cycle starts for synchronization, and PHY transmission starts and host deliveries for scheduling. [Analyzer](showcases/flexray/analyze.py)

```bash
result_dir=$(mktemp -d)
run_study() {
    local study=$1 config
    shift
    mkdir -p "$result_dir/$study"
    (
        cd "showcases/flexray/$study" || exit
        for config in "$@"; do
            inet --debug -u Cmdenv -c "$config" -r 0 \
                --result-dir="$result_dir/$study" --cmdenv-express-mode=true || exit
        done
    )
}

run_study wakeup PassiveWakeup StarWakeup SequentialWakeup &&
run_study startup ClusterStartup LateIntegration SingleColdstarter &&
run_study synchronization OscillatorDrift NominalClocks &&
run_study scheduling EarlierSlotEmpty EarlierSlotOccupied &&
python3 showcases/flexray/analyze.py all --results "$result_dir" --output "$result_dir/figures"
```

For implementation details, see [FlexRay anatomy](doc/project/design/flexray-anatomy.md), [model architecture](doc/project/design/flexray-model-architecture.md), and the [protocol verification record](doc/project/evidence/protocol/flexray/verification.md).
