# ISO-TP (ISO 15765-2) Segmentation, Reassembly, and Flow Control: tests for C7

Plan and commit: [can-bus-protocol.md](../../../plan/done/can-bus-protocol.md), `C7`, `IsoTp: add ISO 15765-2 segmentation, reassembly, and flow control`.
Included tests:
- [Iso15765SingleAndMultiFrame.test](Iso15765SingleAndMultiFrame.test) (`iso15765_single_and_multi_frame`)
- [Iso15765FlowControlAndTimers.test](Iso15765FlowControlAndTimers.test) (`iso15765_flow_control_and_timers`)
- [Iso15765CanFdAndAddressing.test](Iso15765CanFdAndAddressing.test) (`iso15765_canfd_and_addressing`)
- [Iso15765Timeouts.test](Iso15765Timeouts.test) (`iso15765_timeouts`)
- [Iso15765InternalLoopback.test](Iso15765InternalLoopback.test) (`iso15765_internal_loopback`)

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

Build with `make -j2 MODE=debug` and run `Iso15765SingleAndMultiFrame`, `Iso15765FlowControlAndTimers`, `Iso15765CanFdAndAddressing`, `Iso15765Timeouts`, and `Iso15765InternalLoopback`.

## What the tests distinguish

The 112-byte Classical CAN transfer leaves 106 bytes after the First Frame. At seven bytes per Consecutive Frame, it takes 16 frames to deliver the remainder. The test checks sequence numbers 1 through 15 and then 0. The separate CAN FD transfer starts with `10 00 00 00 13 88` for 5000 bytes and uses 64-byte frames. Both runs compare the reassembled bytes at the transport and application boundaries.

The 30-byte receiver first asks the sender to wait. It then permits two blocks of two frames. The test checks the order, number and contents of the flow control messages and the 5 ms minimum between each CAN completion and the next CF submission, including the boundary between blocks. With 29 bytes of capacity the same request must produce one overflow response, an error at each endpoint and no further data or upper delivery through 490 ms.

The extended-address case checks the serialized address, escape length and padding, plus the CAN FD format and bit rate switch at the MAC. These are packet observations. They cannot establish physical bit timing. The 0xCC pad is the configured INET default; the exact pad value is a model check.

The timeout fixture sets the relevant limits to 10 ms to exercise the mechanism quickly. In one run the receiver does not recognize the sender CAN ID, so no Flow Control returns: the sender must report the N_Bs error 10 ms after CAN completion and accept a later Single Frame. In the other run a 30 ms separation delays the second CF beyond the receiver's 10 ms limit: the receiver reports N_Cr 10 ms after receipt of the first CF, discards the incomplete message and accepts a later Single Frame. A third run puts the peer in listen-only mode and makes the sender one-shot: no CAN acknowledgement or confirmation can arrive, so the sender's N_As guard must expire and permit a subsequent submission. These deliberately short timeouts are test stimuli, not the standard's specified timeout values.

The internal-loopback fixture sends a 30-byte message to the same ISO-TP entity with STmin 5 ms, first with unlimited block size and then with a one-frame block. It checks four CFs, each grant, spacing, complete delivery and absence of errors. Internal loopback completes transmission immediately; the elapsed time between successive CF submissions therefore observes the requested separation at that boundary.

## Standards and timing boundaries

ISO 15765-2:2024, 9.6.1 Tables 9–10 and 9.6.2.1 Tables 11–12 specify the SF escape format when CAN_DL exceeds eight bytes. The selected extended-address frame has a 20-byte payload and a 24-byte CAN_DL. Section 9.6.3.1 Table 16 specifies the 12-bit and 32-bit FF lengths; 9.6.4.3 specifies the consecutive-frame sequence starting at 1 and wrapping from 15 to 0. Section 9.6.5.1 Table 19 specifies CTS, WAIT and overflow flow-status values and limits overflow to the FC following an oversized FF. These clauses support the chosen PCI assertions; they do not make the fixture's 0xCC pad value mandatory.

Section 9.6.5.4 measures STmin from completion of a CF transmission to the request for the next CF. The test pairs the sender MAC's completion signal with the next ISO-TP submission, including when a new CTS intervenes. Section 9.8.1 Table 22 places N_Bs from the confirmation of FF or block-ending CF and N_Cr from FC confirmation or CF reception. The timeout fixture exercises the FF-confirmation and CF-reception boundaries. It does not exercise N_Cr from FC confirmation.

Before the timing correction, the 30-byte fixture's CF completion-to-next-submission intervals were 4770, 234 and 4768 µs; each is below the requested 5 ms. The old model started its separation timer at transport submission and sent immediately upon the next CTS. The former fixed start and completion times described that behavior and were removed when the test began checking the actual required interval.

The clause text was checked in an indexed third-party reproduction of [ISO 15765-2:2024](https://standards.isodoc.my/iso/ISO%2015765-2-2024%20PDF.pdf); verify against an authorized copy when available. The [official public preview](https://webstore.ansi.org/preview-pages/ISO/preview_ISO%2B15765-2-2024.pdf) does not include these clauses.

The extended-address fixture also sends a reverse Single Frame using target 0x33 on CAN ID 0x7E8. Using the forward target 0x55 in both directions fails the serialized-byte check.
