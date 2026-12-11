# U12 — Underwater optical wireless communications

> **Kind:** plan · **Status:** proposed · **Seal:** none · **Owns:** — · **Stands on:** [reviewed repository](https://github.com/mgonzalezlopezudc/inet/tree/6c188f9476b2d5c58122224dd3d6d5d175d6ba30) and existing U1–U6 programme

**Revision:** 21 · 2026-12-11. **Approval:** The maintainer requested implementation of Revision 21. See the [implementation progress](maritime-u7-u16.md#implementation-progress) for qualification and verification status. **Audience:** implementation agents and maintainers. **Human summary:** [summary](../summaries/u12-underwater-optical-phy-summary.md).

## 1. Objective and current behavior

Introduce opt-in line-of-sight optical packet links for civilian short-range underwater data collection, with explicit model geometry, energy and validity.

**Observed repository anchors** (reviewed remote tree and evidence, not newly run tests):

- [src/inet/linklayer/acoustic/AcousticInterface.ned](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/src/inet/linklayer/acoustic/AcousticInterface.ned)
- [doc/project/evidence/model/acoustic/link-budget.md](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/doc/project/evidence/model/acoustic/link-budget.md)
- [doc/project/evidence/model/acoustic/environment-coordinates.md](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/doc/project/evidence/model/acoustic/environment-coordinates.md)
- [doc/project/design/protocol-anatomy.md](https://github.com/mgonzalezlopezudc/inet/blob/6c188f9476b2d5c58122224dd3d6d5d175d6ba30/doc/project/design/protocol-anatomy.md)

**Dependencies:** Independent PHY; U5 orientation/coordinate reuse; U4 for hybrid showcase.

**Scope and non-goals:** Core: one direct line-of-sight optical medium, explicit wavelength, absorption+scattering extinction, emitter beam, receiver aperture and field-of-view, local orientation, threshold packet reception; actual packet airtime and separate electrical energy. Optional source-qualified PER and hybrid interface example. No interference-sensitive core or multiple-scattering radiative transfer, water surface refraction, laser hardware control or guessed standards profile.

## 2. Source and compliance contract

Use source-qualified underwater optical communication literature and device data at C0 (Beer–Lambert extinction and a selected geometrical emission model); [IEEE 802.15.7](https://standards.ieee.org/standard/802_15_7-2018.html) is an optical wireless standard, not assumed underwater compatibility. No standard-compliant PHY/MAC claim for a generic optical packet link. Verify optical wavelength, extinction coefficient and receiver parameter provenance. Use passive simulation only.

Normative obligations and research-policy choices must be identified separately in the C0 report. Where an original source, exact variant, external reference data, wire grammar, or actual component integration remains unqualified, the dependent production step is blocked; do not fill gaps by guessing. Source links are starting points, not proof of conformance.

## 3. Design and ownership

- C0 inspect INET generic radio, path loss, antenna, propagation and receiver APIs; select minimal composition (`OpticalRadioMedium`, `OpticalPathLoss` and directional gain/receiver role are proposed names). Do not feed wavelength into RF free-space path loss; use a clear optical power convention. If geometry needs both endpoint orientations, prove existing receiver-aware analog/antenna API can supply them; otherwise propose narrow dedicated analog model, not global interface churn. Use existing radio/queue/interfaces and mobility orientation; no channel-dependent fake direct messages.
- Use the uniform solid-angle LOS model specified below; r is Euclidean distance, not axial distance. C0 qualifies actual radio composition; no change of mathematical model without approval.
- Receiver: use same optical wavelength band/compatibility domain, receiver sensitivity in optical watts, no background noise or interference-sensitive decision in the isolated power-only core. Reuse threshold decision only if it preserves that scope; use separate medium so RF/acoustic cannot decode optical. Do not equate optical watts with electrical receiver energy. Interference-aware packet overlap and wavelength selectivity are deferred; core uses isolated single-sender experiments. Account link overhead and full duplex/half duplex as configured. Optical per-mode calibration conditional on exact profile and channel conditions; no borrowed acoustic PER.
- For hybrid scenario, separate interfaces and media, same node mobility, actual socket/route selection. Initially explicit contact windows or local link indications with chosen delay; no instantaneous global geometry route oracle unless labeled as ideal upper bound. U16 owns general multi-interface policy, not optical PHY.

### Optical geometry, receiver and numerical controls

Use a uniform **solid-angle** top-hat emission model, not the ambiguous axial-plane cone formula. Context: [Underwater Optical Wireless Communication Systems: A Concise Review, §4.1](https://www.intechopen.com/chapters/54685) and [UOWC overview](https://pmc.ncbi.nlm.nih.gov/articles/PMC7219055/). This is a declared first-order LOS model, not a claim to reproduce those papers' empirical models or IEEE 802.15.7. Let vector u=(rx-tx)/r, r=Euclidean distance; transmitter unit axis a points outward; receiver unit normal b points towards incoming source. For either half angle h in (0,pi/2], compute the squared chord limit L(h)=4*sin(h/2)^2. In-beam if ||a-u||² <= L(theta) and in-FOV if ||b+u||² <= L(FOV), with the relative boundary rule below. Compute Omega=pi*L(theta). Require both squared chord limits and Omega to be finite and positive at initialization. Radiant power gain = min(1,A*max(0,b·(-u))/(Omega*r²))*exp(-k*r) within both cones, otherwise 0; k>=0 extinction in m^-1; A aperture m²; only small-aperture far-field approximation, configure r_min>0; when r<r_min the link is unavailable (gain zero, explicit unsupported-domain counter), not a simulation abort. Reject invalid parameter configuration at initialization. Normalize finite nonzero orientations and use no extra inverse-square or RF antenna gains. Validate finite parameters and gain; zero power yields no decode. Optical delay n*r/c0 with n positive refractive index. Freeze orientations/positions at departure for first packet-level model; no within-packet tracking. Use same optical power units for threshold and interference, not detector current/electrical watts. Initial radio uses received optical power threshold only (no collision/interference decision); use isolated single-sender experiments, explicitly no multiuser optical reception claim, no modulation/PER/photodetector claim. Band compatibility via explicit selected optical profile/medium; do not insert optical carrier into generic RF formula without proving numeric support. C0 inspect `GenericRadio`, existing `IPathLoss` and receiver-aware dimensional analog model used in U3; use existing antenna/propagation contracts if they expose both orientations, otherwise dedicated optical analog model approved narrowly. No general PHY API change by default.

Reference values Ptx=1 W, theta=60°, Omega=pi sr, A=.01 m², r=10 m, k=.1/m, aligned: Pr=.01/(100*pi)*exp(-1) W = 1.17099663e-5 W approximately; at receiver tilt 60° and FOV >=60° half this; off-beam/FOV zero; zero extinction aligned gives 3.18309886e-5 W. At 10 m n=1.33 delay ≈44.364 ns (c0=299792458 m/s); quantize once to configured ticks. Test exact cone/FOV edge, just outside, back-facing, translation/rotation invariance, different axial distances at same r, near-field refusal, loss monotonic for aligned geometry, no double-counted gains. Compare independently computed Python oracle with actual receiver's power and delivery above/below threshold; overlapping optical transmitters are outside core receiver scope; no collision result claimed; acoustic and optical media isolated. C2a medium/radio module, C2 interface composition, optional energy state config separate if needed. Hybrid comparison uses fixed total survey horizon including no-contact intervals, same offered payload and timestamp, report the scheduled contact fraction, whole-survey goodput and goodput during scheduled contacts separately. No alignment algorithm or advanced scattering simulation in core.

### Receiver abstraction and validity

Selected initial power-only model is isolated single-transmitter per receiver experiment; decode only when compatible band/profile, receiver operational, half-duplex eligible, the optical radiant received power is finite, strictly positive, and at least the configured threshold. Require a finite nonnegative threshold. A zero threshold still requires positive received power. No interference-sensitive claim, no BER/PER, no electrical-domain detector. In C2a qualify existing radio eligibility path and threshold receiver; if generic receiver cannot bypass SNIR/error decisions without altering unrelated behavior, implement a narrowly scoped concrete optical receiver only after approval. Keep acoustic and optical media separate. Wavelength is a declared profile identifier (e.g. 520 nm synthetic), extinction k is independently configured for that wavelength and water type; do not derive k from wavelength without data. Use optical power W, aperture m²; no RF gain conversion. Far-field eligibility: r>=r_min, equivalent aperture radius sqrt(A/pi)/r<=0.01 (declared conservative model policy, not validated universal bound; reference 0.00564). Use a boundary slack of 8 binary64 machine epsilons times L(h), applied separately to each squared chord comparison. Clamp the receiver cosine to [0,1] for the projected area. Treat the aperture as a point sample of irradiance. Outside validity return zero/unavailable and count reason once per actual reception decision; do not count repeated path queries. Source orientation and receiver orientation are sampled from qualified mobility API or explicit fixed parameters at departure; no velocity-derived attitude unless separately established. For mobile links that cross r_min, test approach/exit, no fatal error, recovery on next supported departure. No general optical carrier in RF model. C2a module proves actual propagation/power/eligibility; C2 only interface and UDP end-to-end. Interference-aware optical PHY is deferred independent series, not an alternate interpretation of C2a.

Enforce isolated optical reception in C2a: overlapping nonzero-power compatible optical arrivals at the same receiver are outside the model domain. Suppress successful delivery for overlapping attempts, record one unsupported-overlap disposition per affected attempt at the receiver decision owner, independent of repeated gain queries; no interference calculation or collision probability claim. Use half-open arrival intervals; touching boundaries are not overlap. C0 qualifies receiver/medium history access including a later-starting signal before first completion; block C2a if not possible. Test a single signal and simultaneous and staggered overlap. At the receiver use compatible arrivals [1,2) and [1.5,2.5) s, both above threshold, and assert two overlap dispositions with no deliveries. Move the second arrival to [2,3) s and assert two deliveries. In the staggered case independently set the second arrival to positive power below sensitivity, then to zero gain. The first is suppressed in the positive-power case and delivered in the zero-gain case. Verify a later isolated frame is delivered. Zero distance returns unsupported before normalization; invalid/nonfinite orientation rejected in configuration or counted unavailable at runtime. Gain clipping is a numerical bound only, not physical validation. C4 hybrid comparison uses isolated optical opportunities only.

### Intended scenario

A stationary water-quality logger and a nearby inspection vehicle exchange stored measurements when aligned. For an illustrative aperture of 0.005 m², r_min at most 5 m, extinction coefficient 0.2 m⁻¹ and range 5 m, extinction alone gives exp(-1) ≈ 0.368 of power before geometric collection loss. Moving out of the modeled beam makes the direct link unavailable.

```mermaid
flowchart LR
  S[Sensor with optical emitter] --> B[Beam geometry and water extinction]
  B --> R[Receiver aperture and field of view]
  R --> D[Packet threshold decision]
  S -. independent acoustic interface .-> A[Acoustic link]
```

## Execution contract

Apply the [programme execution and integration contract](maritime-u7-u16.md#execution-and-integration-contract) to every commit, including approval, ownership, independent verification, feature isolation and repository rules. Package-specific gates below take precedence over generic examples. Proposed file paths and selectors must be confirmed at the actual checkout; no implementation approval is implied.

## 4. Commit series and verification

### U12-C0 — `plan: qualify optical geometry and INET composition`

**Depends on:** none. **Change / ownership:** Write `doc/project/evidence/model/optical/optical-link-design.md`; pin literature, parameter units, cone/FOV geometry, receiver/noise path, speed and near-field scope.

**Verification and expected result:** Independent analytical gain grid: extinction zero/positive, aligned and outside cone/FOV, near-field refusal, exact boundary; probe orientation from actual mobility and receiver.

**Review artifact and scope:** Investigation only.

### U12-C1 — `optical: add bounded direct-path power model`

**Depends on:** C0 geometry approval. **Change / ownership:** Implement optical loss/geometry and propagation in approved physical-layer path; explicit NED units and bounds; preserve existing radio media.

**Verification and expected result:** `tests/unit/OpticalPathLoss_1.test`: reference analytical values, monotonic extinction, angle boundaries, no double loss, bounded gain and invalid input. Check theta=1e-9 rad gives solid angle approximately pi*1e-18 sr. For each of beam and FOV separately use half angle 1e-9 rad and test aligned, 0.5e-9 rad inside and 2e-9 rad outside with the other cone wide. Reject underflow to a zero squared chord limit or solid angle.

**Review artifact and scope:** Numerical test, no protocol change.

Reference unit cases above: aligned 11.7099663 µW; tilted 5.85498315 µW; k=0 ->31.8309886 µW; outside cone/FOV and unsupported aperture/r_min -> unavailable. Distinguish invalid configuration from valid unsupported runtime link.

### U12-C2a — `optical: compose directional packet radio medium`

**Depends on:** C1 and approved C0 composition. **Change / ownership:** Add medium/radio only; `tests/module/OpticalRadio_1.test` checks actual received power and delay against the independent geometry oracle, threshold, band isolation and overlap (simultaneous, staggered, exact touching, zero-gain and subsequent recovery). No IP/interface claim yet; update model evidence. C2 then adds interface composition and actual socket delivery.

Use the production radio and medium to check aligned power at 10 m with sensitivity just below and above the reference value, one TX, and an arrival shift of 44 ns at 1 ns nearest tick. In the threshold decision control use an exactly representable positive power equal to sensitivity and expect admission. In a separate zero-sensitivity run give the receiver an otherwise eligible frame with zero received power and assert no delivery. Verify outside-FOV and near-field refusal and optical versus acoustic isolation. Assert the unsupported-overlap dispositions and delivery outcomes specified above.

### U12-C2 — `optical: compose packet radio and optical network interface`

**Depends on:** C2a. **Change / ownership:** Compose C2a medium/radio with an existing wireless interface and queue; verify real socket transfer, independent electrical energy configuration, feature dependencies and docs.

**Verification and expected result:** `tests/module/OpticalRadio_1.test` remains the C2a radio regression; C2 adds `tests/module/OpticalUdpInterface_1.test` with actual UDP interface delivery and MTU/registration controls; optional energy configuration only if Power enabled.

**Review artifact and scope:** Module tests, no new wire protocol; if custom MAC needed, stop for separate protocol plan.

Use one configured optical sender and a passive UDP sink with static IPv4 neighbors so the data control needs no optical ARP exchange. Send a 5 B UDP payload with no IPv4 options. Assert IPv4 length 33 B and the radio frame length including the effective interface and PHY headers recorded at C0. Verify socket delivery and payload identity, then turn the receiver out of the cone in the negative case. Check rejection of an IPv4 packet one byte over the configured interface MTU with fragmentation disabled. Energy optional separate measured/synthetic state configuration; no extra receiver decision changes.

### U12-C3 — `optical: demonstrate directional mobile data transfer`

**Depends on:** C2. **Change / ownership:** Add `examples/underwateroptical/` and showcase with a prescribed civilian sampling trajectory, both aligned and misaligned cases.

**Verification and expected result:** Independent geometry trace, actual UDP delivery and bytes, no transfer outside supported beam and an explicit ideal alignment control. The optical-only variant checks geometry and socket delivery with Power disabled. Report electrical energy only in a separate Power-enabled configuration with a qualified energy consumer.

**Review artifact and scope:** No protocol change; scenario and docs.

### U12-C4 — `optical: compare optical and acoustic sensor transfer`

**Depends on:** C3; U4. **Change / ownership:** Provide a dual-interface comparison using fixed per-run bearer selection with the same application record and payload. The per-record contact-window selector belongs to U16-C3. Reuse this topology there if C4 is already accepted.

**Verification and expected result:** Compare goodput and delay for equal offered payload. Compare energy only when both bearers have enabled electrical energy accounting; no double counting or fake delivery. Feature-off acoustic and optical controls.

For C4 publish the same prespecified contact intervals for both runs. These are comparison windows, independent of successful decoding and of the bearer used. Clip them to the survey [0,H) with H positive and merge overlaps before summing duration T. Report T/H. Count each offered record’s application payload once at first valid sink receipt within the survey. Divide the total bytes by H for whole-survey goodput in B/s. For contact goodput count only those first receipts inside the half-open windows and divide by T. A receipt after contact close can still contribute to whole-survey goodput. At T=0 omit contact goodput. Report mean generation-to-first-receipt delay over delivered records only and omit it when none arrive.

Check the analyzer with H=10 s, windows [2,4) and [3,5) s, and three distinct 30 B records received at 2, 5 and 10 s. Repeat the first at 4 s. Expect T=3 s, contact fraction 0.3, whole-survey goodput 6 B/s and contact goodput 10 B/s. Repeat with empty windows and with no receipts.

**Review artifact and scope:** No new protocol; user-facing showcase.

## 5. Acceptance and closeout

A real packet arrives over a distinct optical medium only under supported wavelength, alignment and power conditions. The independent loss/geometry oracle matches; acoustic behavior unchanged.

**Coverage limits / blockers:** Illustrative physics only; no claim of commercial modem, laser design, full radiative transfer or IEEE optical conformance. The parameter and geometry validity envelope must be approved at C0.

Before approval, review each commit against the design review map and PLR-GROUNDED/SCOPE/DESIGN/VERIFICATION. C0 results must be incorporated into this plan, not held only in chat. Mark core/optional gates completed, blocked or deferred; link actual test and source evidence. Do not declare the entire package complete merely because one scenario runs.
