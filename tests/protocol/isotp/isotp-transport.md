# ISO-TP (ISO 15765-2) Segmentation, Reassembly, and Flow Control: tests for C7

Plan and commit: [can-bus-protocol.md](../../../plan/pending/can-bus-protocol.md), `C7`, `IsoTp: add ISO 15765-2 segmentation, reassembly, and flow control`.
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

## Coverage limits

Covers 1-to-1 physical addressing, CAN CC/FD SF/FF/CF/FC, BS/STmin/WAIT, and Extended Addressing; UDS (ISO 14229) application services are outside scope.
