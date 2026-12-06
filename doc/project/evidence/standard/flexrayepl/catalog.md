# FlexRay Electrical Physical Layer Specification v3.0.1

> **Kind:** what · **Status:** current · **Seal:** none · **Owns:** `EPL10-*` · **Stands on:** [FlexRay standards profile](../../protocol/flexray/standards.md)

| Statement | Requirement | Source |
| --- | --- | --- |
| EPL10-TOPOLOGY | A channel can use a passive bus or active star. In a dual-channel cluster the topology and paths can differ by channel. | [§2.2, pp. 14–16](../../../../../../inet-standards/flexray-epl-3.0.1.pdf#page=14) |
| EPL10-DRIVER-WAKEUP | A powered low-power bus driver detects a remote wakeup pattern with consecutive qualified active and idle phases. | [§§2.8 and 8.11, pp. 72–75](../../../../../../inet-standards/flexray-epl-3.0.1.pdf#page=72) |
| EPL10-STAR | An active star forwards from a selected enabled branch to other enabled branches. Contending activity within the setup interval affects reception. | [§§9.3.2, 9.3.5 and 9.6.7, pp. 84–97](../../../../../../inet-standards/flexray-epl-3.0.1.pdf#page=84) |
| EPL10-STAR-WAKEUP | A sleeping star can detect a wakeup pattern and enable forwarding while enough of the pattern remains to reach downstream drivers. | [§9.3.6, Figure 9-8 and Tables 9-4/9-5, pp. 90–91](../../../../../../inet-standards/flexray-epl-3.0.1.pdf#page=90) |
