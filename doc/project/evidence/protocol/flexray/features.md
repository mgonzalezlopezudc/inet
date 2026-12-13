# FlexRay features

> **Kind:** what · **Status:** current · **Seal:** none · **Owns:** `FLEXRAY-F-*` · **Stands on:** [PS10 catalog](../../standard/flexrayprotocol/catalog.md), [EPL10 catalog](../../standard/flexrayepl/catalog.md)

| Feature | Behavior | Statements |
| --- | --- | --- |
| FLEXRAY-F-FRAME | Frame representation, coding and validation | PS10-FRAME, PS10-CODE |
| FLEXRAY-F-STATIC | Fixed-slot scheduling and controller-host buffers | PS10-STATIC, PS10-BUFFER |
| FLEXRAY-F-DYNAMIC | Activity-dependent dynamic scheduling and transmission cutoff | PS10-DYNAMIC, PS10-BUFFER |
| FLEXRAY-F-SYNC | Distributed cycle alignment, clock error handling and automatic recovery from normal passive | PS10-SYNC, PS10-CODE |
| FLEXRAY-F-WAKEUP | Controller wakeup and remote bus-driver detection | PS10-WAKEUP, EPL10-DRIVER-WAKEUP |
| FLEXRAY-F-STARTUP | Coldstart and late integration | PS10-STARTUP, PS10-SYNC |
| FLEXRAY-F-MEDIUM | Per-channel propagation, star contention and wakeup propagation | EPL10-TOPOLOGY, EPL10-STAR, EPL10-STAR-WAKEUP |
