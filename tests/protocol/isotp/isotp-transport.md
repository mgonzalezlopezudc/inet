# ISO-TP (ISO 15765-2) Segmentation, Reassembly, and Flow Control: tests for C7

Plan and commit: [can-bus-protocol.md](../../../plan/done/can-bus-protocol.md), `C7`, `IsoTp: add ISO 15765-2 segmentation, reassembly, and flow control`.
Included tests:
- [Iso15765SingleAndMultiFrame.test](Iso15765SingleAndMultiFrame.test) (`iso15765_single_and_multi_frame`)
- [Iso15765FlowControlAndTimers.test](Iso15765FlowControlAndTimers.test) (`iso15765_flow_control_and_timers`)
- [Iso15765CanFdAndAddressing.test](Iso15765CanFdAndAddressing.test) (`iso15765_canfd_and_addressing`)

## Protocol requirement and current gap

ISO 15765-2:2024 defines transport-layer segmentation and reassembly (SF, FF, CF, FC), Flow Control (`CTS`/`WAIT`/`OVFLW`, `BS`, `STmin`, `N_WFTmax`), `N_Bs`/`N_Cr` timeout supervision, CAN FD escape lengths and DLC padding, and Extended Addressing (`N_TA`). Before `C7`, INET had no ISO-TP transport layer.

## Code correction and protocol result

`C7` adds `src/inet/transportlayer/isotp/` (`IsoTpProtocol`, `IsoTpHeader` + serializer/dissector/printer, `IsoTpTag`, `IIsoTp`, `IsoTp`), conditional `isotp` wiring in `CanNode`, and ISO-TP mode in `CanApp`.

## Protocol diagrams

```mermaid
sequenceDiagram
    participant A as ecuA.isotp
    participant B as ecuB.isotp
    A->>B: FF (len=30)
    B-->>A: FC (WAIT)
    B-->>A: FC (CTS, BS=2, STmin=5ms)
    A->>B: CF (SN=1)
    Note over A: wait STmin (5 ms)
    A->>B: CF (SN=2)
    B-->>A: FC (CTS, BS=2, STmin=5ms)
    A->>B: CF (SN=3..4)
    Note over B: Reassemble 30 B -> packetSentToUpper
```

## Execution and evidence

Build with `make -j2 MODE=debug` and run `Iso15765SingleAndMultiFrame`, `Iso15765FlowControlAndTimers`, and `Iso15765CanFdAndAddressing`.

## What the tests distinguish

The 112-byte Classical CAN transfer leaves 106 bytes after the First Frame. At seven bytes per Consecutive Frame, it takes 16 frames to deliver the remainder. The test checks sequence numbers 1 through 15 and then 0. The separate CAN FD transfer starts with `10 00 00 00 13 88` for 5000 bytes and uses 64-byte frames. Both runs compare the reassembled bytes at the transport and application boundaries.

The 30-byte receiver first asks the sender to wait. It then permits two blocks of two frames. The test checks the order, number and contents of the flow control messages and the 5 ms minimum between submissions within each block. With 29 bytes of capacity the same request must produce one overflow response, an error at each endpoint and no further data or upper delivery through 490 ms.

The extended-address case checks the serialized address, escape length and padding, plus the CAN FD format and bit rate switch at the MAC. These are packet observations. They cannot establish physical bit timing or timer expiry behavior.

## Timing observations for the two-block transfer

The sender reports a frame to the lower layer when it wins arbitration and emits the payload count on completion. The test correlates these events with the PCI sequence at the MAC. All times below are in microseconds at 500 kbit/s.

| Sequence | Submitted | Won arbitration | Completed | Gap from previous completion to start |
|---|---:|---:|---:|---:|
| 1 | 3452 | 3460 | 3682 | — |
| 2 | 8452 | 8452 | 8676 | 4770 |
| 3 | 8910 | 8918 | 9142 | 242 |
| 4 | 13910 | 13910 | 14132 | 4768 |

Submissions are 5 ms apart within each block. Across a renewed grant they are 458 µs apart. The fixed MAC times describe the current model and expose changes to its scheduling. Revisit these regression values when the applicable ISO 15765-2:2024 rule for STmin and renewed flow control is available. The [public preview](https://cdn.standards.iteh.ai/sist-preview/84211/1cd6b635224b4c64954ed8578fda0bf7/ISO-15765-2.pdf) does not establish that rule.

The extended-address fixture also sends a reverse Single Frame using target 0x33 on CAN ID 0x7E8. Using the forward target 0x55 in both directions fails the serialized-byte check.
