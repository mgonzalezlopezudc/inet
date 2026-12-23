# ISO 11898-1:2024 Error Confinement, Bus-Off Recovery, and Lifecycle: tests for C5

Plan and commit: [can-bus-protocol.md](../../../plan/done/can-bus-protocol.md), `C5`, `Can: add ISO 11898-1 error confinement (TEC/REC), Error/Overload frames, and Bus-Off recovery`.
Included tests:
- [Iso11898ErrorConfinement.test](Iso11898ErrorConfinement.test) (`iso11898_error_confinement`)
- [Iso11898BusOffRecovery.test](Iso11898BusOffRecovery.test) (`iso11898_bus_off_recovery`)
- [Iso11898ErrorAndOverloadFrames.test](Iso11898ErrorAndOverloadFrames.test) (`iso11898_lone_node_ack_exception`)
- [can_lifecycle.test](../../module/can_lifecycle.test)

## Protocol requirement and current gap

ISO 11898-1:2024 Clauses 8.1.4.2–8.1.4.4 cover error counting and state transitions. Clause 8.1.4.2 c), Exception 1 leaves TEC unchanged for an error-passive transmitter that detects an ACK error and sees no dominant bit during its passive error flag. Clause 6.6.7.4 defines Suspend Transmission, and Clauses 6.6.7.5 and 8.1.4.4 cover re-integration after a restart request. The model tests automatic recovery. Before `C5`, `CanMac` did not track TEC/REC or fault-confinement states.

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

The recovery checks count notifications for recessive sequences and compare state changes and subsequent traffic. The test PHY records the reported error class and whether its node detected the fault. These observations distinguish error causes that produce identical counter changes. They cannot establish the sampled voltage on the bus or independently count bits. Injecting an error indication with stuffing disabled exercises the response to that indication only.

### What the counter and retry checks establish

The recovery fixtures check the ordered counter history through bus-off. The malformed-frame fixture counts arbitration bids per identifier and checks the four XL format check pattern bits before corrupting the last one. A clean retry cannot stand in for delivery of the damaged first attempt. The observed transmit error counter sequence is a regression expectation. Resolving ISO 11898-1:2024 §8.1.4.2 exception 2 also requires evidence of the bit monitored by the sender when it raised the flag.
