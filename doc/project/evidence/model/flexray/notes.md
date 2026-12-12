# FlexRay model timing

> **Kind:** design · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [FlexRay standards profile](../../protocol/flexray/standards.md), [FlexRay ports](../../../design/decisions.md#d-flexray-ports)

Basic Configuration 1a uses a 1 µs nominal macrotick with 40 nominal 25 ns microticks. The 5 ms cycle comprises 85 × 35 µs static slots, 219 × 9 µs dynamic minislots, a 40 µs symbol window and 14 µs of network idle time. Both action-point offsets are 4 macroticks. Odd-cycle correction begins at macrotick 4990. The static payload is 8 words and cycle 63 wraps to cycle 0. [PCTS10 chapter 3, pp. 798–800](../../../../../../inet-standards/flexray-protocol-conformance-3.0.1.pdf#page=798)

Three-ECU timing fixtures use frequency offsets of −100, +100 and 0 ppm. Adjacent passive taps are 125 ns apart on A and 250 ns apart on B. The active star adds 100 ns forwarding to two 75 ns branch paths. The greatest path difference is 375 ns. With 2 microticks of damping and maximum clock deviation 0.0003, the Appendix B estimate is approximately 2.73 µs. The target is a 3 µs maximum phase spread over 16 consecutive cycle starts beginning 16 cycles after active operation or the fixture epoch. [PS10 §§B.4.2.3, B.4.26–B.4.28](../../../../../../inet-standards/flexray-protocol-3.0.1.pdf#page=289)

End-of-slot validation accepts a frame whose decoding completes exactly at the boundary. Idle or frame observations at that timestamp run before the MAC boundary. A DTS milestone at the cutoff meets the deadline. A start at the last instant of the star setup window is admitted. A finite transmission ending at the beginning of another contributes no overlap. These model conventions require explicit equality tests because event insertion order can differ between topologies.

The PHY models digital activity and propagation. Electrical pin behavior and transceiver conformance measurements require a different fidelity. [NXP TJA1081 transceiver](https://www.nxp.com/docs/en/data-sheet/TJA1081.pdf) · [NXP TJA1085 coupler](https://www.nxp.com/docs/en/data-sheet/TJA1085.pdf)
