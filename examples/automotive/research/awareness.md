# Which updates reach the vehicle in time?

[Research review](README.md) · Topics 9 and 15

**A receiver can lose track of a vehicle or pedestrian even when every transmitted packet arrives promptly.** Congestion control can postpone the next report. An object selector can also leave a particular pedestrian out of a succession of reports. Both mechanisms require following the information available to the receiver between packets.

## 9. When congestion control interrupts vehicle following

Decentralized congestion control (DCC) lets each ITS-G5 station limit its use of a shared radio channel. It can affect both when a vehicle generates a Cooperative Awareness Message (CAM) and when the radio admits it for transmission. The receiver’s age of information (AoI) is the time since generation of its freshest available update. It grows throughout a silence.

### What is already known

| Evidence | Implication |
|---|---|
| [Lyamin et al., 2018](https://doi.org/10.1109/MCOM.2017.1700173) simulated a 15-vehicle platoon. Motion-triggered CAMs kept gaps closer to the 5 m target than fixed-rate messages across three DCC configurations, despite higher peak channel occupancy. | Vehicle spacing under DCC is already a studied outcome. Mean gaps alone concealed differences. |
| [Amador et al., 2020](https://doi.org/10.1109/LCOMM.2020.3019515) simulated generating CAMs near the next transmission opportunity. Mean packet gaps remained similar while information age fell. | Separate time spent waiting to transmit from time between updates. |
| [Choudhury et al., 2021](https://doi.org/10.1109/INFOCOM42981.2021.9488864) combined age with how poorly a vehicle could predict its own movement. This improved their collision-risk metric over age alone in simulations using 802.11p Basic Safety Messages. | Risk depends on how quickly the state changes. Their proxy cannot establish actual crash reduction or the effect of ETSI CAM rules. |
| [Khalid et al., 2025, Table 9](https://doi.org/10.3390/s25082564) reported that priority-aware rate control reduced 95th-percentile CAM latency from 168.6 to 10.35 ms in their simulated four-service ITS-G5 scenario at 35 km/h. | The latency of delivered packets leaves open how long a follower lacked usable information. |

[Ploeg et al., 2015](https://doi.org/10.1109/TITS.2014.2349498) already studied a switch to an estimate based on onboard sensing when communication deteriorates. [Ibrahim et al., 2022](https://publications.tno.nl/publication/34639727/bfDpYL/ibrahim-2022-delay-aware.pdf) studied predictive platoon control across delay, headway and congestion-limited message rates. Both provide stronger alternatives to a controller that simply withdraws its target. The INET question is whether the sender's rate policy can itself force withdrawals on an otherwise lossless link.

### A test of controller expiry

[ETSI TS 103 900 V2.3.1, §6.1.2](https://www.etsi.org/deliver/etsi_ts/103900_103999/103900/02.03.01_60/ts_103900v020301p.pdf#page=13) bounds vehicle CAM generation intervals between 100 and 1,000 ms. [INET’s optional feedback](../../../src/inet/node/its/ItsStation.ned) defaults to off. When enabled, [CamService](../../../src/inet/applications/its/CamService.cc) raises the minimum linearly from its default 100 ms at an effective channel busy ratio of 0.62 to 1,000 ms at 1. This interpolation is a model choice.

```mermaid
flowchart LR
    A["CAM generated<br/>0 ms"] --> B["Follower accepts CAM<br/>assume immediate delivery"]
    B --> C["Cruise target expires<br/>600 ms"]
    C --> D["Earliest next CAM<br/>about 645 ms"]
    E["Sustained busy ratio 0.85<br/>feedback enabled"] --> D
```

*Hypothetical timing with the default [controller deadline](../../../src/inet/applications/its/sumo/CooperativeCruiseControl.ned). For a sustained effective busy ratio r between 0.62 and 1, the minimum interval in milliseconds is 100 + 900 × (r − 0.62) / 0.38. It crosses 600 ms at about 0.831. At 0.85 the shortest lapse is about 45 ms, even with perfect delivery. Motion checks and access delays can extend it. The threshold is sufficient for a lapse in this calculation. A quieter channel can also have long gaps between reports.*

Extend [Platoon](../connected/omnetpp.ini) with competing traffic. With the [DCC transmission gate](../../../src/inet/linklayer/ieee80211/itsg5/ItsG5Dcc.cc) always enabled, switch generation feedback on and off across matched seeds and braking events. Test whether feedback lowers packet latency yet increases time without a cruise target and the 95th percentile of absolute spacing error. Sweep the deadline across the predicted interval and include light traffic. Measure spacing directly from SUMO at every step because [the controller](../../../src/inet/applications/its/sumo/CooperativeCruiseControl.cc) records errors only on usable updates. If target lapses increase but spacing is unchanged, the evidence stops at controller availability.

## 15. Which objects to report under congestion

**A useful object report depends on what the receiver already knows.** A nearly stationary pedestrian looks predictable to a roadside sensor. A driver whose receiver missed the first report may have no track at all. The value of information (VoI) is the expected benefit of sending that observation.

[ETSI TS 103 324 V2.1.1, §6.1.2.3 and Annex E](https://www.etsi.org/deliver/etsi_ts/103300_103399/103324/02.01.01_60/ts_103324v020101p.pdf#page=16) already distinguishes pedestrian and vehicle inclusion rules in configuration 1. It recommends refreshing pedestrian reports as a group when one is overdue. For stations supporting multichannel operation, it recommends omitting low-value objects when needed to respect resource limits. Ranking objects in Collective Perception Messages (CPMs) has substantial precedent.

| Evidence | What the comparison measures |
|---|---|
| [Miyata and Shigeno, 2025](https://doi.org/10.23919/ICMU65253.2025.11219139) ranked objects by avoidance acceleration and redundant reports. | In a cellular V2X intersection simulation they reduced traffic while maintaining object recognition. Radio performance need not transfer to ITS-G5. |
| [Wolff et al., 2025](https://doi.org/10.1109/VNC64509.2025.11054252) combined track association, fusion and uncertainty-based selection on recorded intersection trajectories. | They improved tracking at comparable bandwidth. Several processing stages changed together. |
| [Figueiredo et al., 2026, Table 2](https://doi.org/10.1016/j.adhoc.2026.104175) prioritized deviations from predicted motion. | Over 24 hours of recorded data, prediction error fell by 31.7% at two objects per CPM and 7.4% at five versus their restricted ETSI baseline. Short encounters limited assessment of prolonged exclusion. |
| [Lyu et al., 2026](https://doi.org/10.1109/VNC69225.2026.11629164) adapted selection using value per bit in simulation. | More aggregate value was transmitted near the target channel load. A high score at transmission cannot confirm detection by a particular receiver. |

### A test of missed pedestrian reports

The [awareness example](../awareness/) uses an ideal sensor and [private payloads](../../../src/inet/applications/its/PerceptionService.cc) with sender-local object IDs. It sends every in-range target and lacks ETSI encoding, occlusion and receiver tracking.

Add a crossing with a blocked view, competing vehicle tracks and a pedestrian who waits before stepping out. Disable pedestrian self-reports to isolate roadside perception. Compare prediction error ranking, an ETSI-inspired class and time rule, and prediction ranking with a reserved pedestrian refresh. Match packet sizes, send opportunities and traffic seeds. Drop the first pedestrian report in one paired condition. Test whether refresh reduces the fraction of crossings with no pedestrian track before curb departure without increasing vehicle tracking error. Count never-detected pedestrians and check false tracks under sensor noise. Use ground truth only for scoring. A gain confined to perfect sensing would limit the result to that model.
