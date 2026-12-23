# FlexRay static communication

C2 adds the host, controller and PHY path for static slots. The parent supplies the codec and passive taps. It has no controller or host dispatcher that can run these fixtures.

Two nominal-clock ECUs attach to neighboring passive taps with 125 ns propagation. The fixture establishes cycle 63 at 10 µs. Slot 2 starts at 45 µs. The controller copies the value from the odd-cycle buffer at that start, so changing it at 47 µs leaves the frame sent at 49 µs intact. With an 11-bit TSS, the 24 frame bytes and the framing sequences take 25.4 µs. The far PHY finishes decoding at 74.525 µs, and its controller can deliver at the 80 µs slot boundary. [PS10 §§3.2 and 5.3.2.2](../../../../inet-standards/flexray-protocol-3.0.1.pdf#page=136)

```mermaid
sequenceDiagram
    participant Host
    participant Sender
    participant Wire
    participant Receiver
    Host->>Sender: Write odd-cycle buffer before 45 µs
    Note over Sender: Assemble slot 2 at 45 µs
    Host->>Sender: Replace buffer at 47 µs
    Sender->>Wire: Transmit saved value at 49 µs
    Wire->>Receiver: Decode completes at 74.525 µs
    Note over Receiver: Deliver at 80 µs
```

| Fixture | Observation |
| --- | --- |
| [Static action point](FlexRayStaticActionPoint.test) | The slot-2 buffer selection occurs at 45 µs. Cycle 63 uses the assembled odd value and cycle 0 uses the even value. Cycle 1 carries the replacement. Invalidating the even entry yields a null frame in cycle 2. |
| [Single-shot buffer](FlexRayStaticSingleShot.test) | Sending the saved version preserves a replacement written after assembly. Sending the replacement invalidates it for the next cycle and emits `snapshotResolved` (`frameSent=1`) ahead of `bufferCleared(singleShotConsumed)` while omitting snapshot events on the cycle 2 null frame. |
| [Buffer outcomes](FlexRayBufferOutcomes.test) | Bare `FlexRay` fixture checking `bufferUpdated`, `bufferInvalidated`, `snapshotSelected`, `snapshotResolved` (`frameSent=0`/`1`), `bufferCleared(lifecycle/singleShotConsumed)`, `writeRejected`, and null-frame snapshot omission across static, dynamic cutoff, and stop lifecycle paths. |
| [Null frame](FlexRayStaticNullFrame.test) | An empty buffer still emits a zero-filled eight-word frame. The receiver indicates only the later data frame. |
| [Dual channel](FlexRayStaticDualChannel.test) | The receiver identifies both channel copies and the slot-3 control in cycle 0. An A-only disturbance leaves only B delivery in cycle 1; both redundant copies have channel-specific CRCs. |
| [Frame validation](FlexRayFrameValidation.test) | Replay a valid frame, then wrong CRC, wrong frame ID, truncated encoding, boundary crossing and invalid flag combinations. The reserved-bit control remains valid. |
| [Provisioned header CRC](FlexRayConfiguredHeaderCrc.test) | Inspect the supplied wrong header CRC on the wire and compare its frame CRC with an independently calculated constant. The receiver rejects the frame and accepts the provisioned positive control. |
| [Configuration validation](../../module/FlexRayInvalidConfiguration_1.test) | Reject bad cycle extent, parity, unsupported modes, overlapping cycle filters and duplicate key-slot ownership. A 41.4 µs nominal static frame is rejected when only 31 µs remain after the action point. A 31 µs frame fits exactly and its schedule loads. [PS10 §B.4.12](../../../../inet-standards/flexray-protocol-3.0.1.pdf#page=298) |

With the debug library, all six protocol tests and the configuration module test passed with seed 0. The exact-boundary control completed decoding at 395 µs and delivered in slot 11. The protocol selector was `-w '^tests/protocol/flexray$' -f 'FlexRay(Static|Configured|FrameValidation).*\.test$'`. The module selector was `-f 'FlexRayInvalidConfiguration_1\.test$'`.
