# T-Lohi detector qualification

> **Kind:** report · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [U10](../../../../../plan/pending/u10-advanced-acoustic-mac.md)

The synchronized variant is the candidate for a first simulation because the common ideal epoch is already available in the acoustic fixtures. Its contention round is the maximum one-way propagation duration plus tone detection time. The round uses the number of detected competing tones. A model therefore needs a local observation that resolves multiple arrivals within the round. [Syed, Ye and Heidemann, §3.2.1](https://ant.isi.edu/~johnh/PAPERS/Syed08a.pdf#page=4).

The U4 generic receive path supplies a listening decision and packet reception outcomes. A received-energy threshold cannot distinguish a coincident pair of equal-power tones from one tone with the same aggregate power. The half-duplex radio's packet receive path also does not produce observations while transmitting. The existing FAMA tests qualify local busy episodes and decoded frames only. [Generic listening decision](../../../../../src/inet/physicallayer/wireless/generic/GenericReceiver.cc#L50) · [FAMA evidence](slotted-fama-design.md).

C4 and C5 remain gated on a detector that can independently observe the intended tones, with a stated receive band, resolution, behavior during own transmission and electrical power. The first detector probe must drive two and three synthetic arrivals, compare separated and unresolved coincident arrivals, and preserve the distinct unresolved outcome. The medium's list of transmitter identities is simulation truth and would bypass the receiver observation. The numerical count and MAC experience depend on the qualified detector.
