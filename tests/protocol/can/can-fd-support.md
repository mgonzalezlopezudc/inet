# CAN FD Dual-Bitrate (BRS) and 64-Byte Payloads: tests for C3

Plan and commit: [can-bus-protocol.md](../../../plan/done/can-bus-protocol.md), `C3`, `Can: add CAN FD dual-bitrate (BRS) and 64-byte payload support`.
Included tests:
- [Iso11898CanFdBrs.test](Iso11898CanFdBrs.test) (`iso11898_can_fd_brs`)
- [Iso11898CanFdDlcAndEsi.test](Iso11898CanFdDlcAndEsi.test) (`iso11898_can_fd_dlc_and_arb`)

## Protocol requirement and current gap

ISO 11898-1:2024 Clauses 6.6.11 and 6.6.17.5 define CAN FD frames (FBFF/FEFF) with payloads up to 64 bytes (DLC 0..15), Bit Rate Switch (BRS) switching from nominal bitrate to data bitrate for ESI..CRC, and arbitration precedence where CBFF (`r0=0`) beats FBFF (`FDF=1`) on the same 11-bit ID. Before `C3`, `CanMac` rejected CAN FD formats.

## Code correction and protocol result

`C3` enables `CAN_FBFF` and `CAN_FEFF` in `CanMac::encapsulate()`, enforces `!(FDF && RTR)`, validates FD DLC lengths via `CanBitTiming`, and reports `fdDataBitrate` in `CanInd::rxBitrate` when `BRS=1`.

## Test scenarios and assertions

1. **`Iso11898CanFdBrs.test`** sends 64 B FBFF with `BRS=0` (1150 us to receiver validation at 500 kbps) then `BRS=1` (325 us at 500 kbps / 2 Mbps). It checks both timestamps and `CanInd::rxBitrate == 2 Mbps`.
2. **`Iso11898CanFdDlcAndEsi.test`:** Simultaneous CBFF `0x100` vs FBFF `0x100` (24 B, DLC 12) verifies CBFF wins first; followed by FEFF 48 B (DLC 14).

## Protocol diagrams

```mermaid
sequenceDiagram
    participant A as ecuA
    participant Bus as CanBus (500k / 2M)
    participant B as ecuB
    A->>Bus: FBFF 64B (BRS=0, 576 bits @ 500 kbps)
    Bus-->>B: RX after 1152.0 us
    A->>Bus: FBFF 64B (BRS=1, 27 @ 500k + 549 @ 2M)
    Bus-->>B: RX after 325 us (rxBitrate=2 Mbps)
```

## Execution and evidence

Build with `make -j2 MODE=debug` and run `Iso11898CanFdBrs` and `Iso11898CanFdDlcAndEsi`.

## Coverage limits

Does not cover CAN XL (`C4`) or Error Passive ESI toggling (`C5`).
