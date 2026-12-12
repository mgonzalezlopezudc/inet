# FlexRay standards profile

> **Kind:** what · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [Derive tests from a standard](../../../guide/derive-tests-from-a-standard.md)

The profile covers distributed time-triggered synchronization (TT-D), independent channels A and B, and passive-bus and active-star operation at 10 Mbit/s. The October 2010 editions govern the checks below. [Source provenance and SHA-256 digests](../../../../../../inet-standards/flexray-sources.md)

| Document | Edition | Role |
| --- | --- | --- |
| [PS10](../../../../../../inet-standards/flexray-protocol-3.0.1.pdf) | Protocol Specification v3.0.1 | Framing, media access, wakeup, startup, synchronization and controller-host behavior |
| [EPL10](../../../../../../inet-standards/flexray-epl-3.0.1.pdf) | Electrical Physical Layer Specification v3.0.1 | Topology, propagation, bus-driver detection and star forwarding |
| [PCTS10](../../../../../../inet-standards/flexray-protocol-conformance-3.0.1.pdf) | Protocol Conformance Test Specification v3.0.1 | Companion source of controlled stimuli, wire vectors and schedules |

The profile covers the digital observations in [checks.md](checks.md). Electrical measurements, alternate synchronization modes, cascaded stars, and wakeup during operation are outside the selected scope.
