# ISO 11898-1 Error Confinement, Bus-Off Recovery, and Lifecycle: tests for C5

Plan and commit: [can-bus-protocol.md](../../../plan/pending/can-bus-protocol.md), `C5`, `Can: add ISO 11898-1 error confinement (TEC/REC), Error/Overload frames, and Bus-Off recovery`.
Included tests:
- [Iso11898ErrorConfinement.test](Iso11898ErrorConfinement.test) (`iso11898_error_confinement`)
- [Iso11898BusOffRecovery.test](Iso11898BusOffRecovery.test) (`iso11898_bus_off_recovery`)
- [Iso11898ErrorAndOverloadFrames.test](Iso11898ErrorAndOverloadFrames.test) (`iso11898_lone_node_ack_exception`)
- [can_lifecycle.test](../../module/can_lifecycle.test)

## Protocol requirement and current gap

ISO 11898-1:2024 Clause 12 (and Bosch CAN 2.0 Part B Section 7) defines TEC/REC counters, Error Active (`TEC < 128 && REC < 128`), Error Passive (`TEC >= 128 || REC >= 128`, FD `ESI=1`, 8-bit Suspend Transmission), Bus Off (`TEC > 255`, recovery after 128 × 11 recessive bits), and Clause 12.1.4.2 Exception 1 (an Error Passive transmitter does not increment TEC on ACK errors). Before `C5`, `CanMac` did not track TEC/REC or error confinement states.

## Code correction and protocol result

`C5` adds the TEC/REC state machine, `suspendTimer`, and `busOffRecoveryTimer` to `CanMac`, sets `ESI=1` on Error Passive CAN FD frames, withdraws from `CanBus` on Bus Off or node shutdown/crash, and handles lone-node ACK error without double-counting in `CanBus`.

## Protocol diagrams

```mermaid
stateDiagram-v2
    [*] --> ERROR_ACTIVE
    ERROR_ACTIVE --> ERROR_PASSIVE: TEC >= 128 or REC >= 128
    ERROR_PASSIVE --> ERROR_ACTIVE: TEC < 128 and REC < 128
    ERROR_PASSIVE --> BUS_OFF: TEC > 255 (non-ACK TX error)
    BUS_OFF --> ERROR_ACTIVE: 128 x 11 recessive bits (TEC=0, REC=0)
```

## Execution and evidence

Build with `make -j2 MODE=debug` and run `Iso11898ErrorConfinement`, `Iso11898BusOffRecovery`, `Iso11898ErrorAndOverloadFrames`, and `tests/module/can_lifecycle.test`.

## Coverage limits

Error injection is at frame/slot granularity rather than per-bit sampling error.
