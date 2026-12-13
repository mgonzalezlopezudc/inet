# Direct-path underwater optical link

> **Kind:** evidence · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [U12](../../../../../plan/pending/u12-underwater-optical-phy.md)

The C1 model represents the power collected by a small receiver aperture on a direct path through uniform water. The loss is the product of geometrical collection and exponential extinction. The fixture parameters model a synthetic link. IEEE 802.15.7-2018 defines a separate short-range optical wireless standard. [IEEE standard record](https://standards.ieee.org/ieee/802.15.7/6820/)

## Geometry and units

Gkoura et al. give the exponential power attenuation law in §2.3, equations 4 and 5, with a wavelength-dependent coefficient in inverse metres combining absorption and scattering. Section 4.1 provides context on collection geometry and alignment. The INET model assumes a uniformly radiating cone, a point sample of irradiance at the aperture, and no scattered contribution to the received power. [Underwater Optical Wireless Communication Systems: A Concise Review](https://doi.org/10.5772/67915)

For half angle θ the cone subtends Ω = 4π sin²(θ/2). At range r metres, the aperture collects a fraction A cos(φ)/(Ωr²) inside the beam and field of view, where A is its area in square metres and φ is the angle between its outward normal and the direction toward the source. Cap the collection fraction at one before multiplying by exp(−kr). Beam and field-of-view angles have independent limits. Compare squared chord distances to preserve precision for narrow cones. The boundary slack is eight binary64 epsilons relative to each squared chord limit.

The synthetic profile uses wavelength 520 nm, extinction coefficient 0.1 m⁻¹, aperture area 0.01 m², refractive index 1.33, beam and field-of-view half angles of 60°, and a minimum range of 5 m. The gain calculation uses the configured coefficient directly. The wavelength identifies the profile and provides no implicit coefficient or electrical energy conversion. Supported links also satisfy sqrt(A/π)/r ≤ 0.01, a model validity rule for the point-aperture approximation. Delay is r divided by the configured propagation speed c/n. The speed of light in vacuum is exactly 299792458 m/s. [BIPM definition of the metre](https://www.bipm.org/en/si-base-units/metre)

## INET integration

The optical feature contributes `OpticalPathLoss` and `OpticalPropagation`. The latter uses constant-speed propagation with positions and orientations frozen over each frame. `GenericTransmitter::createTransmission()` captures the transmitter pose from antenna mobility. `ConstantSpeedPropagation::computeArrival()` captures the receiver pose when the medium computes the arrival. `IPathLoss::computeReceptionPathLoss()` receives these two saved poses. It rotates the local +X axis of each endpoint by the corresponding orientation and returns an immutable gain value. There is no need to change the PHY interfaces. For this composition use isotropic unity antennas, disable obstacle loss, and leave the distance range filter disabled. The gain is constant across the configured abstract signal band.

The scalar analog model combines radiated optical watts with this gain. Generic reception can ignore interference and still uses the shared SNIR reception result. C2a uses the paired optical medium, radio and receiver for whole-frame decisions. The medium has one wavelength profile. Abstract channel and bandwidth labels select compatible transmissions within that medium.

The medium registers each arrival interval when a transmission starts. It keeps intervals through the configured maximum frame duration after the latest arrival, and rejects transmissions longer than that configured duration. The optical medium sets minimum interference time to zero and disables distance pruning. Its frame-end query uses fresh interval history with strict comparisons at both endpoints. A compatible arrival with positive power suppresses an overlapping candidate even if that arrival is below the decode threshold. The receiver tracks compatible candidates concurrently so the earlier one cannot cancel the later candidate's end callback. Mode changes can cancel a candidate before completion.

Only the optical radio's end callback commits a decision and reports a disposition. A failed candidate is discarded before upper delivery. A successful frame must have positive optical power at or above sensitivity. The packet carries time and optical power indications. The model omits SNIR and error-rate indications.

The optical interface uses the host's position and orientation through its isotropic antenna. It combines the optical radio, a drop-tail queue and the existing half-duplex AckingMac configuration with acknowledgements disabled. IPv4 uses the interface's registered MTU. The test uses GlobalArp to supply static address resolution and keeps the receiver passive.

## Verification

The independent analytical oracle gives 31.8309886 µW at 10 m in the absence of extinction and 11.7099663 µW at k = 0.1 m⁻¹ for 1 W transmitted. Tilting the receiver by 60° at the field-of-view boundary gives 5.85498315 µW. The delay before rounding is 44.36402466 ns and rounds to 44 ns at 1 ns resolution.

`OpticalPathLoss_1.test` covers the numerical reference, angle and geometry boundaries, extinction, underflow-sized angles, invalid configuration and NED units. `OpticalGeometryComposition_1.test` computes a real generic transmission, the optical arrival and scalar received power with two stationary mobility modules. It checks both frame endpoints and the absence of additional antenna or obstacle loss in the fixture. See the [unit test](../../../../../tests/unit/OpticalPathLoss_1.test) and [composition test](../../../../../tests/module/OpticalGeometryComposition_1.test).

`OpticalRadio_1.test` sends real packets through the paired optical radio and medium. Staggered and simultaneous positive-power arrivals each give two overlap dispositions and zero deliveries. Touching frame intervals both deliver. The test also checks a below-threshold overlapping frame, a beam exclusion, a different channel label, an aborted reception, a power exactly equal to sensitivity and a near-field zero-power arrival at zero sensitivity. An early query before the staggered arrival is refused and commits no disposition. See the [radio test](../../../../../tests/module/OpticalRadio_1.test).

`OpticalUdpInterface_1.test` routes UDP from a wired sender through an optical relay. A 5 B payload produces a 33 B IPv4 datagram and a 68 B radio frame, including the 23 B MAC and 12 B PHY headers. The aligned receiver gets the original bytes. The misaligned receiver gets no datagram. The 68 B IPv4 boundary delivers with fragmentation disabled. The 69 B datagram gets a packet-too-big drop at the relay and produces no optical frame. The test source uses byte chunks because the existing application packet serializer requires at least eight bytes. See the [UDP test](../../../../../tests/module/OpticalUdpInterface_1.test).

The tests passed with native `opp_test`, OMNeT++ 6.5.0 and a freshly built INET debug library on parent `1c42ceef0f` plus the current working changes. The example's Aligned, Misaligned and Survey configurations received 3, 0 and 2 observations, or 48, 0 and 32 bytes, under Cmdenv run 0. No electrical consumer is configured. See the [example](../../../../../examples/underwateroptical/README.md).

The matched optical/acoustic showcase passed the fixed egress check. The optical run sent three frames on the optical interface and delivered two observations. The acoustic run sent three frames on the acoustic interface and delivered all three. Per-frame times in the sink vectors match the configured PHY airtime plus propagation. The analyzer passed checks for merged and clipped contact windows, exact window boundaries, repeated receipts and empty denominators. In separate runtime controls, the optical survey delivered two records with acoustic and Power NED packages excluded. The existing acoustic point-to-point example delivered one record in each of its MAC configurations with optical and Power NED packages excluded. Both controls linked the same debug library. See the [matched showcase](../../../../../showcases/underwateroptical/README.md).

## Optical and acoustic selection with changing interface availability

The hybrid source selected acoustic for sequence 0 after the optical
interface went down. Loss of acoustic carrier caused one local refusal
and zero departures for sequence 1. After the optical interface and
carrier returned, sequence 2 departed on optical and reached the sink.
All three 29 B offers fell inside the optical opportunity. The
recorder counted three generated observations and two unique receipts.
The fixture passed all seven cases in debug and release.
[Protocol fixture and controls](../../../../../tests/protocol/maritime/multi-bearer-optical.md#interface-availability-during-an-optical-opportunity).

## Candidate measurement sources

The public OFDM optical dataset reports aggregate BER and throughput
under several tank conditions. Its clean-water 15 cm CSV reports BER
by IQ rate and modulation order. A published 520 nm NRZ-OOK experiment
reports link-level BER at 100 m and 500 Mbit/s. A separate shallow-water
sea trial reports aggregate Ethernet packet loss and a received-power
scintillation index. The checked artifacts lack individual frame
outcomes paired with optical power, receiver geometry, and the frame
and detector configuration. Calibrating the isolated direct-path
receiver requires those matched measurements across the supported
power range and a separate holdout.
[Tank dataset](https://zenodo.org/records/17256508) · [520 nm experiment](https://pubmed.ncbi.nlm.nih.gov/31052761/) · [Shallow-water sea trial](https://opg.optica.org/jlt/abstract.cfm?uri=jlt-43-3-1140).
