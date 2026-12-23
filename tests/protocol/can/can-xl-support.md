# CAN XL 2048-Byte Payloads and SDT/VCID/AF: tests for C4

Plan and commit: [can-bus-protocol.md](../../../plan/done/can-bus-protocol.md), `C4`, `Can: add CAN XL 2048-byte payload and SDT/VCID/AF support`.
Included tests:
- [Iso11898CanXlPayload.test](Iso11898CanXlPayload.test) (`iso11898_can_xl_payload`)
- [Iso11898CanXlPriorityAndVcid.test](Iso11898CanXlPriorityAndVcid.test) (`iso11898_can_xl_priority_and_vcid`)

## Protocol requirement and current gap

ISO 11898-1:2024 Clauses 6.6.12, 6.6.13.3.2, and 6.6.17.5 define CAN XL frames carrying 1–2048 B payloads with 11-bit Priority ID, 8-bit SDT, SEC, 8-bit VCID, 32-bit AF, fixed stuff bits in the data phase, and arbitration precedence `CBFF < FBFF < CAN XL` on identical 11-bit IDs. Before `C4`, `CanMac` supported only CC and FD up to 64 B.

## Code correction and protocol result

`C4` enables `CAN_XL` (12 B header prefix, 1..2048 B payload, SDT/VCID/AF/SEC/RRS) in `CanMac`, reports `xlDataBitrate` in `CanInd::rxBitrate`, and uses `CanAcceptanceFilter`'s VCID+AF masks.

## Test scenarios and assertions

1. **`Iso11898CanXlPayload.test`** sends a 2048 B CAN XL frame (`vcid=0x2A, sdt=0x03, af=0x11223344`) at 500 kbps / 10 Mbps. It checks receiver validation at `1874.8 us` and the XL fields on `CanInd`.
2. **`Iso11898CanXlPriorityAndVcid.test`:** Simultaneous CBFF, FBFF, and CAN XL on ID `0x100` verifies strict `CBFF -> FBFF -> CAN XL` arbitration order and VCID+AF acceptance filtering on `ecuD`.

## Protocol diagrams

```mermaid
sequenceDiagram
    participant A as ecuA (CBFF 0x100)
    participant B as ecuB (FBFF 0x100)
    participant C as ecuC (XL 0x100, VCID 0x2A)
    participant Bus as CanBus
    A->>Bus: BID (r0=0)
    B->>Bus: BID (FDF=1, res=0)
    C->>Bus: BID (FDF=1, XLF=1)
    Note over Bus: Order: CBFF -> FBFF -> CAN XL
```

## Execution and evidence

Build with `make -j2 MODE=debug` and run `Iso11898CanXlPayload` and `Iso11898CanXlPriorityAndVcid`.

## Coverage limits

Assumes an error-free bus; error confinement is covered in `C5`.

The priority fixture checks the first three received identifiers in order. The resXL fixture distinguishes local error detections from notifications of another station’s error. Neither a winning identifier nor a local ACK error identifies every station that drove the bus.
