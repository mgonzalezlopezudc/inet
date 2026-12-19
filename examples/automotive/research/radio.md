# Which radio impairments change what a vehicle does?

[Research review](README.md) · Topics 7, 8 and 10

## 7. Does clustering losses change control at the same delivery rate?

**The controller's response to silence can determine the outcome.** On
highways, [Renda et al., 2016](https://doi.org/10.1016/j.comcom.2015.06.003)
measured only weak correlation between the fraction of IEEE 802.11p
beacons delivered and the time between receptions. Long gaps tended to
cluster. In [Segata et al., 2021, Figs. 6–7](https://opendl.ifip-tc6.org/db/conf/wons/wons2021/1570697025.pdf),
one simulated platoon gap fell below 2 m against a 5 m target despite
average LTE-V2X delivery above 99%. Independent losses at 90% delivery
still allowed tight control. The comparison changed both the loss process
and the delivery rate.

[Alsuhaim et al., 2021](https://people.computing.clemson.edu/~jmarty/papers/Adapting_Time_Headway_in_Cooperative_Adaptive_Cruise_Control_to_Network_Reliability.pdf)
already used burst length to adapt following time in simulations.
[Haneesh et al., 2026](https://doi.org/10.1038/s41598-026-76245-x)
found that, at moderate loss, abruptly switching the desired following
time amplified disturbances down a simulated platoon. Keeping it fixed
while losing the predecessor's acceleration input preserved stability.
The [local controller](../../../src/inet/applications/its/sumo/CooperativeCruiseControl.cc)
instead withdraws its speed request when the last Cooperative Awareness
Message (CAM) reaches its age limit, leaving SUMO to govern motion.

```mermaid
flowchart TD
    A["10 reports at 100 ms intervals<br/>4 arrive in each case"]
    A --> B["Arrivals at 0, 300, 600, 900 ms"]
    A --> C["Arrivals at 0, 700, 800, 900 ms"]
    B --> D["Longest gap 300 ms<br/>Target stays active"]
    C --> E["Longest gap 700 ms<br/>Target expires at 600 ms"]
    E --> F["SUMO alone for 100 ms<br/>New target at 700 ms"]
```

*Illustration with zero delivery delay and the default 600 ms limit.
Live [CAM generation](../../../src/inet/applications/its/CamService.cc)
also depends on motion and channel load.*

**Proposed test.** Extend [Platoon](../connected/) and first impose a
fixed reporting schedule with current vehicle states. For each link, pair
a measured loss sequence with random permutations preserving its exact
delivery count. Shuffle the same time indices across links to preserve
simultaneous losses. Hold delay fixed and vary the braking phase. Test whether
clustering increases time without a target and reduces the minimum bumper
gap. Recompute gaps from every traffic step, since the controller samples
spacing only on fresh reports. Vary the age limit across observed gaps.
If withdrawals increase but gaps hold, the experiment establishes a
control transition alone. Repeat with live reporting to assess transfer.

## 8. When does a passing truck delay a brake warning?

**The same truck can hide brake lights and weaken the radio warning that
compensates for poor visibility.**
[ETSI TR 103 300-1 V2.1.1, §6.3.4.9, p. 36](https://www.etsi.org/deliver/etsi_tr/103300_103399/10330001/02.01.01_60/tr_10330001v020101p.pdf#page=36)
illustrates a motorcyclist behind a truck receiving advance warning. This
use case assumes communication range. It gives no reception probability.

[Vlastaras et al., 2014](https://lup.lub.lu.se/search/files/5553366/4499719.pdf)
measured average roof-antenna power reductions of 12 dB on rural roads
and 13 dB on highways with a truck between moving cars. Their sounder
was centered at 5.75 GHz. Those means cannot calibrate every encounter
at 5.9 GHz. [Nataraja et al., 2025](https://doi.org/10.1109/MVT.2025.3582094)
review how vehicle shape, distance and surroundings change attenuation.

[Boban et al., 2014](https://doi.org/10.1109/TVT.2014.2317803)
already validated a geometry-based propagation model against measurements,
distinguishing vehicles from fixed obstacles and accounting for diffraction.
At the other end of the chain, [Bauder et al., 2024](https://doi.org/10.3390/s24144481)
studied 32 drivers in a simulator, including an electronic brake warning
scenario. Their reaction times concern warnings that drivers saw. They
cannot establish how often a truck prevents reception or how an automated
controller would respond.

The [coverage example](../../../showcases/wireless/itsg5/coverage/) counts
354 attenuated paths for a car and 1,298 for a truck out of 3,731 at
0.85 s in sparse traffic. Any power reduction counts. A ray through the
solid aluminium truck can even yield numerical zero. The probe omits
diffraction, interference and packet decoding.

**Proposed test.** Keep the same truck and trajectory in SUMO. Change
only its radio representation between transparent, solid and a model
with diffraction checked against independent blocked-link measurements.
Sweep [brake onset](../connected/) through entry, full obstruction and
clearance. Test whether the solid model overstates the fraction of
warnings missing a predefined response deadline. Count nonarrivals as
misses. Compare first accepted warning, first deceleration and minimum gap
to the immediate leader, with a silent sender as control. Estimate
uncertainty across independent encounters. Without validation, report
sensitivity to the propagation model and avoid estimating real crash risk.

## 10. Which messages should stay compatible as 802.11p fleets adopt 802.11bd?

**An upgraded transmitter can choose a different format for each message.**
[ETSI EN 303 797 V2.1.1, §4.3.5, Table 6, p. 12](https://www.etsi.org/deliver/etsi_en/303700_303799/303797/02.01.01_20/en_303797v020101a.pdf#page=12)
gives Profile 2 (802.11bd) the native next-generation vehicular (NGV)
format and the legacy-compatible `NON_NGV_10`. In the four-second
[mixed example](../../../showcases/wireless/itsg5/doc/profiles.rst),
the Profile 1 (802.11p) receiver accepted three CAMs and one
Decentralized Environmental Notification Message (DENM) with the
compatible format and none with native NGV.

| Prior result | What remains to test |
|---|---|
| [Xue et al., 2024, Fig. 9](https://doi.org/10.3390/app14052099) simulated dissemination to 357 vehicles with 802.11bd versus 300 with 802.11p in one scenario. | Aggregate reach can conceal losses among legacy receivers. |
| [Abdolahi et al., 2024](https://doi.org/10.1109/ACCESS.2024.3403486) modeled mixed access, traffic priorities and distance to a roadside unit. | Throughput cannot determine which drivers received a warning in time. |
| [Wu et al., 2023](https://doi.org/10.1109/TVT.2023.3241865) found that extra copies can increase collisions and simulated adapting repetitions to channel occupancy. | Keep repetitions fixed when testing format choice. |

**Proposed test.** Extend the [highway configurations](../../../showcases/wireless/itsg5/highway/omnetpp.ini)
to randomize upgrades among equipped vehicles while keeping unequipped
traffic fixed. Compare compatible transmission throughout, native NGV
throughout for upgraded senders, and compatibility for DENMs alone. The
last policy needs [per-packet selection](../../../src/inet/linklayer/ieee80211/itsg5/ItsG5Llc.cc)
at sources and relays. The station-wide switch covers all GeoNetworking
traffic. At matched offered load, test whether selective use preserves
timely legacy warnings within a prespecified margin of the compatible
policy while reducing channel occupancy. Compare paired runs at several
traffic densities. Report warning misses and CAM age by receiver generation
and distance, separately counting vehicles that hear nothing. A policy that
preserves warnings can still leave legacy followers without predecessor
updates.
