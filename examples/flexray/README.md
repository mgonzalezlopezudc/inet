# FlexRay cluster

The three configurations run the same controller and host program on different media. Two ECUs coldstart the cluster. A third aligns its local clock from startup frames and joins when it has received two qualifying double cycles. A control message uses static slot 3 every cycle. Dynamic buffers use slots 86 and 87 every eighth cycle, according to the schedule.

Build INET with the `FlexRay` and `FlexRayExamples` features enabled. From `examples/flexray`, run any of the three configurations.

```sh
inet --debug -u Cmdenv -c PassiveBus -r 0
inet --debug -u Cmdenv -c ActiveStar -r 0
inet --debug -u Cmdenv -c MixedDualChannel -r 0
```

| Configuration | Channels | Wakeup sequence |
| --- | --- | --- |
| `PassiveBus` | A uses a linear bus with two 125 ns trunk segments. | The first ECU wakes A. |
| `ActiveStar` | A uses a star with 75 ns branch delay and 100 ns forwarding delay. | The first ECU wakes A through a sleeping star. After the star wakes, the remaining symbols reach the peer drivers. |
| `MixedDualChannel` | A uses the passive trunk and B uses the active star. | The first ECU wakes B and waits for READY. It re-enters CONFIG, selects A, then requests A wakeup. |

The peer hosts enable each driver when it reports remote wakeup. The two coldstarters issue ALLOW_COLDSTART after configuration and wakeup. The leading ECU issues RUN first, and the following ECU starts listening before the first startup frame arrives. The integrating ECU starts with leading coldstart inhibited.

## Timing and schedule

The XML files share Basic Configuration 1a geometry. A 5 ms cycle has 85 static slots of 35 µs, 219 dynamic minislots of 9 µs, a 40 µs symbol window and 14 µs of network idle time. Both action points are 4 macroticks into the slot or minislot. The oscillators run at −100, +100 and 0 ppm with nominal 25 ns microticks. The controller applies rate and offset corrections to MAC boundaries while the PHY times the encoded bits on the local oscillator. [PCTS10 chapter 3](../../../inet-standards/flexray-protocol-conformance-3.0.1.pdf#page=798)

For static slots 1 and 2, the configured CRC covers the sync and startup indicators as well as the slot ID and eight-word payload length. Slot 3 carries the periodic two-byte value padded to eight words. Dynamic entries use one word. Their A/B schedules can reach the same frame ID at different action points. In the mixed case, A carries slot 86 before slot 87, and B reaches slot 87 with slot 86 empty.

Each star path totals 250 ns. A passive path covers one or two 125 ns trunk segments. An endpoint compensates a sync frame from the neighboring coldstarter by 5 microticks on the bus and 10 on the star. The integrator uses the midpoint of the two bus path delays, rounded down to 7 microticks. The startup offsets follow from the static action point and the time of the second bit of the first byte start sequence. Set `gClockDeviationMax` to the allowed fractional oscillator deviation if you change the selected drifts. The preset allows 300 ppm. [PS10 §§3.2.6 and 8.4.2](../../../inet-standards/flexray-protocol-3.0.1.pdf#page=81)

## Results

Use the `controllerState` vector to locate normal active operation (value 1). The `cycleStarted` vectors give each ECU's local cycle timestamps. The `frameTransmissionStarted` vectors identify the frame ID on its transmitting PHY. The `receivedOnA` and `receivedOnB` vectors record the frame ID delivered to each application. The wakeup channel vectors use 0 for A and 1 for B.

The [verification record](../../doc/project/evidence/model/flexray/results.md) gives the measured startup, timing and delivery results for run 0 of each example.

The [FlexRay showcases](../../showcases/flexray/index.rst) use the same cluster to compare wakeup timing, late integration, clock alignment and dynamic-slot timing on A and B.
