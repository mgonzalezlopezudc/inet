# CAN Bus CSMA/CR Arbitration and Classical CAN: tests for C2

Plan and commit: [can-bus-protocol.md](../../../plan/done/can-bus-protocol.md), `C2`, `Can: add shared CAN bus, PHY, Classical CAN MAC, interface, and ECU node`.
Included tests:
- [Iso11898Arbitration.test](Iso11898Arbitration.test) (`iso11898_arbitration`)
- [Iso11898ClassicalCanExchange.test](Iso11898ClassicalCanExchange.test) (`iso11898_classical_can_exchange`)
- [Iso11898AcceptanceFilter.test](Iso11898AcceptanceFilter.test) (`iso11898_acceptance_filter`)

## Protocol requirement and current gap

ISO 11898-1:2024 Clauses 6.6.10, 6.6.14, and 6.6.17 cover Classical CAN framing, ACK, and arbitration. Clause 6.6.7.2 defines the three-bit intermission, and Clause 6.5.4 covers acceptance filtering. The model tests an ID-and-mask filter and derives frame durations from the selected stuffing mode. Before `C2`, INET had no CAN bus, PHY, MAC, or ECU node modules.

## Code correction and protocol result

`C2` adds `CanBus`, `CanPhy`, `CanMac` (with owned `CanAcceptanceFilter`), `CanInterface`, `CanNode`, and `CanApp`. Simultaneous bids at `CanBus` resolve strictly by `CanBitTiming::compareArbitrationPriority()`, losers receive `CAN_SIG_ARB_LOST` and retry after 3-bit IFS with zero drops, and receivers filter upward delivery via `CanAcceptanceFilter` while still ACKing on the bus.

## Test scenarios and assertions

1. **`Iso11898Arbitration.test`:** Three `CanNode` ECUs (`ecuA` CBFF `0x100`, `ecuB` CBFF `0x200`, `ecuC` CEFF `0x10000001`) submit simultaneously at `t = 1 ms` on a 500 kbps bus. Asserts strict TX/RX completion order `0x100 -> 0x200 -> 0x10000001` with automatic loser retry.
2. **`Iso11898ClassicalCanExchange.test`** sends 8 B CBFF (`0x123`) and 8 B CEFF (`0x1ABCDE01`) at 500 kbps (`stuffingMode = "none"`). It checks validation at the receiver after `214 us` and `254 us`, respectively, and verifies `CanInd` metadata.
3. **`Iso11898AcceptanceFilter.test`:** `ecuB` sets `acceptanceFilter = "0x200/0x7F0"`. Asserts `0x205` reaches `packetSentToUpper` with `CanInd::canId == 0x205`, while `0x305` is received on the bus (`packetReceivedFromLower`) and never delivered upward (`never` on `packetSentToUpper` checking `CanInd`).

## Protocol diagrams

```mermaid
sequenceDiagram
    participant A as ecuA (CBFF 0x100)
    participant B as ecuB (CBFF 0x200)
    participant C as ecuC (CEFF 0x10000001)
    participant Bus as CanBus (500 kbps)
    A->>Bus: ARBITRATION_BID (0x100)
    B->>Bus: ARBITRATION_BID (0x200)
    C->>Bus: ARBITRATION_BID (0x10000001)
    Note over Bus: 0x100 < 0x200 < CEFF 0x10000001
    Bus-->>B: ARB_LOST
    Bus-->>C: ARB_LOST
    Bus-->>A: ARB_WON (TX 216 us)
    Bus-->>B: DATA_FRAME (0x100)
    Bus-->>C: DATA_FRAME (0x100)
    Note over Bus: 3-bit IFS (6 us) -> BUS_IDLE
    B->>Bus: ARBITRATION_BID (0x200)
    C->>Bus: ARBITRATION_BID (0x10000001)
    Note over Bus: 0x200 wins second, then 0x10000001 third
```

## Execution and evidence

Build with `make -j2 MODE=debug` and run:

```sh
opp_run_protocol_tests -m debug -w '^tests/protocol/can$' -f '^Iso11898(Arbitration|ClassicalCanExchange|AcceptanceFilter)\.test$'
```

## Coverage limits

Covers Classical CAN (CBFF/CEFF) nominal-rate arbitration, timing, and acceptance filtering. CAN FD, CAN XL, and ISO 11898-1:2024 error confinement are covered in `C3`–`C5`.

The arbitration checks also require the losing senders to report contention and complete their own frames in order. The acceptance check counts all upper deliveries, including ones missing an indication tag. Sender completion is evidence of the modeled outcome. It does not identify which receiver drove the ACK slot. The XL filter cases vary the virtual channel and acceptance field separately.
