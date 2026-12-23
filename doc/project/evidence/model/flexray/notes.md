# FlexRay model timing

> **Kind:** design · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [FlexRay standards profile](../../protocol/flexray/standards.md), [FlexRay ports](../../../design/decisions.md#d-flexray-ports)

Basic Configuration 1a uses a 1 µs nominal macrotick with 40 nominal 25 ns microticks. The 5 ms cycle comprises 85 × 35 µs static slots, 219 × 9 µs dynamic minislots, a 40 µs symbol window and 14 µs of network idle time. Both action-point offsets are 4 macroticks. Odd-cycle correction begins at macrotick 4990. The static payload is 8 words and cycle 63 wraps to cycle 0. [PCTS10 chapter 3, pp. 798–800](../../../../../../inet-standards/flexray-protocol-conformance-3.0.1.pdf#page=798)

Three-ECU timing fixtures use frequency offsets of −100, +100 and 0 ppm. Adjacent passive taps are 125 ns apart on A and 250 ns apart on B. The active star adds 100 ns forwarding to two 75 ns branch paths. The greatest path difference is 375 ns. With 2 microticks of damping and maximum clock deviation 0.0003, the Appendix B estimate is approximately 2.73 µs. The target is a 3 µs maximum phase spread over 16 consecutive cycle starts beginning 16 cycles after active operation or the fixture epoch. [PS10 §§B.4.2.3, B.4.26–B.4.28](../../../../../../inet-standards/flexray-protocol-3.0.1.pdf#page=289)

End-of-slot validation accepts a frame whose decoding completes exactly at the boundary. Idle or frame observations at that timestamp run before the MAC boundary. A DTS milestone at the cutoff meets the deadline. A start at the last instant of the star setup window is admitted. A finite transmission ending at the beginning of another contributes no overlap. These model conventions require explicit equality tests because event insertion order can differ between topologies.

The PHY models digital activity and propagation. Electrical pin behavior and transceiver conformance measurements require a different fidelity. [NXP TJA1081 transceiver](https://www.nxp.com/docs/en/data-sheet/TJA1081.pdf) · [NXP TJA1085 coupler](https://www.nxp.com/docs/en/data-sheet/TJA1085.pdf)

The extension studies use script times tied to observed cycle starts, slot assembly points and idle intervals. The workload analyzer compares releases with the observed slot assembly time and uses a half-open time window for goodput and wire occupancy. The dependability analyzer checks the controller transitions and received copies against each fault interval. [Workload experiment definitions](../../../../../showcases/flexray/workloads/experiment.json) · [Dependability experiment definitions](../../../../../showcases/flexray/dependability/experiment.json) · [Scripted drift](../../../../../showcases/flexray/synchronization/doc/index.rst)

## Timing evidence from the automotive tests

For a 200000-microtick cycle and rate correction limit 121, twice their sum gives 400242 microticks. The [long-listen fixtures](../../../../../tests/protocol/flexray/ttd-startup.md) use this value for the listen timeout. The accelerated 4000-tick fixtures retain their value for regression testing only.

[Passive recovery](../../../../../tests/protocol/flexray/normal-passive-recovery.md) uses a threshold of two to separate retained credit from a reset. After an excessive odd-cycle offset, a single fresh pair leaves the controller passive. The next pair permits recovery. The [dynamic cutoff case](../../../../../tests/protocol/flexray/FlexRayDynamicCutoff.test) records the model's decision at equality. The simultaneous-event priority remains unresolved in the reviewed PS10 3.0.1 Figures 3-21 and 5-22.

## Identifying synchronization samples

The [active-star cluster](../../../../../tests/protocol/flexray/FlexRayActiveStarCluster.test) checks the frame ID, cycle and channel reported with each `syncMeasured` value. Two samples from A cannot substitute for one each from A and B. The [correction result test](../../../../../tests/protocol/flexray/FlexRayNormalCorrectionResult.test) uses the lower limit of 15 microticks from Protocol Specification 3.0.1 Table B-32. A 16-microtick deviation exceeds that bound. The clipped term shifts the cycle boundary by 15 × 25 ns = 375 ns.

One question remains about the local frame ID in a passive odd cycle. Figures 8-13 and 8-14 and footnote 114 distinguish the active sender's implicit local entry from received entries. The model retains the even cycle's local ID and suppresses a matching received sample even when it excludes the local contribution. Normal configurations reject duplicate key-slot owners. A fault that creates such a frame needs a separate experiment before this can be classified as a reachable discrepancy.

## Startup identity and collision monitoring

The [late-integration fixture](../../../../../tests/protocol/flexray/FlexRayTtdLateIntegration.test) distinguishes two uses of a synchronization measurement. At 282 microticks, the controller excludes the frame from startup identification. The measurement still contributes to the cycle's 141-microtick offset correction. At [281 microticks](../../../../../tests/protocol/flexray/FlexRayTtdLateIntegrationBoundary.test) the controller retains the identity. The `startupIdentityEligible` signal reports the stored eligibility bit for the measured frame ID, channel and cycle.

The [active-star collision fixture](../../../../../tests/protocol/flexray/FlexRayActiveStarCollisionLevel.test) checks the two forwarded arrivals and the receiving PHY's combined low level during the 500 ns wakeup collision qualification interval. It observes two overlapping dominant prefixes. This case cannot distinguish a combiner using only the first input while both inputs agree. Ordinary frame reception does not expose a continuous combined waveform.
